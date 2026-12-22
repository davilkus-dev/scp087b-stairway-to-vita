#pragma once

// The game's GPU resources, loaded by pack entry name (M3 step 3.2, D-134 Proposed).
//
// LoadMenu / LoadGame open menu.pak, or game.pak plus the pack of the chosen language (en.pak or ru.pak). Every texture (type 1), mesh
// (type 4) and font (type 5) entry is READ by the loader thread (assets/pack_loader.h, M7 step 7.4, D-156) into a staging ring; a mesh is
// prepared by the loader's worker thread (D-194: everything that needs no GL); the GL objects are made on
// THIS thread: textures with glCompressedTexImage2D (render/texture.cpp), meshes as one vertex and one index buffer per surface
// (render/mesh.cpp), fonts as an A8 atlas (render/font.cpp). The staging ring is the only buffer, fixed in size and made once, so nothing is
// allocated while a frame is drawn. Audio and raw entries are not made here (the sound entries go to the caller's LoadHooks::direct).
//
// Failure rule (D-015): an entry that cannot be read, decoded or uploaded, a duplicate name across the
// two packs, or a mesh texture link without a texture entry stops loading. Load logs one
// "RESOURCES: FAIL ..." line that names the pack, the entry and the reason, frees what it made and
// returns false. There is no placeholder resource.
//
// vitaGL calls are in the loaders, not here; this file only needs the engine's own types. Needs vitaGL
// initialised (boot_renderer::Init) and the platform log.

#include "engine/assets/pack_loader.h"
#include "engine/render/font.h"
#include "engine/render/gpu_memory.h"
#include "engine/render/mesh.h"
#include "engine/render/texture.h"
#include "platform/log.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace render {

enum class Language { English, Russian };

// What a load needs from its caller (M7 step 7.4, D-156). All three are optional; `user` is passed to each.
struct LoadHooks {
    // Render thread, between two slices of uploads, about once per frame: present a frame of the loading screen. `fraction` is the share of
    // all the bytes of the load (graphics made plus sounds read) that is done. A hook that presents a frame is what paces the loop (the
    // swap waits for the vertical blank), so the loop sleeps only when no frame took the time.
    void (*frame)(void *user, float fraction) = nullptr;
    // Loader threads: the system has the app paused (PS button, sleep): no request is started until it is not.
    bool (*paused)(void *user) = nullptr;
    // Loader's worker thread: takes a sound entry's bytes (assets::DirectHandler). Without it the packs' sound entries are not read at all.
    assets::DirectHandler direct = nullptr;
    // LoadGame and SwitchLanguage: true leaves this entry out of the load, neither read nor made (null: everything is loaded). A skipped picture of
    // the language pack keeps a slot, so FindTexture gives its (not Valid) texture and LoadSkipped can fill it later; any other
    // entry is just not there (the caller's business, e.g. the sounds).
    bool (*skip)(const char *name) = nullptr;
    void *user = nullptr;
};

struct TypeStats {
    std::uint32_t count = 0;
    std::uint64_t diskBytes = 0;     // stored entry bytes
    std::uint64_t gpuBytes = 0;      // estimated payload on the GPU (gpu_sizes.h, mesh blocks)
    std::uint64_t measuredBytes = 0; // not measured per type any more (the types are made in file order, interleaved): see the total line
    std::uint64_t cpuBytes = 0;      // RAM copies kept (collision, skin, glyph table)
    std::uint64_t readMicros = 0;    // the loader thread's time in the read requests of this type
    std::uint64_t uploadMicros = 0;  // decode + GL calls
    std::uint64_t totalMicros = 0;   // readMicros + uploadMicros (the two run on different threads and overlap in time)
};

struct NamedTexture {
    std::string name;
    Texture value;
    bool language = false; // M6 step 6.6: from the language pack (en.pak / ru.pak): SwitchLanguage replaces it in place
    bool skipped = false;  // left out by LoadHooks::skip: a slot with its name and no GL texture until LoadSkipped
};
struct NamedMesh {
    std::string name;
    Mesh value;
};
struct NamedFont {
    std::string name;
    Font value;
};

// Loads one texture entry of a language pack (en.pak or ru.pak) on its own, for screens that need a picture before
// ResourceSet::Load is done (the loading screen's scp.jpg, M3 step 3.5) or the other language's version of a picture
// (the debug test screen's EN / RU switch). The caller owns the texture (DestroyTexture). On failure `error` says why
// (and the cause is logged by the caller).
bool LoadLanguageTexture(Language language, const char *name, Texture &out, const char *&error);

// The same for an entry of game.pak (language independent): the shared logo of the loading screen (M4 step 4.2, D-140)
// and the HUD font its label is drawn with. Both are loaded before ResourceSet::Load and freed by the caller afterwards
// (the set loads them again with everything else).
bool LoadGameTexture(const char *name, Texture &out, const char *&error);
bool LoadGameFont(const char *name, Font &out, const char *&error);
// M6 step 6.6 (D-154): the same for the menu pack (menu.pak, pack id 0): the credits card's emblem and the menu font the splash
// screens draw with, loaded before ResourceSet::Load (the set loads them again with everything else).
bool LoadMenuTexture(const char *name, Texture &out, const char *&error);
bool LoadMenuFont(const char *name, Font &out, const char *&error);

class ResourceSet {
  public:
    enum Type : unsigned { kTexture, kMesh, kFont, kTypeCount };

    ResourceSet() = default;
    ~ResourceSet() { Unload(); }
    ResourceSet(const ResourceSet &) = delete;
    ResourceSet &operator=(const ResourceSet &) = delete;

    // Logs everything to `log`.
    // M6 step 6.6 (D-154, plan 14 "fast menu, full preload on Play"): the set is loaded in two separate objects. LoadMenu reads ONLY menu.pak
    // (the menu fonts, the credits card's emblem: what the menus and the boot draw with). LoadGame reads game.pak and the pack of `language`
    // (every texture, mesh and font of the game, the language pictures); Play does that, behind the loading screen, and the set then stays
    // resident.
    // M7 step 7.4 (D-156): both run the same way. A loader thread on core 1 (assets/pack_loader.h) reads every entry in file order into a
    // staging ring; THIS thread (it owns vitaGL, hard rule 8) makes the GPU objects of what the loader staged in slices of a few
    // milliseconds, and calls `hooks.frame` between the slices, so the loading screen keeps presenting at the display's rate. The sound
    // entries of the three packs are read by the same loader thread and given to `hooks.direct` (LoadGame only). Returns when everything is
    // loaded; false (one "RESOURCES: FAIL" line, everything freed) otherwise.
    bool LoadMenu(platform::Log &log, const LoadHooks &hooks);
    bool LoadGame(Language language, platform::Log &log, const LoadHooks &hooks);
    // Deletes every GL object and frees the RAM copies. Safe to call twice.
    void Unload();
    bool Loaded() const { return loaded_; }

    // M6 step 6.6 (D-154, plan 14 "unload and reload only when the language changes"): replaces the pictures that came from the
    // language pack with those of the other pack (en.pak <-> ru.pak), IN PLACE: each texture keeps its slot, so every pointer to it
    // (the scene's textures, the run overlay's intro pictures, the meshes' resolved links) stays valid and only the GL texture
    // behind it changes. The two packs must hold the same texture names and nothing else of a kind this function replaces (checked
    // first; nothing changes if they differ). Render thread only (it makes GL textures), while nothing draws the language pictures
    // (the loading screen of Play). The pack is read by the loader threads like a load (D-194), so the loading screen keeps
    // presenting: `hooks` as in LoadGame, and `hooks.direct` gets the pack's sound entries. False (one "RESOURCES: FAIL" line) on
    // any error.
    bool SwitchLanguage(Language to, platform::Log &log, const LoadHooks &hooks);
    Language CurrentLanguage() const { return language_; }

    // Makes the GL textures of the pictures LoadHooks::skip left out, from the pack of the current language, in place. Render
    // thread only, while nothing draws them (the loading screen of Play). False (one "RESOURCES: FAIL" line) on any error.
    bool LoadSkipped(platform::Log &log);

    // OB-002 (D-183): gives the texture `name` the normal map `normalMap` (both entry names of the loaded set; Texture::normalMap).
    // Render thread, after LoadGame. Writes one line to `log`; false (a "RESOURCES: FAIL" line) if either is not in the set.
    bool SetNormalMap(platform::Log &log, const char *name, const char *normalMap, float scaleV, float offsetV,
                      float strength, float tone, float shearX, float shearZ);

    // Post-port batch 2 (D-173): gives every 3D texture of the set that has a mip chain the small negative texture LOD bias
    // (EnableTextureLodBias, kReleaseLodBiasSteps), except the textures named in `except` (entry names; nothing is changed for them). Render
    // thread, once, after LoadGame, before the first frame that draws them. Writes ONE summary line to `log`. A language texture that
    // SwitchLanguage replaces gets the bias again (the new GL texture starts at 0).
    void EnableLodBias(platform::Log &log, const char *const *except, unsigned exceptCount);

    // `name` is the pack entry path, e.g. "gfx/map0.x.m". nullptr if there is none.
    const Texture *FindTexture(const char *name) const;
    const Mesh *FindMesh(const char *name) const;
    const Font *FindFont(const char *name) const;

    // Sorted by name.
    const std::vector<NamedTexture> &Textures() const { return textures_; }
    const std::vector<NamedMesh> &Meshes() const { return meshes_; }
    const std::vector<NamedFont> &Fonts() const { return fonts_; }

    const TypeStats &Stats(Type type) const { return stats_[type]; }
    std::uint64_t TotalMicros() const { return totalMicros_; }
    // What the loader threads measured in the last LoadMenu / LoadGame / SwitchLanguage (read time and bytes per entry type, waits,
    // the ring's peak).
    const assets::LoaderStats &LoaderStats() const { return loaderStats_; }

  private:
    enum class LoadStatus { Working, Done, Failed };
    struct LoadState {
        std::uint64_t startUs = 0;
        std::uint64_t graphicsBytes = 0, directBytes = 0; // to make / to hand to the sound handler
        std::uint64_t consumedBytes = 0;                  // made so far
        std::uint64_t maxEntryMicros = 0;                 // the longest single upload
        std::string maxEntryName;
        std::uint64_t maxPrepareMicros = 0;               // the longest preparation on the loader's worker
        std::string maxPrepareName;
        std::uint32_t heapPeak = 0;                       // the most of the C heap in use, sampled during the load
        bool switching = false;                           // SwitchLanguage: textures replace their slots
        std::vector<std::unique_ptr<PreparedMesh>> prepared; // by job index: the worker writes, this thread takes
        MemorySnapshot memoryStart;
        platform::FreeMemory minFree;
        std::uint64_t nextMemoryUs = 0;
    };

    bool RunLoad(bool game, Language language, platform::Log &log, const LoadHooks &hooks);
    // Starts the loader on `jobs` and runs the frames (slices of GL work, then `hooks.frame`) until it is drained; `stats` gets the
    // loader's numbers. False (logged) if the load failed.
    bool RunFrames(const std::vector<assets::LoadJob> &jobs, const assets::LoaderOptions &options, const LoadHooks &hooks,
                   assets::LoaderStats &stats, platform::Log &log);
    static const char *PrepareThunk(void *self, std::uint32_t jobIndex, const assets::LoadJob &job, const std::uint8_t *data,
                                    std::uint32_t size);
    bool ReplaceLanguageTexture(const char *name, const assets::Entry &entry, const std::uint8_t *data, const char *&error);
    LoadStatus Consume(assets::PackLoader &loader, std::uint64_t budgetMicros, std::uint64_t budgetBytes, platform::Log &log);
    bool EndLoad(const assets::LoaderStats &read, platform::Log &log);
    void SampleFreeMemory();
    LoadState load_;
    assets::LoaderStats loaderStats_;
    std::uint32_t languageId_ = 0;
    std::vector<NamedTexture> textures_;
    std::vector<NamedMesh> meshes_;
    std::vector<NamedFont> fonts_;
    TypeStats stats_[kTypeCount];
    std::uint64_t totalMicros_ = 0;
    bool loaded_ = false;
    Language language_ = Language::English;
};

} // namespace render
