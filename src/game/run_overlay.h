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
    // Main thread, after the resources are loaded: the two fonts and the string tables (English now; Russian is M6).
    bool Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log);
    // Render thread, inside the overlay hook.
    void Draw(const RunHud &hud) const;

  private:
    const render::Font *hud_ = nullptr;     // gfx/courier.ttf.f18 (font1)
    const render::Font *pretext_ = nullptr; // gfx/pretext.ttf.f128 (font)
    core::StringTable strings_;
};

} // namespace game
