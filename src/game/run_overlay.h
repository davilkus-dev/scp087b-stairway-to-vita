#pragma once

// The game's own 2D layer over the world (render thread only): the pause screen of game.bb:887-934, "Can't pause on
// this floor" (1843-1848) and the debug lines of M5 step 5.1. Drawn by the render thread from a RunHud copy, in the
// overlay hook after post_final (D-137). M5 step 5.1.
//
// Positions are the original's relative to the screen centre (docs/ARCHITECTURE.md "The 2D layer"): PAUSED at
// (GW/2-194, GH/2-118) over its shadow at (-197, -115), the prompts centred on the quit line's middle (D-137 item 13,
// D-138 item 13), "Can't pause on this floor" at (GW/2-151, GH-150). The death screen (YOU DIED) is step 5.2.

#include "core/string_table.h"
#include "engine/render/font.h"
#include "engine/render/resource_set.h"
#include "game/run_hud.h"
#include "platform/log.h"
#include "platform/system_settings.h"

namespace game {

class RunOverlay {
  public:
    RunOverlay() = default;
    ~RunOverlay();
    RunOverlay(const RunOverlay &) = delete;
    RunOverlay &operator=(const RunOverlay &) = delete;
    // Main thread, after the resources are loaded: the two fonts, the string tables, and (M5 step 5.4) the pictures of
    // the intro (English from the set, Russian from ru.pak) and the logo.
    bool Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log);
    void Shutdown();
    // Render thread, inside the overlay hook.
    void Draw(const RunHud &hud) const;

  private:
    void DrawScreen(const RunHud &hud) const;
    void DrawIntroSkip(const RunHud &hud) const; // M6 step 6.5

    const render::Font *hud_ = nullptr;     // gfx/courier.ttf.f18 (font1)
    const render::Font *pretext_ = nullptr; // gfx/pretext.ttf.f128 (font)
    core::StringTable strings_;
    core::StringTable stringsRu_;
    // M5 step 5.4: the 2D pictures of the blocking loops (game.bb:746, 769, 781, 4302). The done screen and the loading
    // screen share one logo (D-140); the Russian intro pictures are loaded here as the 2D test page loads them.
    const render::Texture *intro_[5] = {};
    const render::Texture *logo_ = nullptr; // gfx/scplogo.png.img (960 x 540)
    const render::Texture *done_ = nullptr; // gfx/scp.jpg.img (640 x 480)
    render::Texture introRu_[5];
    bool ruLoaded_ = false;
};

} // namespace game
