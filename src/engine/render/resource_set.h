#pragma once

// The game's GPU resources, loaded by pack entry name (M3 step 3.2, D-134 Proposed).
//
// Load opens game.pak plus the pack of the chosen language (en.pak or ru.pak), reads every texture
// (type 1), mesh (type 4) and font (type 5) entry through assets::Pack and platform::FileReader, and
// uploads it: textures with glCompressedTexImage2D (render/texture.cpp), meshes as one vertex and one
// index buffer per surface (render/mesh.cpp), fonts as an A8 atlas (render/font.cpp). Audio and raw
// entries are not touched here. Everything is done at load time with one reusable read buffer sized from
// the largest entry, so nothing is allocated while a frame is drawn.
//
// Failure rule (D-015): an entry that cannot be read, decoded or uploaded, a duplicate name across the
// two packs, or a mesh texture link without a texture entry stops loading. Load logs one
// "RESOURCES: FAIL ..." line that names the pack, the entry and the reason, frees what it made and
// returns false. There is no placeholder resource.
//
// vitaGL calls are in the loaders, not here; this file only needs the engine's own types. Needs vitaGL
// initialised (boot_renderer::Init) and the platform log.

#include "engine/render/font.h"
#include "engine/render/gpu_memory.h"
#include "engine/render/mesh.h"
#include "engine/render/texture.h"
#include "platform/log.h"

#include <cstdint>
#include <string>
#include <vector>

namespace render {

enum class Language { English, Russian };

// Called between uploads with the fraction done (0..1) so that the caller can present a frame: the temporary
// buffers vitaGL makes during an upload are freed when a frame is swapped, and a loading screen shows life.
using ProgressHook = void (*)(void *user, float fraction);

struct TypeStats {
    std::uint32_t count = 0;
    std::uint64_t diskBytes = 0;     // stored entry bytes
    std::uint64_t gpuBytes = 0;      // estimated payload on the GPU (gpu_sizes.h, mesh blocks)
    std::uint64_t measuredBytes = 0; // change of vitaGL's free VRAM + RAM + PHYCONT over the whole type pass
    std::uint64_t cpuBytes = 0;      // RAM copies kept (collision, skin, glyph table)
    std::uint64_t readMicros = 0;    // Pack::Read
    std::uint64_t uploadMicros = 0;  // decode + GL calls
    std::uint64_t totalMicros = 0;   // wall time of the pass, hook frames included
};

struct NamedTexture {
    std::string name;
    Texture value;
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

class ResourceSet {
  public:
    enum Type : unsigned { kTexture, kMesh, kFont, kTypeCount };

    ResourceSet() = default;
    ~ResourceSet() { Unload(); }
    ResourceSet(const ResourceSet &) = delete;
    ResourceSet &operator=(const ResourceSet &) = delete;

    // Logs everything to `log`. `hook` may be null.
    bool Load(Language language, platform::Log &log, ProgressHook hook, void *hookUser);
    // Deletes every GL object and frees the RAM copies. Safe to call twice.
    void Unload();
    bool Loaded() const { return loaded_; }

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

  private:
    std::vector<NamedTexture> textures_;
    std::vector<NamedMesh> meshes_;
    std::vector<NamedFont> fonts_;
    TypeStats stats_[kTypeCount];
    std::uint64_t totalMicros_ = 0;
    bool loaded_ = false;
};

} // namespace render
