#pragma once

// UpdateFloors (game.bb:2885-5339): the dispatcher of the floor events. M5 step 5.1 ports its skeleton: the loop over
// every floor with a running timer (part A), the player's floor (part B), the locals of each part (FloorEnv) and the
// calls, in the original's order and under the original's conditions. Every event's own code is a handler in
// game/events/act_<name>.cpp: empty in 5.1, filled by steps 5.3 and 5.4 without touching this file.

#include "game/game_context.h"

namespace game {

// Called once per tick at game.bb:1264 (solo).
void UpdateFloors(GameContext &g);

} // namespace game
