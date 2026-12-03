#pragma once

// Death and restart (game.bb:5348-5535, M5 step 5.2): Kill (called while KillTimer > 0, line 1269), the death screen's
// loop and RestartGame. The logic is the templates of death_loop.h, proven against the original text; Kill is the part
// that needs only the scene and the audio and is instantiated here, the death screen's passes and RestartGame need the
// run's floors and are driven by game::Run (run.cpp), which owns them.

#include "game/game_context.h"

namespace game {

// game.bb:5429-5535 Kill(), up to the death screen: the fall of the camera, the red fade, the fading volumes. After
// KillTimer passes 240 it sets g.s.DeathScreen, and Run takes over with the loop's passes.
void Kill(GameContext &g);

} // namespace game
