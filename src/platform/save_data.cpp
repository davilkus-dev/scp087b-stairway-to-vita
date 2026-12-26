#include "platform/save_data.h"

#include "platform/app_util.h"
#include "platform/io_watch.h"
#include "platform/runtime.h"

#include <psp2/apputil.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>

#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <cstring>

namespace platform {
namespace {

// The two files of plan section 19, relative to the save data directory (mounted as savedata0:).
constexpr const char *kRelativePath[core::kSlotCount] = {"save_a.bin", "save_b.bin"};
constexpr const char *kMountedPath[core::kSlotCount] = {"savedata0:/save_a.bin", "savedata0:/save_b.bin"};
// The two files of the saved run (D-197, core/run_save.h).
constexpr const char *kRunRelativePath[core::kRunSlotCount] = {"run_a.bin", "run_b.bin"};
constexpr const char *kRunMountedPath[core::kRunSlotCount] = {"savedata0:/run_a.bin", "savedata0:/run_b.bin"};
constexpr char kMountPoint[] = "savedata0:";
// A removal of the saved run that failed is tried again this many times, this far apart, then at every later wake.
constexpr int kDropQuickRetries = 3;
constexpr unsigned kDropRetryUs = 500000;
constexpr unsigned kSlotId = 0; // the one slot of the save data (title, subtitle and detail shown by the system)
// sceIoOpen's result for a file that does not exist: the Vita's ENOENT, 0x80010000 | 2 (ARM errno numbering of the SCE
// kernel; the VitaSDK headers have no name for it).
constexpr int kErrorNoEntry = static_cast<int>(0x80010002);
constexpr char kTestMarker[] = "ux0:data/DAVG00087/save_test.txt";

// What the saved-data manager shows for the slot.
constexpr char kSlotTitle[] = "SCP-087-B Extended Edition";
constexpr char kSlotSubTitle[] = "Settings and progress";
constexpr char kSlotDetail[] = "Your settings, progress and saved run.";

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

struct SaveData::Impl : core::SaveStorage, core::RunStorage {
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

    // The saved run: what waits (under `mutex`) ...
    bool runWaiting = false; // runInfo, runPayload, runSize are to be stored
    bool runStoring = false; // the writer is storing one now
    bool dropOwed = false;   // the saved run is to be removed
    int dropFailures = 0;    // of the removal that is owed, since it was asked for
    core::RunInfo runInfo;
    std::size_t runSize = 0;
    std::uint8_t runPayload[core::kRunPayloadCapacity];
    unsigned runsWritten = 0, runsFailed = 0, runsRemoved = 0;
    std::atomic<bool> runPending{false}; // RunWritePending: written under `mutex`, read by any thread
    // ... and what only the thread that writes uses (the main thread at boot, then the writer): no thread of the game has
    // room for these on its stack
    core::RunSlots runSlots;
    std::uint8_t runWriting[core::kRunFileSize];
    std::uint8_t readBack[core::kRunFileSize + 16]; // the verify of every write; larger than any file, to see a longer one

    void Lock() { sceKernelLockMutex(mutex, 1, nullptr); }
    void Unlock() { sceKernelUnlockMutex(mutex, 1); }

    // --- core::SaveStorage -------------------------------------------------------------------------------------------
    core::ReadStatus Read(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        return ReadFile(kMountedPath[slot], buffer, capacity, got);
    }
    bool Write(int slot, const std::uint8_t *data, std::size_t size) override {
        return WriteFile(kRelativePath[slot], kMountedPath[slot], data, size);
    }

    // --- core::RunStorage --------------------------------------------------------------------------------------------
    ReadStatus ReadRun(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        const core::ReadStatus read = ReadFile(kRunMountedPath[slot], buffer, capacity, got);
        return read == core::ReadStatus::Ok ? ReadStatus::Ok
                                            : (read == core::ReadStatus::Missing ? ReadStatus::Missing : ReadStatus::Failed);
    }
    bool WriteRun(int slot, const std::uint8_t *data, std::size_t size) override {
        return WriteFile(kRunRelativePath[slot], kRunMountedPath[slot], data, size);
    }

    // --- one file of the save data -----------------------------------------------------------------------------------
    core::ReadStatus ReadFile(const char *path, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) {
        got = 0;
        const SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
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

    // Replaces the whole file and reads it back.
    bool WriteFile(const char *relativePath, const char *mountedPath, const std::uint8_t *data, std::size_t size) {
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
        file.filePath = relativePath;
        file.buf = const_cast<std::uint8_t *>(data);
        file.bufSize = static_cast<SceSize>(size);
        file.offset = 0;
        file.mode = SCE_APPUTIL_SAVEDATA_DATA_SAVE_MODE_FILE;
        SceSize requiredKb = 0;
        const int status = sceAppUtilSaveDataDataSave(&fileSlot, &file, 1, &mount, &requiredKb);
        if (status < 0) {
            log.Write("SAVE: DataSave %s FAILED status=0x%08X required_kb=%u\n", relativePath,
                      static_cast<unsigned>(status), static_cast<unsigned>(requiredKb));
            return false;
        }
        // Read the file back: what the system reports is not enough, the next launch must be able to read it.
        std::size_t got = 0;
        const core::ReadStatus read = ReadFile(mountedPath, readBack, sizeof(readBack), got);
        const bool same = read == core::ReadStatus::Ok && got == size && std::memcmp(readBack, data, size) == 0;
        if (!same) {
            log.Write("SAVE: verify %s FAILED read=%d got=%u (DataSave said 0x%08X, read error 0x%08X)\n",
                      relativePath, static_cast<int>(read), static_cast<unsigned>(got),
                      static_cast<unsigned>(status), static_cast<unsigned>(lastReadError));
            return false;
        }
        return true;
    }

    int lastReadError = 0;

    // The developer marker (see Load): ux0:data/DAVG00087/save_test.txt holding "a", "b" or "ab" overwrites those slots
    // with garbage (through the same API), once, then the file is removed. For the owner's damaged-save test. "c" and "d"
    // do the same to run_a.bin and run_b.bin, the saved run (D-197); all four can be combined.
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
        std::memset(runWriting, 0xA5, sizeof(runWriting));
        for (int i = 0; i < n; ++i) {
            const int slot = text[i] == 'a' || text[i] == 'A' ? 0 : (text[i] == 'b' || text[i] == 'B' ? 1 : -1);
            if (slot >= 0) {
                const bool ok = Write(slot, runWriting, core::kFileSize);
                log.Write("SAVE: test marker: slot %c overwritten with garbage ok=%d\n", slot == 0 ? 'A' : 'B',
                          ok ? 1 : 0);
            }
            const int runSlot = text[i] == 'c' || text[i] == 'C' ? 0 : (text[i] == 'd' || text[i] == 'D' ? 1 : -1);
            if (runSlot >= 0) {
                const bool ok = WriteRun(runSlot, runWriting, core::kRunFileSize);
                log.Write("SAVE: test marker: %s overwritten with garbage ok=%d\n", kRunRelativePath[runSlot], ok ? 1 : 0);
            }
        }
        log.Flush();
    }

    // --- the writer thread -------------------------------------------------------------------------------------------
    static void Entry(void *user) { static_cast<Impl *>(user)->WriterLoop(); }

    // Every Submit sets its work under the lock BEFORE it signals, and a wake takes work until none is left. So the
    // semaphore's count of at most 1 loses nothing: a signal that finds it already at 1 belongs to a wake that is still to
    // come and that sees all of the work. (A wake that finds nothing goes back to sleep.)
    void WriterLoop() {
        for (;;) {
            Lock();
            const bool retrySoon = dropOwed && dropFailures <= kDropQuickRetries;
            Unlock();
            SceUInt timeout = kDropRetryUs;
            sceKernelWaitSema(wake, 1, retrySoon ? &timeout : nullptr);
            bool dropTried = false; // at most one attempt per wake
            while (WriteNext(dropTried)) {
            }
            Lock();
            const bool quit = stop && !hasPending && !runWaiting; // a late payload is written first
            Unlock();
            if (quit) {
                return;
            }
        }
    }

    // Does one piece of the waiting work, the saved run's first. False if there is none.
    bool WriteNext(bool &dropTried) {
        Lock();
        if (runWaiting) {
            StoreRun(); // unlocks
            return true;
        }
        if (dropOwed && !dropTried) {
            dropTried = true;
            RemoveRun(); // unlocks
            return true;
        }
        if (hasPending) {
            WriteSettings(); // unlocks
            return true;
        }
        Unlock();
        return false;
    }

    // Locked on entry, unlocked on return.
    void StoreRun() {
        const core::RunInfo info = runInfo;
        const std::size_t size = runSize;
        std::memcpy(runWriting, runPayload, size);
        const bool owed = dropOwed; // the run that is to go is older than this one: storing this one settles it
        dropOwed = false;
        runWaiting = false;
        runStoring = true;
        busy = true;
        Unlock();

        const std::uint64_t t0 = MonotonicMicros();
        const bool ok = runSlots.Store(*this, info, runWriting, size);
        const std::uint64_t us = MonotonicMicros() - t0;
        NoteFileAccess("write", "savedata0: (saved run)", static_cast<std::uint32_t>(core::kRunFileSize), t0);
        log.Write("SAVE: run write %s seq=%u ok=%d us=%" PRIu64 " section=%u floor=%u classic=%u payload=%u%s\n",
                  kRunRelativePath[ok ? runSlots.CurrentSlot() : runSlots.NextSlot()],
                  static_cast<unsigned>(runSlots.Sequence() + (ok ? 0 : 1)), ok ? 1 : 0, us, info.section, info.floor,
                  info.classicBalance, static_cast<unsigned>(size),
                  ok ? "" : (owed ? " (the older run is removed next)" : " (the save before it stays)"));
        log.Flush();

        Lock();
        busy = false;
        runStoring = false;
        runPending.store(runWaiting, std::memory_order_release);
        if (ok) {
            ++runsWritten;
        } else {
            ++runsFailed;
            dropOwed = dropOwed || owed;
        }
        Unlock();
    }

    // Locked on entry, unlocked on return.
    void RemoveRun() {
        dropOwed = false; // taken; a removal asked for from here on is another one
        busy = true;
        Unlock();

        const std::uint64_t t0 = MonotonicMicros();
        const std::uint32_t before = runSlots.Sequence();
        const bool ok = runSlots.Drop(*this);
        const std::uint64_t us = MonotonicMicros() - t0;
        NoteFileAccess("write", "savedata0: (saved run)", static_cast<std::uint32_t>(core::kRunFileSize), t0);
        log.Write("SAVE: run removed ok=%d marks=%u seq=%u us=%" PRIu64 "%s\n", ok ? 1 : 0,
                  static_cast<unsigned>(runSlots.Sequence() - before), static_cast<unsigned>(runSlots.Sequence()), us,
                  ok ? "" : " (it is tried again)");
        log.Flush();

        Lock();
        busy = false;
        if (ok) {
            ++runsRemoved;
        } else {
            dropOwed = true;
            ++dropFailures;
        }
        Unlock();
    }

    // Locked on entry, unlocked on return.
    void WriteSettings() {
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
        Unlock();
    }

    // Boot, main thread, before the writer starts: the two files of the saved run into core::RunSave(). True if they are
    // to be replaced by "no run" marks: nothing in them can be continued, and something is there that is no such mark (a
    // damaged file, another version's, or the older copy of a run whose removal was cut short).
    bool LoadRun() {
        core::RunRecord record;
        const core::RunLoad outcome = runSlots.Load(*this, record);
        static const char *const kOutcome[] = {"no saved run", "a saved run", "DAMAGED", "OTHER VERSION"};
        log.Write("SAVE: run load outcome=%s current=%s seq=%u section=%u floor=%u classic=%u payload=%u\n",
                  kOutcome[static_cast<int>(outcome)],
                  runSlots.CurrentSlot() < 0 ? "-" : kRunRelativePath[runSlots.CurrentSlot()],
                  static_cast<unsigned>(runSlots.Sequence()), record.info.section, record.info.floor,
                  record.info.classicBalance, static_cast<unsigned>(record.payloadSize));
        bool replace = false;
        for (int i = 0; i < core::kRunSlotCount; ++i) {
            const core::RunSlots::Report &r = runSlots.SlotReport(i);
            const bool ok = r.read == ReadStatus::Ok;
            log.Write("SAVE:   %s read=%s bytes=%u %s%s seq=%u\n", kRunRelativePath[i],
                      ok ? "ok" : (r.read == ReadStatus::Missing ? "missing" : "FAILED"), static_cast<unsigned>(r.bytes),
                      ok ? "decode=" : "", ok ? core::RunDecodeText(r.decode) : "", static_cast<unsigned>(r.sequence));
            replace = replace || (r.read != ReadStatus::Missing && !(ok && r.decode == core::RunDecode::NoRun));
        }
        core::RunSave().Reset(outcome, record.info, runSlots.File() + core::kRunHeaderSize, record.payloadSize);
        return replace && outcome != core::RunLoad::Run;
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
    const bool replaceRun = d.LoadRun();
    core::RunSave().SetSink(this);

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
    if (replaceRun) {
        SubmitRunDrop();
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

void SaveData::SubmitRun(const core::RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize) {
    Impl &d = *impl_;
    if (!d.running || payload == nullptr || payloadSize == 0 || payloadSize > core::kRunPayloadCapacity) {
        return;
    }
    d.Lock();
    d.runInfo = info;
    d.runSize = payloadSize;
    std::memcpy(d.runPayload, payload, payloadSize);
    d.runWaiting = true;
    d.runPending.store(true, std::memory_order_release);
    d.Unlock();
    sceKernelSignalSema(d.wake, 1);
}

void SaveData::SubmitRunDrop() {
    Impl &d = *impl_;
    if (!d.running) {
        return;
    }
    d.Lock();
    d.runWaiting = false; // it never reaches the card
    d.dropOwed = true;
    d.dropFailures = 0;
    d.runPending.store(d.runStoring, std::memory_order_release);
    d.Unlock();
    sceKernelSignalSema(d.wake, 1);
}

bool SaveData::RunWritePending() const {
    return impl_->runPending.load(std::memory_order_acquire);
}

void SaveData::Flush() {
    Impl &d = *impl_;
    if (!d.running) {
        return;
    }
    // Wait for the pending and the running write (the writer's own order: it takes the pending payload when woken). A
    // removal of the saved run that keeps failing is waited for only while its quick retries last; `stop` below wakes the
    // writer, which tries it once more before it ends.
    for (int i = 0; i < 2000; ++i) {
        d.Lock();
        const bool idle = !d.hasPending && !d.busy && !d.runWaiting && !(d.dropOwed && d.dropFailures <= kDropQuickRetries);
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
    d.log.Write("SAVE: stopped submitted=%u written=%u failed=%u | runs written=%u failed=%u removed=%u%s\n", d.submitted,
                d.written, d.failed, d.runsWritten, d.runsFailed, d.runsRemoved,
                d.dropOwed ? " (A REMOVAL IS STILL OWED)" : "");
    d.log.Flush();
}

} // namespace platform
