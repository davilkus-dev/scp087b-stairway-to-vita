#pragma once

// The render-thread side of the app's own pictures that are not menus (M6 step 6.1, D-150): the loading screen of the
// Play flow. The menus are drawn by ui::Renderer from the toolkit's DrawList; the world and the run's own 2D screens
// (intro, pause, death, credits) are drawn by the debug host as before.
//
// The loading screen is the one of M3 (engine/render/loading_screen.h, plan 14, D-137 item 6): black, scp.jpg centred,
// the label "Creating stairwell . . ." in the HUD font at the place of the original's, and a 3 px grey bar along the
// picture's width. It is drawn here, inside the overlay hook, because the renderer is up by now (loading_screen.cpp
// draws before it exists and presents by itself); the picture, the font and the texts are the ones the run's overlay
// already uses.

#include "core/string_table.h"
#include "engine/render/resource_set.h"
#include "platform/log.h"

namespace app {

class AppDraw {
  public:
    // Main thread. `strings` are the English and the Russian table (each has "loading.creating"). False if the logo or
    // the HUD font is missing from the loaded set, or a table has no label.
    // M6 step 6.6 (D-154): the game set is not loaded at boot any more, so this loads its own copies of the two entries (game.pak:
    // the logo and the HUD font, a few hundred KB) like loading_screen.h does. Destroyed with the object.
    bool Init(const core::StringTable &english, const core::StringTable &russian, platform::Log &log);
    ~AppDraw();
    // Render thread, inside the overlay hook (the display is black already: the empty scene).
    void DrawLoading(float fraction, bool russian) const;

  private:
    render::Texture logo_; // gfx/scp.jpg.img, 640 x 480, the one shared logo (D-140)
    render::Font hud_;     // gfx/courier.ttf.f18
    const core::StringTable *strings_[2] = {nullptr, nullptr};
};

} // namespace app
