#include "resource_set.h"

#include "engine/assets/pack.h"
#include "engine/render/spill_check.h"
#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <new>

namespace render {
namespace {

// Entry types of the pack format (docs/ASSETS.md).
constexpr std::uint8_t kEntryTexture = 1;
constexpr std::uint8_t kEntryMesh = 4;
constexpr std::uint8_t kEntryFont = 5;

constexpr std::uint32_t kMenuPackId = 0; // M6 step 6.1: the menu font (D-148 item 2) is in the menu pack (plan 14)
constexpr std::uint32_t kGamePackId = 1;
constexpr std::uint32_t kEnPackId = 2;
constexpr std::uint32_t kRuPackId = 3;

// M7 step 7.4 (D-156). The render thread's slice between two frames of the loading screen: at most this long (an entry is never split, so
// one that is bigger runs over; D-194: an entry of at least kOwnSliceBytes is the only one of its slice) and at most this many stored bytes (vitaGL keeps temporary memory for uploads until a frame is swapped, as
// the 2 MiB per frame of M3 step 3.2), and this many frames after the last upload so that vitaGL can free that memory.
constexpr std::uint64_t kSliceMicros = 6000;
constexpr std::uint64_t kSliceBytes = 2u * 1024 * 1024;
// D-194: a 1024 x 1024 texture's upload (with the wait of D-175 after every level) does not fit behind other work in a frame.
constexpr std::uint32_t kOwnSliceBytes = 256u * 1024;
constexpr unsigned kSettleFrames = 3;
// The staging ring: reads run ahead of the uploads by at most this much (the reads are the slow side: 11.8 MB/s against about 100 MB/s of
// uploads, so a small ring is enough); never less than two of the largest entry. The loader runs on core 1 (D-156).
constexpr std::size_t kStagingBytes = 4u * 1024 * 1024;
constexpr int kLoaderCore = 1;

constexpr std::size_t kBufferAlign = 4096;

const char *TypeName(ResourceSet::Type type) {
    switch (type) {
    case ResourceSet::kTexture:
        return "textures";
    case ResourceSet::kMesh:
        return "meshes";
    default:
        return "fonts";
    }
}

unsigned long Ms(std::uint64_t micros) {
    return static_cast<unsigned long>((micros + 500) / 1000);
}

// Tenths of MiB, for the log.
unsigned long TenthsMiB(std::uint64_t bytes) {
    return static_cast<unsigned long>(bytes * 10 / (1024 * 1024));
}

// Tenths of MB/s (1 MB = 1e6 bytes), so the log needs no float printf.
unsigned long TenthsMBps(std::uint64_t bytes, std::uint64_t micros) {
    if (micros == 0) {
        return 0;
    }
    return static_cast<unsigned long>(bytes * 10 / micros); // bytes/us == MB/s (1e6 bytes/s)
}

template <class T> const T *FindByName(const std::vector<T> &items, const char *name) {
    std::size_t low = 0;
    std::size_t high = items.size();
    while (low < high) {
        const std::size_t mid = (low + high) / 2;
        const int order = items[mid].name.compare(name);
        if (order == 0) {
            return &items[mid];
        }
        if (order < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return nullptr;
}

template <class T> const char *FirstDuplicate(const std::vector<T> &items) {
    for (std::size_t i = 1; i < items.size(); ++i) {
        if (items[i].name == items[i - 1].name) {
            return items[i].name.c_str();
        }
    }
    return nullptr;
}

} // namespace

const Texture *ResourceSet::FindTexture(const char *name) const {
    const NamedTexture *found = FindByName(textures_, name);
    return found != nullptr ? &found->value : nullptr;
}

const Mesh *ResourceSet::FindMesh(const char *name) const {
    const NamedMesh *found = FindByName(meshes_, name);
    return found != nullptr ? &found->value : nullptr;
}

const Font *ResourceSet::FindFont(const char *name) const {
    const NamedFont *found = FindByName(fonts_, name);
    return found != nullptr ? &found->value : nullptr;
}

void ResourceSet::Unload() {
    for (NamedTexture &t : textures_) {
        DestroyTexture(t.value);
    }
    for (NamedMesh &m : meshes_) {
        DestroyMesh(m.value);
    }
    for (NamedFont &f : fonts_) {
        DestroyFont(f.value);
    }
    textures_.clear();
    textures_.shrink_to_fit();
    meshes_.clear();
    meshes_.shrink_to_fit();
    fonts_.clear();
    fonts_.shrink_to_fit();
    for (TypeStats &s : stats_) {
        s = TypeStats{};
    }
    totalMicros_ = 0;
    loaded_ = false;
}

namespace {

// Opens one pack and reads the entry `name` of the wanted type into `buffer`; `entry` is a copy of its table record.
bool ReadEntry(const char *path, std::uint32_t packId, const char *name, std::uint8_t type, assets::Entry &entry,
               std::vector<std::uint8_t> &buffer, const char *&error) {
    assets::Pack pack;
    const assets::Status status = pack.Open(path, packId);
    if (status != assets::Status::Ok) {
        error = assets::StatusText(status);
        return false;
    }
    const std::uint32_t index = pack.Find(name);
    const assets::Entry *found = index == assets::Pack::kNotFound ? nullptr : pack.At(index);
    if (found == nullptr || found->type != type) {
        error = "no such entry of that type in the pack";
        return false;
    }
    entry = *found;
    buffer.resize(entry.dataSize);
    const assets::Status read = pack.Read(index, buffer.data(), buffer.size());
    if (read != assets::Status::Ok) {
        error = assets::StatusText(read);
        return false;
    }
    return true;
}

} // namespace

bool LoadLanguageTexture(Language language, const char *name, Texture &out, const char *&error) {
    error = nullptr;
    const char *path = language == Language::English ? "app0:assets/en.pak" : "app0:assets/ru.pak";
    assets::Entry entry;
    std::vector<std::uint8_t> buffer;
    if (!ReadEntry(path, language == Language::English ? kEnPackId : kRuPackId, name, kEntryTexture, entry, buffer,
                   error)) {
        return false;
    }
    return CreateTexture(entry, buffer.data(), buffer.size(), out, error);
}

bool LoadGameTexture(const char *name, Texture &out, const char *&error) {
    error = nullptr;
    assets::Entry entry;
    std::vector<std::uint8_t> buffer;
    if (!ReadEntry("app0:assets/game.pak", kGamePackId, name, kEntryTexture, entry, buffer, error)) {
        return false;
    }
    return CreateTexture(entry, buffer.data(), buffer.size(), out, error);
}

bool LoadGameFont(const char *name, Font &out, const char *&error) {
    error = nullptr;
    assets::Entry entry;
    std::vector<std::uint8_t> buffer;
    if (!ReadEntry("app0:assets/game.pak", kGamePackId, name, kEntryFont, entry, buffer, error)) {
        return false;
    }
    return CreateFont(entry, buffer.data(), buffer.size(), out, error);
}

bool LoadMenuTexture(const char *name, Texture &out, const char *&error) {
    error = nullptr;
    assets::Entry entry;
    std::vector<std::uint8_t> buffer;
    if (!ReadEntry("app0:assets/menu.pak", kMenuPackId, name, kEntryTexture, entry, buffer, error)) {
        return false;
    }
    return CreateTexture(entry, buffer.data(), buffer.size(), out, error);
}

bool LoadMenuFont(const char *name, Font &out, const char *&error) {
    error = nullptr;
    assets::Entry entry;
    std::vector<std::uint8_t> buffer;
    if (!ReadEntry("app0:assets/menu.pak", kMenuPackId, name, kEntryFont, entry, buffer, error)) {
        return false;
    }
    return CreateFont(entry, buffer.data(), buffer.size(), out, error);
}

bool ResourceSet::SwitchLanguage(Language to, platform::Log &log, const LoadHooks &hooks) {
    if (!loaded_) {
        log.Write("RESOURCES: FAIL language switch: nothing is loaded\n");
        log.Flush();
        return false;
    }
    if (to == language_) {
        return true;
    }
    const std::uint64_t startUs = platform::MonotonicMicros();
    const char *packFile = to == Language::English ? "app0:assets/en.pak" : "app0:assets/ru.pak";
    const auto fail = [&](const char *entry, const char *reason) {
        log.Write("RESOURCES: FAIL language switch %s: %s\n", entry, reason);
        log.Flush();
        return false;
    };
    assets::Pack pack;
    const assets::Status opened = pack.Open(packFile, to == Language::English ? kEnPackId : kRuPackId);
    if (opened != assets::Status::Ok) {
        return fail(packFile, assets::StatusText(opened));
    }
    // --- the names first: every texture of the pack has a language slot of the same name, no slot is left over, and the pack
    // holds no mesh or font (this function replaces textures only)
    std::vector<NamedTexture *> slots;
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        const assets::Entry *e = pack.At(i);
        if (e->type == kEntryMesh || e->type == kEntryFont) {
            return fail(packFile, "the language pack holds a mesh or a font (not supported by the switch)");
        }
        if (e->type != kEntryTexture) {
            continue;
        }
        const assets::Name nameView = pack.PathOf(*e);
        const std::string name(nameView.data, nameView.length);
        NamedTexture *slot = nullptr;
        for (NamedTexture &t : textures_) {
            if (t.language && t.name == name) {
                slot = &t;
                break;
            }
        }
        if (slot == nullptr) {
            return fail(name.c_str(), "no picture of that name in the language set that is loaded");
        }
        for (const NamedTexture *seen : slots) {
            if (seen == slot) {
                return fail(name.c_str(), "listed twice");
            }
        }
        slots.push_back(slot);
    }
    std::size_t languageSlots = 0;
    for (const NamedTexture &t : textures_) {
        languageSlots += t.language ? 1u : 0u;
    }
    if (languageSlots != slots.size()) {
        return fail(packFile, "the two language packs do not hold the same pictures");
    }

    // --- then the loader reads the pack: the pictures for this thread, the sounds for `hooks.direct`; a new picture is made before
    // the old one goes (ReplaceLanguageTexture)
    const std::uint32_t id = to == Language::English ? kEnPackId : kRuPackId;
    std::vector<assets::LoadJob> jobs;
    assets::AppendJobs(jobs, pack, id, assets::kGraphicsTypes, hooks.direct != nullptr ? assets::kSoundTypes : 0u);
    const auto leftOut = [&](const assets::LoadJob &job) {
        const assets::Name nameView = pack.PathOf(*pack.At(job.entry));
        const std::string name(nameView.data, nameView.length);
        if (job.kind == assets::JobKind::Direct) {
            return hooks.skip != nullptr && hooks.skip(name.c_str()); // an intro voice that was never loaded
        }
        for (const NamedTexture *const slot : slots) {
            if (slot->name == name && slot->skipped) { // still left out: LoadSkipped reads it from the new pack when it is needed
                return true;
            }
        }
        return false;
    };
    jobs.erase(std::remove_if(jobs.begin(), jobs.end(), leftOut), jobs.end());
    load_ = LoadState{};
    load_.startUs = startUs;
    load_.switching = true;
    languageId_ = id;
    std::uint32_t largest = 0;
    for (const assets::LoadJob &job : jobs) {
        const std::uint32_t size = pack.At(job.entry)->dataSize;
        if (job.kind == assets::JobKind::Staged) {
            load_.graphicsBytes += size;
            largest = std::max(largest, size);
        } else {
            load_.directBytes += size;
        }
    }
    assets::LoaderOptions options;
    options.stagingBytes = std::max<std::size_t>(kStagingBytes, 2 * (static_cast<std::size_t>(largest) + kBufferAlign));
    options.core = kLoaderCore;
    options.paused = hooks.paused;
    options.direct = hooks.direct;
    options.user = hooks.user;
    const platform::FreeMemory freeStart = platform::QueryFreeMemory();
    load_.minFree = freeStart;
    if (!freeStart.valid) {
        load_.minFree.user = load_.minFree.cdram = load_.minFree.phycont = ~0u;
    }
    if (!RunFrames(jobs, options, hooks, loaderStats_, log)) {
        log.Write("RESOURCES: FAIL language switch: the load stopped\n");
        log.Flush();
        return false;
    }
    language_ = to;
    log.Write("RESOURCES: language switch to %s: %lu pictures replaced in place, %lu.%lu MiB of pictures and %lu.%lu MiB of sounds read, "
              "%lu ms (reader %lu ms, sound set-up %lu ms, longest upload %lu ms, %s)\n",
              to == Language::English ? "en" : "ru", static_cast<unsigned long>(slots.size()), TenthsMiB(load_.graphicsBytes) / 10,
              TenthsMiB(load_.graphicsBytes) % 10, TenthsMiB(load_.directBytes) / 10, TenthsMiB(load_.directBytes) % 10,
              Ms(platform::MonotonicMicros() - startUs), Ms(loaderStats_.readerMicros), Ms(loaderStats_.handlerMicros),
              Ms(load_.maxEntryMicros), load_.maxEntryName.c_str());
    log.Flush();
    return true;
}

// The new picture of a language slot, in place: the scene, the overlay and the meshes keep their pointer.
bool ResourceSet::ReplaceLanguageTexture(const char *name, const assets::Entry &entry, const std::uint8_t *data, const char *&error) {
    NamedTexture *found = const_cast<NamedTexture *>(FindByName(textures_, name)); // one of textures_, which this object owns
    if (found == nullptr || !found->language) {
        error = "no picture of that name in the language set that is loaded";
        return false;
    }
    NamedTexture &slot = *found;
    Texture fresh;
    if (!CreateTexture(entry, data, entry.dataSize, fresh, error)) {
        return false;
    }
    const bool lodBiased = slot.value.lodBiased;
    DestroyTexture(slot.value);
    slot.value = fresh; // same address
    if (lodBiased) {    // D-173: the new GL texture starts at bias 0
        EnableTextureLodBias(slot.value);
    }
    return true;
}

bool ResourceSet::LoadMenu(platform::Log &log, const LoadHooks &hooks) {
    return RunLoad(false, Language::English, log, hooks);
}

bool ResourceSet::LoadGame(Language language, platform::Log &log, const LoadHooks &hooks) {
    return RunLoad(true, language, log, hooks);
}

namespace {

const char *PackFileOf(std::uint32_t set) {
    switch (set) {
    case kMenuPackId:
        return "menu.pak";
    case kGamePackId:
        return "game.pak";
    case kEnPackId:
        return "en.pak";
    default:
        return "ru.pak";
    }
}

} // namespace

// The whole load (M7 step 7.4, D-156). The loader thread (assets/pack_loader.h) reads the entries in file order; this function, on the
// render thread, turns what it staged into GPU objects in slices and hands the loop to `hooks.frame` between slices, so that the loading
// screen keeps its 60 Hz whatever the loader is doing.
bool ResourceSet::RunLoad(bool game, Language language, platform::Log &log, const LoadHooks &hooks) {
    Unload();
    language_ = language;
    load_ = LoadState{};
    load_.startUs = platform::MonotonicMicros();
    const char *languagePack = language == Language::English ? "en.pak" : "ru.pak";
    const std::uint32_t languageId = language == Language::English ? kEnPackId : kRuPackId;
    languageId_ = languageId;

    const auto fail = [&](const char *pack, const char *entry, const char *reason) {
        log.Write("RESOURCES: FAIL %s %s: %s\n", pack, entry, reason);
        log.Flush();
        Unload();
        return false;
    };

    // --- Open the packs. The menu set: menu.pak (graphics). The game set: game.pak and the language pack (graphics and sounds) and
    // menu.pak (its sounds only, read for the sound bank when a handler for them is given).
    struct PackSlot {
        const char *file;
        std::uint32_t id;
        assets::Pack pack;
        std::uint32_t staged, direct; // type masks
    };
    const std::uint32_t soundTypes = hooks.direct != nullptr ? assets::kSoundTypes : 0u;
    PackSlot packs[3] = {{"menu.pak", kMenuPackId, {}, game ? 0u : assets::kGraphicsTypes, game ? soundTypes : 0u},
                         {"game.pak", kGamePackId, {}, assets::kGraphicsTypes, soundTypes},
                         {languagePack, languageId, {}, assets::kGraphicsTypes, soundTypes}};
    PackSlot *first = &packs[0];
    PackSlot *end = game ? &packs[3] : &packs[1];
    std::vector<assets::LoadJob> jobs;
    for (PackSlot *slotPtr = first; slotPtr != end; ++slotPtr) {
        PackSlot &slot = *slotPtr;
        if (slot.staged == 0 && slot.direct == 0) {
            continue;
        }
        char path[48];
        std::snprintf(path, sizeof(path), "app0:assets/%s", slot.file);
        const assets::Status status = slot.pack.Open(path, slot.id);
        if (status != assets::Status::Ok) {
            return fail(slot.file, "(pack)", assets::StatusText(status));
        }
        log.Write("RESOURCES: pack %s entries=%" PRIu32 " size=%" PRIu32 "\n", slot.file, slot.pack.EntryCount(), slot.pack.FileSize());
        assets::AppendJobs(jobs, slot.pack, slot.id, slot.staged, slot.direct);
    }
    if (hooks.skip != nullptr) {
        const auto leftOut = [&](const assets::LoadJob &job) {
            const assets::Entry &entry = *job.pack->At(job.entry);
            const assets::Name nameView = job.pack->PathOf(entry);
            const std::string name(nameView.data, nameView.length);
            if (!hooks.skip(name.c_str())) {
                return false;
            }
            if (entry.type == kEntryTexture && job.set == languageId_) {
                NamedTexture slot;
                slot.name = name;
                slot.language = true;
                slot.skipped = true;
                textures_.push_back(static_cast<NamedTexture &&>(slot));
            }
            log.Write("RESOURCES: not loaded now: %s\n", name.c_str());
            return true;
        };
        jobs.erase(std::remove_if(jobs.begin(), jobs.end(), leftOut), jobs.end());
    }

    // --- The sizes: what the render thread will make, what the loader hands to the handler, the largest staged entry
    std::uint32_t largest = 0;
    for (const assets::LoadJob &job : jobs) {
        const std::uint32_t size = job.pack->At(job.entry)->dataSize;
        if (job.kind == assets::JobKind::Staged) {
            load_.graphicsBytes += size;
            largest = std::max(largest, size);
        } else if (job.pack->At(job.entry)->type != assets::kTypeOggStream) { // a streamed sound reads nothing here (D-176)
            load_.directBytes += size;
        }
    }
    assets::LoaderOptions options;
    options.stagingBytes = std::max<std::size_t>(kStagingBytes, 2 * (static_cast<std::size_t>(largest) + kBufferAlign));
    options.core = kLoaderCore;
    options.paused = hooks.paused;
    options.direct = hooks.direct;
    options.user = hooks.user;
    log.Write("RESOURCES: language=%s, %lu entries to read: graphics %lu.%lu MiB (largest entry %lu bytes), sounds %lu.%lu MiB; "
              "staging ring %lu KiB, loader thread on core %d\n",
              language == Language::English ? "en" : "ru", static_cast<unsigned long>(jobs.size()),
              TenthsMiB(load_.graphicsBytes) / 10, TenthsMiB(load_.graphicsBytes) % 10, static_cast<unsigned long>(largest),
              TenthsMiB(load_.directBytes) / 10, TenthsMiB(load_.directBytes) % 10, static_cast<unsigned long>(options.stagingBytes >> 10),
              kLoaderCore);

    load_.memoryStart = TakeMemorySnapshot();
    LogMemory(log, "before loading", load_.memoryStart);
    load_.minFree = load_.memoryStart.kernel;
    if (!load_.minFree.valid) {
        load_.minFree.user = load_.minFree.cdram = load_.minFree.phycont = ~0u;
    }

    assets::LoaderStats read;
    if (!RunFrames(jobs, options, hooks, read, log)) {
        Unload();
        return false;
    }
    return EndLoad(read, log);
}

// The loader's worker thread (D-194): a mesh's preparation, so that the render thread only has to make its buffers.
const char *ResourceSet::PrepareThunk(void *self, std::uint32_t jobIndex, const assets::LoadJob &job, const std::uint8_t *data,
                                      std::uint32_t size) {
    LoadState &load = static_cast<ResourceSet *>(self)->load_;
    const assets::Entry &entry = *job.pack->At(job.entry);
    if (entry.type != kEntryMesh) {
        return nullptr;
    }
    const std::uint64_t from = platform::MonotonicMicros();
    std::unique_ptr<PreparedMesh> prepared(new (std::nothrow) PreparedMesh);
    if (!prepared) {
        return "out of memory";
    }
    const char *error = nullptr;
    if (!PrepareMesh(entry, data, size, *prepared, error)) {
        return error != nullptr ? error : "the mesh was not prepared";
    }
    load.prepared[jobIndex] = static_cast<std::unique_ptr<PreparedMesh> &&>(prepared);
    const std::uint64_t took = platform::MonotonicMicros() - from;
    if (took > load.maxPrepareMicros) {
        load.maxPrepareMicros = took;
        const assets::Name name = job.pack->PathOf(entry);
        load.maxPrepareName.assign(name.data, name.length);
    }
    return nullptr;
}

// The frames: a slice of GL work, then a frame, until the loader is drained.
bool ResourceSet::RunFrames(const std::vector<assets::LoadJob> &jobs, const assets::LoaderOptions &given, const LoadHooks &hooks,
                            assets::LoaderStats &stats, platform::Log &log) {
    load_.prepared.clear();
    load_.prepared.resize(jobs.size()); // before the worker starts: it writes into it
    assets::LoaderOptions options = given;
    options.prepare = &ResourceSet::PrepareThunk;
    options.prepareUser = this;
    assets::PackLoader loader; // destroyed (its threads joined) before `jobs` and load_.prepared are touched again
    if (!loader.Start(options, jobs)) {
        log.Write("RESOURCES: FAIL loader (start): %s\n", loader.Error());
        log.Flush();
        return false;
    }

    const std::uint64_t totalBytes = load_.graphicsBytes + load_.directBytes;
    for (;;) {
        const std::uint64_t consumedBefore = load_.consumedBytes;
        const LoadStatus status = Consume(loader, kSliceMicros, kSliceBytes, log);
        if (status == LoadStatus::Failed) {
            loader.Cancel();
            loader.Join();
            load_.prepared.clear();
            return false;
        }
        SampleFreeMemory();
        if (hooks.frame != nullptr) {
            const std::uint64_t frameFrom = platform::MonotonicMicros();
            const std::uint64_t done = load_.consumedBytes + loader.DirectBytesRead();
            hooks.frame(hooks.user, totalBytes != 0 ? static_cast<float>(done) / static_cast<float>(totalBytes) : 1.0f);
            if (load_.consumedBytes == consumedBefore && status == LoadStatus::Working &&
                platform::MonotonicMicros() - frameFrom < 2000) {
                platform::SleepMicros(1000); // nothing to make and no frame took the time: do not spin
            }
        } else if (load_.consumedBytes == consumedBefore && status == LoadStatus::Working) {
            platform::SleepMicros(1000);
        }
        if (status == LoadStatus::Done) {
            break;
        }
    }
    loader.Join();
    load_.prepared.clear();
    load_.prepared.shrink_to_fit();
    if (hooks.frame != nullptr) {
        for (unsigned i = 0; i < kSettleFrames; ++i) { // vitaGL frees what it kept for the uploads when a frame is swapped
            hooks.frame(hooks.user, 1.0f);
        }
    }
    stats = loader.Stats();
    return true;
}

// One slice of the render thread's work: the finished reads of the loader, in order, until the time or byte budget is used up (an entry
// is never split: one that is bigger than the budget runs over it; the longest is logged).
ResourceSet::LoadStatus ResourceSet::Consume(assets::PackLoader &loader, std::uint64_t budgetMicros, std::uint64_t budgetBytes,
                                             platform::Log &log) {
    const std::uint64_t sliceStart = platform::MonotonicMicros();
    std::uint64_t sliceBytes = 0;
    assets::PackLoader::Item item;
    // Drained is read BEFORE the polling: everything the loader published is visible once it is true.
    const bool drainedBefore = loader.Drained();
    if (!loader.Ok()) {
        log.Write("RESOURCES: FAIL the loader stopped: %s\n", loader.Error());
        log.Flush();
        return LoadStatus::Failed;
    }
    unsigned madeInSlice = 0;
    while (loader.Poll(item)) {
        const assets::LoadJob &job = *item.job;
        const assets::Entry &entry = *job.pack->At(job.entry);
        const bool big = entry.dataSize >= kOwnSliceBytes;
        if (big && madeInSlice != 0) {
            break; // D-194: the next slice is its own; not released, so Poll gives it again
        }
        const assets::Name name = job.pack->PathOf(entry);
        const std::string path(name.data, name.length);
        const char *file = PackFileOf(job.set);
        const std::uint64_t from = platform::MonotonicMicros();
        const char *error = nullptr;
        bool made = true;
        TypeStats *stats = nullptr;
        switch (entry.type) {
        case kEntryTexture: {
            stats = &stats_[kTexture];
            if (load_.switching) {
                stats = nullptr; // the set's numbers stay those of its load
                made = ReplaceLanguageTexture(path.c_str(), entry, item.data, error);
                break;
            }
            NamedTexture value;
            value.name = path;
            value.language = job.set == languageId_; // M6 step 6.6: SwitchLanguage replaces these
            made = CreateTexture(entry, item.data, entry.dataSize, value.value, error);
            if (made) {
                stats->gpuBytes += value.value.gpuBytes;
                textures_.push_back(static_cast<NamedTexture &&>(value));
            }
            break;
        }
        case kEntryMesh: {
            stats = &stats_[kMesh];
            NamedMesh value;
            value.name = path;
            PreparedMesh *prepared = load_.prepared[item.index].get(); // made by the worker before Poll gave the entry
            made = prepared != nullptr && UploadMesh(*prepared, value.value, error);
            load_.prepared[item.index].reset();
            if (made) {
                stats->gpuBytes += value.value.gpuBytes;
                stats->cpuBytes += value.value.cpuBytes;
                meshes_.push_back(static_cast<NamedMesh &&>(value));
            }
            break;
        }
        case kEntryFont: {
            stats = &stats_[kFont];
            NamedFont value;
            value.name = path;
            made = CreateFont(entry, item.data, entry.dataSize, value.value, error);
            if (made) {
                stats->gpuBytes += value.value.gpuBytes;
                stats->cpuBytes += value.value.cpuBytes;
                fonts_.push_back(static_cast<NamedFont &&>(value));
            }
            break;
        }
        default:
            error = "an entry of a type the render thread does not make";
            made = false;
            break;
        }
        loader.Release(); // the ring space goes back as soon as the object is made
        if (!made) {
            log.Write("RESOURCES: FAIL %s %s: %s\n", file, path.c_str(), error != nullptr ? error : "the object was not made");
            log.Flush();
            return LoadStatus::Failed;
        }
        const std::uint64_t took = platform::MonotonicMicros() - from;
        if (stats != nullptr) {
            stats->uploadMicros += took;
            ++stats->count;
            stats->diskBytes += entry.dataSize;
        }
        ++madeInSlice;
        load_.consumedBytes += entry.dataSize;
        sliceBytes += entry.dataSize;
        if (took > load_.maxEntryMicros) {
            load_.maxEntryMicros = took;
            load_.maxEntryName = path;
        }
        if (big || platform::MonotonicMicros() - sliceStart >= budgetMicros || sliceBytes >= budgetBytes) {
            break;
        }
    }
    return drainedBefore && loader.Drained() ? LoadStatus::Done : LoadStatus::Working;
}

bool ResourceSet::LoadSkipped(platform::Log &log) {
    const std::uint64_t startUs = platform::MonotonicMicros();
    unsigned made = 0;
    std::uint64_t gpuBytes = 0;
    for (NamedTexture &slot : textures_) {
        if (!slot.skipped) {
            continue;
        }
        const char *error = nullptr;
        if (!LoadLanguageTexture(language_, slot.name.c_str(), slot.value, error)) { // same address: the overlay's pointer stays
            log.Write("RESOURCES: FAIL late load %s: %s\n", slot.name.c_str(), error != nullptr ? error : "no texture");
            log.Flush();
            return false;
        }
        slot.skipped = false;
        ++made;
        gpuBytes += slot.value.gpuBytes;
    }
    log.Write("RESOURCES: %u skipped pictures loaded, %.2f MiB, %lu ms\n", made, static_cast<double>(gpuBytes) / 1048576.0,
              Ms(platform::MonotonicMicros() - startUs));
    log.Flush();
    return true;
}

bool ResourceSet::SetNormalMap(platform::Log &log, const char *name, const char *normalMap, float scaleV, float offsetV,
                               float strength, float tone, float shearX, float shearZ) {
    // The set is sorted by name (EndLoad) and does not grow afterwards, so both pointers stay valid until Unload.
    const Texture *map = FindTexture(normalMap);
    Texture *texture = const_cast<Texture *>(FindTexture(name)); // one of textures_, which this object owns
    if (map == nullptr || texture == nullptr || !map->Valid()) {
        log.Write("RESOURCES: FAIL normal map %s for %s: not in the loaded set\n", normalMap, name);
        log.Flush();
        return false;
    }
    texture->normalMap = map;
    texture->bumpScaleV = scaleV;
    texture->bumpOffsetV = offsetV;
    texture->bumpStrength = strength;
    texture->bumpTone = tone;
    texture->bumpShearX = shearX;
    texture->bumpShearZ = shearZ;
    log.Write("RESOURCES: normal map %s on %s (v scale %.4f, offset %.4f, strength %.2f, tone %.3f, shear %.2f %.2f)\n",
              normalMap, name, static_cast<double>(scaleV), static_cast<double>(offsetV), static_cast<double>(strength),
              static_cast<double>(tone), static_cast<double>(shearX), static_cast<double>(shearZ));
    return true;
}

void ResourceSet::EnableLodBias(platform::Log &log, const char *const *except, unsigned exceptCount) {
    unsigned applied = 0, left = 0, notApplicable = 0;
    for (NamedTexture &texture : textures_) {
        const bool candidate = !texture.value.Is2dImage() && texture.value.mipCount > 1;
        bool excluded = false;
        for (unsigned i = 0; i < exceptCount; ++i) {
            excluded = excluded || texture.name == except[i];
        }
        if (excluded && candidate) {
            ++left;
        } else if (EnableTextureLodBias(texture.value) == LodBiasStatus::Applied) {
            ++applied;
        } else {
            ++notApplicable;
        }
    }
    log.Write("RESOURCES: texture LOD bias (D-173): %d/%d mip level (%.3f) on %u textures, %u left alone by name, %u not applicable (2D images "
              "and single-level textures)\n",
              kReleaseLodBiasSteps, kLodBiasStepsPerLevel, static_cast<double>(kReleaseLodBiasSteps) / kLodBiasStepsPerLevel, applied, left,
              notApplicable);
}

void ResourceSet::SampleFreeMemory() {
    const std::uint64_t now = platform::MonotonicMicros();
    if (now < load_.nextMemoryUs) {
        return;
    }
    load_.nextMemoryUs = now + 100000;
    load_.heapPeak = std::max(load_.heapPeak, platform::QueryHeapUse().inUse);
    const platform::FreeMemory free = platform::QueryFreeMemory();
    if (!free.valid) {
        return;
    }
    load_.minFree.user = std::min(load_.minFree.user, free.user);
    load_.minFree.cdram = std::min(load_.minFree.cdram, free.cdram);
    load_.minFree.phycont = std::min(load_.minFree.phycont, free.phycont);
}

bool ResourceSet::EndLoad(const assets::LoaderStats &read, platform::Log &log) {
    loaderStats_ = read;
    const auto fail = [&](const char *pack, const char *entry, const char *reason) {
        log.Write("RESOURCES: FAIL %s %s: %s\n", pack, entry, reason);
        log.Flush();
        Unload();
        return false;
    };

    // --- Names: sorted for lookup, no duplicates across the packs ----------------------------------------------------
    const auto byName = [](const auto &a, const auto &b) { return a.name < b.name; };
    std::sort(textures_.begin(), textures_.end(), byName);
    std::sort(meshes_.begin(), meshes_.end(), byName);
    std::sort(fonts_.begin(), fonts_.end(), byName);
    if (const char *duplicate = FirstDuplicate(textures_)) {
        return fail("game.pak+language pack", duplicate, "texture name in both packs");
    }
    if (const char *duplicate = FirstDuplicate(meshes_)) {
        return fail("game.pak+language pack", duplicate, "mesh name in both packs");
    }
    if (const char *duplicate = FirstDuplicate(fonts_)) {
        return fail("game.pak+language pack", duplicate, "font name in both packs");
    }

    // --- Every texture link of every mesh must name a texture of the set --------------------------------
    // The links are also resolved to pointers here, so that drawing never looks a name up (M3 step 3.3). The
    // textures_ vector is final after the sort above, so the pointers stay valid until Unload.
    for (NamedMesh &mesh : meshes_) {
        for (MeshSurface &surface : mesh.value.surfaces) {
            for (unsigned t = 0; t < surface.textureCount; ++t) {
                surface.resolved[t] = FindTexture(surface.textures[t].name.c_str());
                if (surface.resolved[t] == nullptr) {
                    char what[160];
                    std::snprintf(what, sizeof(what), "texture link %s is not in the packs",
                                  surface.textures[t].name.c_str());
                    return fail("game.pak+language pack", mesh.name.c_str(), what);
                }
            }
        }
    }

    // --- The numbers: per type what was read (the loader thread's own clock) and what was made (this thread's) ------------------
    const unsigned typeSlot[kTypeCount] = {1, 4, 5};
    for (unsigned t = 0; t < kTypeCount; ++t) {
        TypeStats &stats = stats_[t];
        stats.readMicros = read.readMicros[typeSlot[t]];
        stats.totalMicros = stats.readMicros + stats.uploadMicros;
        const unsigned long tenths = TenthsMBps(stats.diskBytes, stats.readMicros);
        log.Write("RESOURCES: %s count=%" PRIu32 " disk=%" PRIu64 " gpu_est=%" PRIu64 " cpu=%" PRIu64
                  " read_ms=%lu read_MBps=%lu.%lu upload_ms=%lu\n",
                  TypeName(static_cast<Type>(t)), stats.count, stats.diskBytes, stats.gpuBytes, stats.cpuBytes, Ms(stats.readMicros),
                  tenths / 10, tenths % 10, Ms(stats.uploadMicros));
    }
    // One line for the collision trees built while the meshes were created (M4 step 4.1; the build time is part of the
    // mesh upload_ms above).
    {
        std::uint32_t colliders = 0, triangles = 0, nodes = 0, noCollider = 0, biggestTriangles = 0;
        std::uint64_t bytes = 0;
        for (const NamedMesh &mesh : meshes_) {
            if (mesh.value.collider == nullptr) {
                ++noCollider;
                continue;
            }
            ++colliders;
            triangles += mesh.value.collider->TriangleCount();
            nodes += mesh.value.collider->NodeCount();
            bytes += mesh.value.collider->Bytes();
            if (mesh.value.collider->TriangleCount() > biggestTriangles) {
                biggestTriangles = mesh.value.collider->TriangleCount();
            }
        }
        log.Write("COLLIDER: meshes=%" PRIu32 " without=%" PRIu32 " triangles=%" PRIu32 " nodes=%" PRIu32
                  " biggest_triangles=%" PRIu32 " bytes=%" PRIu64 "\n",
                  colliders, noCollider, triangles, nodes, biggestTriangles, bytes);
    }

    totalMicros_ = platform::MonotonicMicros() - load_.startUs;
    std::uint64_t disk = 0, gpu = 0, cpu = 0, readMicros = 0, uploadMicros = 0;
    std::uint32_t count = 0;
    for (const TypeStats &s : stats_) {
        disk += s.diskBytes;
        gpu += s.gpuBytes;
        cpu += s.cpuBytes;
        count += s.count;
        readMicros += s.readMicros;
        uploadMicros += s.uploadMicros;
    }
    const MemorySnapshot memoryEnd = TakeMemorySnapshot();
    const unsigned long graphicsRate = TenthsMBps(disk, readMicros);
    log.Write("RESOURCES: total count=%" PRIu32 " disk=%" PRIu64 " gpu_est=%" PRIu64 " gpu_measured=%" PRIu64 " cpu=%" PRIu64
              " time_ms=%lu read_ms=%lu read_MBps=%lu.%lu upload_ms=%lu\n",
              count, disk, gpu, VitaGlBytesUsed(load_.memoryStart, memoryEnd), cpu, Ms(totalMicros_), Ms(readMicros),
              graphicsRate / 10, graphicsRate % 10, Ms(uploadMicros));
    log.Write("RESOURCES: the longest single upload on the render thread: %lu ms (%s)\n", Ms(load_.maxEntryMicros),
              load_.maxEntryName.c_str());
    log.Write("RESOURCES: meshes prepared on the loader's worker in %lu ms (longest %lu ms, %s); C heap in use, the most seen during "
              "the load: %lu KiB\n",
              Ms(read.prepareMicros), Ms(load_.maxPrepareMicros), load_.maxPrepareName.c_str(),
              static_cast<unsigned long>(load_.heapPeak >> 10));
    // The loader thread's side: every kind it read (the sounds are read by the same thread), what it waited for, the ring.
    {
        static const char *const kinds[assets::kTypeSlots] = {"raw", "textures", "pcm sounds", "ogg sounds", "meshes", "fonts",
                                                              "streamed ogg sounds (nothing read)"};
        for (unsigned k = 0; k < assets::kTypeSlots; ++k) {
            if (read.entries[k] == 0) {
                continue;
            }
            const unsigned long rate = TenthsMBps(read.bytes[k], read.readMicros[k]);
            log.Write("LOADER: %s: %lu entries, %lu.%lu MiB read in %lu ms of requests = %lu.%lu MB/s\n", kinds[k],
                      static_cast<unsigned long>(read.entries[k]), TenthsMiB(read.bytes[k]) / 10, TenthsMiB(read.bytes[k]) % 10,
                      Ms(read.readMicros[k]), rate / 10, rate % 10);
        }
        const unsigned long all = TenthsMBps(read.stagedBytes + read.directBytes, read.totalMicros);
        log.Write("LOADER: thread time %lu ms for %lu.%lu MiB = %lu.%lu MB/s overall; the reader was done after %lu ms and waited %lu "
                  "ms for the ring (the render thread was slower), %lu ms for the system's pause; on the worker: sound set-up %lu ms, "
                  "mesh preparation %lu ms\n",
                  Ms(read.totalMicros), TenthsMiB(read.stagedBytes + read.directBytes) / 10,
                  TenthsMiB(read.stagedBytes + read.directBytes) % 10, all / 10, all % 10, Ms(read.readerMicros),
                  Ms(read.ringWaitMicros), Ms(read.pausedMicros), Ms(read.handlerMicros), Ms(read.prepareMicros));
        log.Write("LOADER: staging ring %lu KiB, the most in use at once %lu KiB; free memory (KiB) at the start user=%lu cdram=%lu "
                  "phycont=%lu, lowest during the load user=%lu cdram=%lu phycont=%lu (peak use of user RAM %lu KiB)\n",
                  static_cast<unsigned long>(read.ringBytes >> 10), static_cast<unsigned long>(read.ringPeakBytes >> 10),
                  static_cast<unsigned long>(load_.memoryStart.kernel.user >> 10),
                  static_cast<unsigned long>(load_.memoryStart.kernel.cdram >> 10),
                  static_cast<unsigned long>(load_.memoryStart.kernel.phycont >> 10),
                  static_cast<unsigned long>(load_.minFree.user >> 10), static_cast<unsigned long>(load_.minFree.cdram >> 10),
                  static_cast<unsigned long>(load_.minFree.phycont >> 10),
                  static_cast<unsigned long>((load_.memoryStart.kernel.user - std::min(load_.minFree.user, load_.memoryStart.kernel.user)) >> 10));
    }
    LogMemory(log, "after loading", memoryEnd);
    spill_check::CheckLoad("load", gpu, load_.memoryStart, memoryEnd); // M7 step 7.3 (D-157): buffers have no pointer query, the pools tell
    log.Write("RESOURCES: OK\n");
    log.Flush();
    loaded_ = true;
    return true;
}

} // namespace render
