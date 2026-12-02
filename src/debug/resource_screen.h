#pragma once

// DEBUG ONLY (M3 step 3.2): the screens that replace the boot triangle so the owner can look at the
// resources the packs were loaded into, on the Vita. Not part of the game; M3 step 3.3 replaces it with
// the renderer's own test scene.
//
//  (a) Images: page 0 a grid of 12 textures (DXT1, a DXT5 glimpse with alpha, a lightmap, a mip-mapped
//      wall) drawn through ui_2d; page 1 sign.jpg and page 2 scp.jpg and page 3 scplogo.png (2D images,
//      nearest, native size); page 4 the Pretext font atlas and a Pretext string through ui_text; page 5 the
//      HUD font, a text sample and the loading summary; page 6 a mip strip of one wall texture.
//  (b) World: gfx/map0.x.m (Circle: the next mesh) from a fixed camera, rotating slowly, white ambient,
//      fog off, through world_ffp (world_ffp_lm for the two-texture lightmap surfaces of the ending scene).
//
// Buttons (the caller maps the Vita bits): Cross = switch (a) / (b); L / R = previous / next page in
// (a); Circle = next mesh and Triangle = toggle back-face culling and Square = stop / start the
// rotation, all in (b).

#include "engine/render/resource_set.h"
#include "platform/log.h"

#include <cstdint>

namespace debug {

struct ScreenInput {
    bool cross = false;
    bool circle = false;
    bool triangle = false;
    bool square = false;
    bool left = false;  // L trigger
    bool right = false; // R trigger
};

class ResourceScreen {
  public:
    static constexpr unsigned kPageCount = 7;

    // `set` must stay loaded for the screen's life. Logs a line per page / mesh when it is first shown.
    void Init(const render::ResourceSet &set, platform::Log &log);
    // Draws one frame and presents it. `tickCount` is the simulation's fixed-tick counter: the rotation
    // advances with it, so it runs at the same speed whatever the frame rate.
    void Frame(const ScreenInput &input, std::uint64_t tickCount);

  private:
    struct MeshChoice {
        const char *name;
        const render::Mesh *mesh = nullptr;
        float center[3] = {};
        float radius = 1.0f;
    };
    static constexpr unsigned kMeshChoices = 3;

    void DrawImagesPage();
    void DrawGrid();
    void DrawImageAtNativeSize(const char *name, const char *caption);
    void DrawFontPages();
    void DrawMipStrip();
    void DrawWorld(std::uint64_t tickCount);
    void Label(const char *text, int x, int y);
    void LogFirstShown(const char *what);

    const render::ResourceSet *set_ = nullptr;
    platform::Log *log_ = nullptr;
    const render::Font *hud_ = nullptr;
    const render::Font *pretext_ = nullptr;
    const render::Texture *white_ = nullptr;
    bool world_ = false;
    unsigned page_ = 0;
    unsigned mesh_ = 0;
    bool cull_ = true;
    bool rotating_ = true;
    float angle_ = 0.0f;
    std::uint64_t lastTick_ = 0;
    bool haveTick_ = false;
    std::uint32_t shown_ = 0; // bit set: what LogFirstShown has already reported
    MeshChoice meshes_[kMeshChoices];
};

} // namespace debug
