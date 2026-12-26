#pragma once

// What the simulation thread tells the render thread about the app each tick (M6 step 6.1, D-150), through a triple
// buffer (engine/scene/snapshot_exchange.h, D-116): the state, the progress of the loading bar, the language of the HUD
// texts and, in the main menu, the picture of the screen stack. Plain data.

#include "app/app_state.h"
#include "engine/ui/draw_list.h"

namespace app {

struct AppView {
    AppState state = AppState::Boot;
    float loading = 0.0f; // Loading: 0..1 (the bar)
    bool russian = false; // the language of the HUD font's texts (the loading label)
    bool debugMenu = false; // M6 step 6.3 (D-153): `ui` is the debug menu's stack (over the world, or alone in the main menu)
    bool hints = false;   // M6 step 6.6 (D-154): `ui` holds the first-run control hints, drawn over the run
    bool saveIcon = false; // D-197: `ui` ends with the save icon (over whatever else it holds), over the run
    ui::DrawList ui;      // MainMenu, Pause, debugMenu or the hints: the screen stack; then the save icon; empty otherwise
};

} // namespace app
