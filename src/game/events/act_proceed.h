#pragma once

// ACT_PROCEED: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_proceed.h and
// act_proceed.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files").
// Original code: game.bb:4396-4404 (the player's floor, part B); about 9 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActProceedState {};

// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_PROCEED; `env.floor`
// is PlayerFloor (game.bb:4396).
void ActProceedPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
