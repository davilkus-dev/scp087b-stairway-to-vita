#pragma once

// STUB of M5 step 5.1, filled by step 5.2: UpdateEnemies (game.bb:1943-2000) and CreateEnemy (2002-2040). The main loop
// calls UpdateEnemies at the original's place (1209-1211, after the movement block, before the input history).

#include "game/game_context.h"

namespace game {

// game.bb:1943-2000. Step 5.2 ports it; 5.1 does nothing (there are no enemies yet).
void UpdateEnemies(GameContext &g);

} // namespace game
