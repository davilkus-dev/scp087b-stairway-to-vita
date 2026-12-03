#pragma once

// Death and restart (game.bb:5348-5535): Kill (called while KillTimer > 0, line 1269) and RestartGame. STUBS of M5
// step 5.1, filled by step 5.2. KillTimer is already set by the fall rules of the main loop (1237-1243); 5.1 draws no
// death screen.

#include "game/game_context.h"

namespace game {

// game.bb:5429-5535 Kill(). Step 5.2 ports it; 5.1 does nothing.
void Kill(GameContext &g);

} // namespace game
