#pragma once

#include "game/game_context.h"

namespace game {

// game.bb:5537-5562 TeleportToFloor(num): moves the player's collider to the landing of floor `num`. Events call it
// (step 5.2 and later); the debug floor jump of step 5.1 uses it. The collider's type is switched to hit_map and back
// around the move, which resets its sweep state (no sweep from the old place), then dropspeed = 0.
void TeleportToFloor(GameContext &g, int num);

} // namespace game
