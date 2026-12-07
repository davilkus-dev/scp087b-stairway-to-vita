#include "resource_set.h"

#include "engine/assets/pack.h"
#include "platform/runtime.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>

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

// A progress frame after this many stored bytes, and this many frames after the last upload so that
// vitaGL can free its temporary upload memory (it does that when a frame is swapped).
constexpr std::uint64_t kHookEveryBytes = 2u * 1024 * 1024;
constexpr unsigned kSettleFrames = 3;

constexpr std::size_t kBufferAlign = 4096;

std::uint8_t EntryTypeOf(ResourceSet::Type type) {
    switch (type) {
    case ResourceSet::kTexture:
        return kEntryTexture;
    case ResourceSet::kMesh:
        return kEntryMesh;
    default:
        return kEntryFont;
    }
}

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

bool ResourceSet::SwitchLanguage(Language to, platform::Log &log, ProgressHook hook, void *hookUser) {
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
    std::uint32_t largest = 0;
    std::uint64_t totalBytes = 0;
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
        largest = std::max(largest, e->dataSize);
        totalBytes += e->dataSize;
    }
    std::size_t languageSlots = 0;
    for (const NamedTexture &t : textures_) {
        languageSlots += t.language ? 1u : 0u;
    }
    if (languageSlots != slots.size()) {
        return fail(packFile, "the two language packs do not hold the same pictures");
    }

    // --- then the pictures, one at a time: the new one is made before the old one goes
    std::vector<std::uint8_t> buffer(largest);
    std::uint64_t doneBytes = 0;
    std::size_t next = 0;
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        const assets::Entry *e = pack.At(i);
        if (e->type != kEntryTexture) {
            continue;
        }
        NamedTexture &slot = *slots[next++];
        const assets::Status status = pack.Read(i, buffer.data(), buffer.size());
        if (status != assets::Status::Ok) {
            return fail(slot.name.c_str(), assets::StatusText(status));
        }
        Texture fresh;
        const char *error = nullptr;
        if (!CreateTexture(*e, buffer.data(), e->dataSize, fresh, error)) {
            return fail(slot.name.c_str(), error != nullptr ? error : "CreateTexture failed");
        }
        DestroyTexture(slot.value);
        slot.value = fresh; // same address: the scene, the overlay and the meshes keep their pointer
        doneBytes += e->dataSize;
        if (hook != nullptr) {
            hook(hookUser, static_cast<float>(doneBytes) / static_cast<float>(totalBytes != 0 ? totalBytes : 1));
        }
    }
    if (hook != nullptr) {
        for (unsigned i = 0; i < kSettleFrames; ++i) { // vitaGL frees what it kept for the old uploads when a frame is swapped
            hook(hookUser, 1.0f);
        }
    }
    language_ = to;
    log.Write("RESOURCES: language switch to %s: %lu pictures replaced in place, %.2f MiB, %lu ms\n",
              to == Language::English ? "en" : "ru", static_cast<unsigned long>(slots.size()),
              static_cast<double>(totalBytes) / 1048576.0, Ms(platform::MonotonicMicros() - startUs));
    log.Flush();
    return true;
}

bool ResourceSet::LoadMenu(platform::Log &log, ProgressHook hook, void *hookUser) {
    return LoadPacks(false, Language::English, log, hook, hookUser);
}

bool ResourceSet::LoadGame(Language language, platform::Log &log, ProgressHook hook, void *hookUser) {
    return LoadPacks(true, language, log, hook, hookUser);
}

bool ResourceSet::LoadPacks(bool game, Language language, platform::Log &log, ProgressHook hook, void *hookUser) {
    Unload();
    language_ = language;
    const std::uint64_t startUs = platform::MonotonicMicros();
    const char *languagePack = language == Language::English ? "en.pak" : "ru.pak";
    const std::uint32_t languageId = language == Language::English ? kEnPackId : kRuPackId;

    const auto fail = [&](const char *pack, const char *entry, const char *reason) {
        log.Write("RESOURCES: FAIL %s %s: %s\n", pack, entry, reason);
        log.Flush();
        Unload();
        return false;
    };

    // --- Open the packs ----------------------------------------------------------------------------
    struct PackSlot {
        const char *file;
        std::uint32_t id;
        assets::Pack pack;
    };
    PackSlot packs[3] = {{"menu.pak", kMenuPackId, {}}, {"game.pak", kGamePackId, {}}, {languagePack, languageId, {}}};
    PackSlot *first = game ? &packs[1] : &packs[0]; // the menu set: menu.pak; the game set: game.pak and the language pack
    PackSlot *end = game ? &packs[3] : &packs[1];
    for (PackSlot *slotPtr = first; slotPtr != end; ++slotPtr) {
        PackSlot &slot = *slotPtr;
        char path[48];
        std::snprintf(path, sizeof(path), "app0:assets/%s", slot.file);
        const assets::Status status = slot.pack.Open(path, slot.id);
        if (status != assets::Status::Ok) {
            return fail(slot.file, "(pack)", assets::StatusText(status));
        }
        log.Write("RESOURCES: pack %s entries=%" PRIu32 " size=%" PRIu32 "\n", slot.file, slot.pack.EntryCount(),
                  slot.pack.FileSize());
    }

    // --- Size the one read buffer from the largest entry of the three types -------------------------
    std::uint64_t totalBytes = 0;
    std::uint32_t largest = 0;
    for (const PackSlot *slotPtr = first; slotPtr != end; ++slotPtr) {
        const PackSlot &slot = *slotPtr;
        for (std::uint32_t i = 0; i < slot.pack.EntryCount(); ++i) {
            const assets::Entry *e = slot.pack.At(i);
            if (e->type == kEntryTexture || e->type == kEntryMesh || e->type == kEntryFont) {
                totalBytes += e->dataSize;
                largest = std::max(largest, e->dataSize);
            }
        }
    }
    const std::size_t capacity = (largest + kBufferAlign - 1) / kBufferAlign * kBufferAlign;
    std::vector<std::uint8_t> buffer;
    buffer.resize(capacity);
    log.Write("RESOURCES: language=%s read buffer %lu bytes (largest entry %lu), %lu MiB to load\n",
              language == Language::English ? "en" : "ru", static_cast<unsigned long>(capacity),
              static_cast<unsigned long>(largest), static_cast<unsigned long>(totalBytes >> 20));

    const MemorySnapshot memoryStart = TakeMemorySnapshot();
    LogMemory(log, "before loading", memoryStart);

    // --- One pass per type --------------------------------------------------------------------------
    std::uint64_t doneBytes = 0;
    std::uint64_t lastHookBytes = 0;
    for (unsigned t = 0; t < kTypeCount; ++t) {
        const Type type = static_cast<Type>(t);
        TypeStats &stats = stats_[t];
        const MemorySnapshot before = TakeMemorySnapshot();
        const std::uint64_t passStartUs = platform::MonotonicMicros();
        for (PackSlot *slotPtr = first; slotPtr != end; ++slotPtr) {
            PackSlot &slot = *slotPtr;
            for (std::uint32_t i = 0; i < slot.pack.EntryCount(); ++i) {
                const assets::Entry *entry = slot.pack.At(i);
                if (entry->type != EntryTypeOf(type)) {
                    continue;
                }
                const assets::Name name = slot.pack.PathOf(*entry);
                const std::string path(name.data, name.length);

                const std::uint64_t readStartUs = platform::MonotonicMicros();
                const assets::Status status = slot.pack.Read(i, buffer.data(), buffer.size());
                const std::uint64_t readEndUs = platform::MonotonicMicros();
                stats.readMicros += readEndUs - readStartUs;
                if (status != assets::Status::Ok) {
                    return fail(slot.file, path.c_str(), assets::StatusText(status));
                }

                const char *error = nullptr;
                const std::uint8_t *data = buffer.data();
                switch (type) {
                case kTexture: {
                    NamedTexture item;
                    item.name = path;
                    item.language = slot.id == languageId; // M6 step 6.6: SwitchLanguage replaces these
                    if (!CreateTexture(*entry, data, entry->dataSize, item.value, error)) {
                        return fail(slot.file, path.c_str(), error);
                    }
                    stats.gpuBytes += item.value.gpuBytes;
                    textures_.push_back(static_cast<NamedTexture &&>(item));
                    break;
                }
                case kMesh: {
                    NamedMesh item;
                    item.name = path;
                    if (!CreateMesh(*entry, data, entry->dataSize, item.value, error)) {
                        return fail(slot.file, path.c_str(), error);
                    }
                    stats.gpuBytes += item.value.gpuBytes;
                    stats.cpuBytes += item.value.cpuBytes;
                    meshes_.push_back(static_cast<NamedMesh &&>(item));
                    break;
                }
                case kFont: {
                    NamedFont item;
                    item.name = path;
                    if (!CreateFont(*entry, data, entry->dataSize, item.value, error)) {
                        return fail(slot.file, path.c_str(), error);
                    }
                    stats.gpuBytes += item.value.gpuBytes;
                    stats.cpuBytes += item.value.cpuBytes;
                    fonts_.push_back(static_cast<NamedFont &&>(item));
                    break;
                }
                default:
                    break;
                }
                stats.uploadMicros += platform::MonotonicMicros() - readEndUs;
                ++stats.count;
                stats.diskBytes += entry->dataSize;
                doneBytes += entry->dataSize;

                if (hook != nullptr && doneBytes - lastHookBytes >= kHookEveryBytes) {
                    lastHookBytes = doneBytes;
                    hook(hookUser,
                         totalBytes != 0 ? static_cast<float>(doneBytes) / static_cast<float>(totalBytes) : 1.0f);
                }
            }
        }
        stats.totalMicros = platform::MonotonicMicros() - passStartUs;
        const MemorySnapshot after = TakeMemorySnapshot();
        stats.measuredBytes = VitaGlBytesUsed(before, after);
        log.Write("RESOURCES: %s count=%" PRIu32 " disk=%" PRIu64 " gpu_est=%" PRIu64 " gpu_measured=%" PRIu64
                  " cpu=%" PRIu64 " read_ms=%lu upload_ms=%lu total_ms=%lu read_MBps=%lu.%lu\n",
                  TypeName(type), stats.count, stats.diskBytes, stats.gpuBytes, stats.measuredBytes, stats.cpuBytes,
                  Ms(stats.readMicros), Ms(stats.uploadMicros), Ms(stats.totalMicros),
                  TenthsMBps(stats.diskBytes, stats.readMicros) / 10,
                  TenthsMBps(stats.diskBytes, stats.readMicros) % 10);
        log.Flush();
    }

    // --- Frames so that vitaGL frees its temporary upload memory ----------------------------------------
    if (hook != nullptr) {
        for (unsigned i = 0; i < kSettleFrames; ++i) {
            hook(hookUser, 1.0f);
        }
    }

    // --- Names: sorted for lookup, no duplicates across the three packs ----------------------------------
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
        log.Flush();
    }

    totalMicros_ = platform::MonotonicMicros() - startUs;
    std::uint64_t disk = 0;
    std::uint64_t gpu = 0;
    std::uint64_t cpu = 0;
    std::uint32_t count = 0;
    for (const TypeStats &s : stats_) {
        disk += s.diskBytes;
        gpu += s.gpuBytes;
        cpu += s.cpuBytes;
        count += s.count;
    }
    const MemorySnapshot memoryEnd = TakeMemorySnapshot();
    const std::uint64_t readMicros = stats_[kTexture].readMicros + stats_[kMesh].readMicros + stats_[kFont].readMicros;
    log.Write("RESOURCES: total count=%" PRIu32 " disk=%" PRIu64 " gpu_est=%" PRIu64 " gpu_measured=%" PRIu64
              " cpu=%" PRIu64 " time_ms=%lu read_MBps=%lu.%lu\n",
              count, disk, gpu, VitaGlBytesUsed(memoryStart, memoryEnd), cpu, Ms(totalMicros_),
              TenthsMBps(disk, readMicros) / 10, TenthsMBps(disk, readMicros) % 10);
    LogMemory(log, "after loading", memoryEnd);
    log.Write("RESOURCES: OK\n");
    log.Flush();
    loaded_ = true;
    return true;
}

} // namespace render
