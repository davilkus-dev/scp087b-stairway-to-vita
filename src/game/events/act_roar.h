#pragma once

// ACT_ROAR: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_roar.h and
// act_roar.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files").
// Original code: game.bb:4987-5002 (the player's floor, part B); about 16 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActRoarState {};

// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_ROAR; `env.floor`
// is PlayerFloor (game.bb:4987).
void ActRoarPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
