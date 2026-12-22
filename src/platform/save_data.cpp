#include "platform/save_data.h"

#include "platform/app_util.h"
#include "platform/io_watch.h"
#include "platform/runtime.h"

#include <psp2/apputil.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>

#include <cinttypes>
#include <cstdio>
#include <cstring>

namespace platform {
namespace {

// The two files of plan section 19, relative to the save data directory (mounted as savedata0:).
constexpr const char *kRelativePath[core::kSlotCount] = {"save_a.bin", "save_b.bin"};
constexpr const char *kMountedPath[core::kSlotCount] = {"savedata0:/save_a.bin", "savedata0:/save_b.bin"};
constexpr char kMountPoint[] = "savedata0:";
constexpr unsigned kSlotId = 0; // the one slot of the save data (title, subtitle and detail shown by the system)
// sceIoOpen's result for a file that does not exist: the Vita's ENOENT, 0x80010000 | 2 (ARM errno numbering of the SCE
// kernel; the VitaSDK headers have no name for it).
constexpr int kErrorNoEntry = static_cast<int>(0x80010002);
constexpr char kTestMarker[] = "ux0:data/DAVG00087/save_test.txt";

// What the saved-data manager shows for the slot.
constexpr char kSlotTitle[] = "SCP-087-B Extended Edition";
constexpr char kSlotSubTitle[] = "Settings and progress";
constexpr char kSlotDetail[] = "Your settings and the sections and endings you have reached.";

template <std::size_t N> void CopyUtf16(SceWChar16 (&out)[N], const char *ascii) {
    std::size_t i = 0;
    for (; ascii[i] != '\0' && i + 1 < N; ++i) {
        out[i] = static_cast<SceWChar16>(static_cast<unsigned char>(ascii[i]));
    }
    for (; i < N; ++i) {
        out[i] = 0;
    }
}

void FillSlotParam(SceAppUtilSaveDataSlotParam &param) {
    std::memset(&param, 0, sizeof(param));
    CopyUtf16(param.title, kSlotTitle);
    CopyUtf16(param.subTitle, kSlotSubTitle);
    CopyUtf16(param.detail, kSlotDetail);
}

void FillMountPoint(SceAppUtilSaveDataMountPoint &mount) {
    std::memset(&mount, 0, sizeof(mount));
    std::memcpy(mount.data, kMountPoint, sizeof(kMountPoint)); // "savedata0:" (11 bytes with the terminator)
}

} // namespace

struct SaveData::Impl : core::SaveStorage {
    explicit Impl(SaveData &owner) : owner(owner), log("save.log", Log::Mode::AppendRotating) {}

    SaveData &owner;
    Log log; // main thread before the writer starts and after it ends; the writer thread in between

    core::SaveSlots slots;
    bool slotCreated = false;

    // The writer thread and what it shares with the simulation thread (all under `mutex`).
    Thread thread;
    SceUID mutex = -1;
    SceUID wake = -1;
    core::SavePayload pending;
    bool hasPending = false;
    bool busy = false;
    bool stop = false;
    bool running = false;
    unsigned submitted = 0, written = 0, failed = 0;

    void Lock() { sceKernelLockMutex(mutex, 1, nullptr); }
    void Unlock() { sceKernelUnlockMutex(mutex, 1); }

    // --- core::SaveStorage -------------------------------------------------------------------------------------------
    core::ReadStatus Read(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        got = 0;
        const SceUID fd = sceIoOpen(kMountedPath[slot], SCE_O_RDONLY, 0);
        if (fd < 0) {
            lastReadError = fd;
            return fd == kErrorNoEntry ? core::ReadStatus::Missing : core::ReadStatus::Failed;
        }
        const int n = sceIoRead(fd, buffer, static_cast<SceSize>(capacity));
        sceIoClose(fd);
        if (n < 0) {
            lastReadError = n;
            return core::ReadStatus::Failed;
        }
        got = static_cast<std::size_t>(n);
        return core::ReadStatus::Ok;
    }

    bool Write(int slot, const std::uint8_t *data, std::size_t size) override {
        SceAppUtilSaveDataMountPoint mount;
        FillMountPoint(mount);
        SceAppUtilSaveDataSlotParam param;
        FillSlotParam(param);
        if (!slotCreated) {
            // The slot gives the system its title, subtitle and detail for the saved-data manager. It exists after the
            // first launch (SCE_APPUTIL_ERROR_SAVEDATA_SLOT_EXISTS), which is fine.
            const int created = sceAppUtilSaveDataSlotCreate(kSlotId, &param, &mount);
            log.Write("SAVE: slot create id=%u status=0x%08X%s\n", kSlotId, static_cast<unsigned>(created),
                      created == static_cast<int>(SCE_APPUTIL_ERROR_SAVEDATA_SLOT_EXISTS) ? " (exists)" : "");
            slotCreated = true;
        }
        SceAppUtilSaveDataFileSlot fileSlot;
        std::memset(&fileSlot, 0, sizeof(fileSlot));
        fileSlot.id = kSlotId;
        fileSlot.slotParam = &param;
        SceAppUtilSaveDataFile file;
        std::memset(&file, 0, sizeof(file));
        file.filePath = kRelativePath[slot];
        file.buf = const_cast<std::uint8_t *>(data);
        file.bufSize = static_cast<SceSize>(size);
        file.offset = 0;
        file.mode = SCE_APPUTIL_SAVEDATA_DATA_SAVE_MODE_FILE;
        SceSize requiredKb = 0;
        const int status = sceAppUtilSaveDataDataSave(&fileSlot, &file, 1, &mount, &requiredKb);
        if (status < 0) {
            log.Write("SAVE: DataSave %s FAILED status=0x%08X required_kb=%u\n", kRelativePath[slot],
                      static_cast<unsigned>(status), static_cast<unsigned>(requiredKb));
            return false;
        }
        // Read the file back: what the system reports is not enough, the next launch must be able to read it.
        std::uint8_t back[core::kFileSize + 16];
        std::size_t got = 0;
        const core::ReadStatus read = Read(slot, back, sizeof(back), got);
        const bool same = read == core::ReadStatus::Ok && got == size && std::memcmp(back, data, size) == 0;
        if (!same) {
            log.Write("SAVE: verify %s FAILED read=%d got=%u (DataSave said 0x%08X, read error 0x%08X)\n",
                      kRelativePath[slot], static_cast<int>(read), static_cast<unsigned>(got),
                      static_cast<unsigned>(status), static_cast<unsigned>(lastReadError));
            return false;
        }
        return true;
    }

    int lastReadError = 0;

    // The developer marker (see Load): ux0:data/DAVG00087/save_test.txt holding "a", "b" or "ab" overwrites those slots
    // with garbage (through the same API), once, then the file is removed. For the owner's damaged-save test.
    void ApplyTestMarker() {
        char text[16] = {};
        const SceUID fd = sceIoOpen(kTestMarker, SCE_O_RDONLY, 0);
        if (fd < 0) {
            return;
        }
        const int n = sceIoRead(fd, text, sizeof(text) - 1);
        sceIoClose(fd);
        sceIoRemove(kTestMarker);
        if (n <= 0) {
            return;
        }
        std::uint8_t garbage[core::kFileSize];
        std::memset(garbage, 0xA5, sizeof(garbage));
        for (int i = 0; i < n; ++i) {
            const int slot = text[i] == 'a' || text[i] == 'A' ? 0 : (text[i] == 'b' || text[i] == 'B' ? 1 : -1);
            if (slot >= 0) {
                const bool ok = Write(slot, garbage, sizeof(garbage));
                log.Write("SAVE: test marker: slot %c overwritten with garbage ok=%d\n", slot == 0 ? 'A' : 'B',
                          ok ? 1 : 0);
            }
        }
        log.Flush();
    }

    // --- the writer thread -------------------------------------------------------------------------------------------
    static void Entry(void *user) { static_cast<Impl *>(user)->WriterLoop(); }

    void WriterLoop() {
        for (;;) {
            sceKernelWaitSema(wake, 1, nullptr);
            Lock();
            if (!hasPending) {
                const bool quit = stop;
                Unlock();
                if (quit) {
                    return;
                }
                continue;
            }
            const core::SavePayload payload = pending;
            hasPending = false;
            busy = true;
            Unlock();

            const std::uint64_t t0 = MonotonicMicros();
            const bool ok = slots.Write(*this, payload);
            const std::uint64_t us = MonotonicMicros() - t0;
            NoteFileAccess("write", "savedata0: (save commit)", static_cast<std::uint32_t>(core::kFileSize), t0);
            log.Write("SAVE: write slot=%d seq=%u ok=%d us=%" PRIu64 "\n", ok ? slots.CurrentSlot() : slots.NextSlot(),
                      static_cast<unsigned>(slots.Sequence() + (ok ? 0 : 1)), ok ? 1 : 0, us);
            log.Flush();

            Lock();
            busy = false;
            if (ok) {
                ++written;
            } else {
                ++failed;
            }
            const bool quit =
                stop && !hasPending; // Flush() sets `stop` after its own wait; a late payload is written first
            Unlock();
            if (quit) {
                return;
            }
        }
    }
};

SaveData::SaveData() : impl_(new Impl(*this)) {}

SaveData::~SaveData() {
    Flush();
    delete impl_;
}

core::LoadResult SaveData::Load() {
    Impl &d = *impl_;
    const int appUtil = AppUtilInit();
    d.log.Write("SAVE: SceAppUtil init status=0x%08X\n", static_cast<unsigned>(appUtil));
    d.ApplyTestMarker();

    core::SavePayload payload;
    const core::LoadResult result = d.slots.Load(d, payload);
    static const char *const kOutcome[] = {"loaded", "first launch (no save yet)", "DAMAGED (defaults used)"};
    d.log.Write("SAVE: load outcome=%s slot=%d seq=%u\n", kOutcome[static_cast<int>(result.outcome)], result.slot,
                static_cast<unsigned>(result.sequence));
    for (int i = 0; i < core::kSlotCount; ++i) {
        const core::SlotReport &r = result.slots[i];
        d.log.Write(
            "SAVE:   %s read=%s bytes=%u %s%s seq=%u\n", kRelativePath[i],
            r.read == core::ReadStatus::Ok ? "ok" : (r.read == core::ReadStatus::Missing ? "missing" : "FAILED"),
            static_cast<unsigned>(r.bytes), r.read == core::ReadStatus::Ok ? "decode=" : "",
            r.read == core::ReadStatus::Ok ? core::DecodeStatusText(r.decode) : "", static_cast<unsigned>(r.sequence));
    }
    const core::SaveSettings &s = payload.settings;
    d.log.Write("SAVE: settings language=%u power_mode=%u brightness=%d gamma_x100=%u sensitivity=%.2f | progress "
                "lower=%u second=%u last_section=%u intro=%u endings=0x%X deaths=%u runs=%u deepest_floor=%u\n",
                s.language, s.powerMode, s.brightness, s.gammaX100, static_cast<double>(s.lookSensitivity),
                payload.progress.reachedLowerSector, payload.progress.reachedSecondArea, payload.progress.lastSection,
                payload.progress.introSeen, payload.progress.endingsSeen, payload.progress.deaths,
                payload.progress.runsStarted, payload.progress.deepestFloor);

    core::Save().Reset(payload);
    core::Save().SetSink(this);

    d.mutex = sceKernelCreateMutex("save_mutex", 0, 0, nullptr);
    d.wake = sceKernelCreateSema("save_wake", 0, 0, 1, nullptr);
    if (d.mutex >= 0 && d.wake >= 0 && d.thread.Start("save_writer", 0, &Impl::Entry, &d)) {
        d.running = true;
    } else {
        d.log.Write("SAVE: the writer thread did not start (mutex 0x%08X, sema 0x%08X): nothing will be saved\n",
                    static_cast<unsigned>(d.mutex), static_cast<unsigned>(d.wake));
    }
    if (result.repaired) { // D-186
        d.log.Write(
            "SAVE: repaired: the second area was unlocked without the lower sector; the lower sector is unlocked "
            "now%s\n",
            d.running ? " (written back)" : "");
    }
    if ((result.outcome != core::LoadOutcome::Loaded || result.repaired) && d.running) {
        // A first launch creates the files (silently); a damaged load replaces them with the defaults, so the player
        // is told once and the next launch finds a valid slot; a repaired load is written back once (D-186).
        core::Save().RequestWrite();
        core::Save().Commit();
    }
    d.log.Flush();
    return result;
}

void SaveData::Submit(const core::SavePayload &payload) {
    Impl &d = *impl_;
    if (!d.running) {
        return;
    }
    d.Lock();
    d.pending = payload;
    d.hasPending = true;
    ++d.submitted;
    d.Unlock();
    sceKernelSignalSema(d.wake, 1);
}

void SaveData::Flush() {
    Impl &d = *impl_;
    if (!d.running) {
        return;
    }
    // Wait for the pending and the running write (the writer's own order: it takes the pending payload when woken).
    for (int i = 0; i < 2000; ++i) {
        d.Lock();
        const bool idle = !d.hasPending && !d.busy;
        d.Unlock();
        if (idle) {
            break;
        }
        sceKernelDelayThread(1000);
    }
    d.Lock();
    d.stop = true;
    d.Unlock();
    sceKernelSignalSema(d.wake, 1);
    d.thread.Join();
    d.running = false;
    d.log.Write("SAVE: stopped submitted=%u written=%u failed=%u\n", d.submitted, d.written, d.failed);
    d.log.Flush();
}

} // namespace platform
