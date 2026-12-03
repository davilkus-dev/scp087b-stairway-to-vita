#pragma once

// ACT_WAIT: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_wait.h and
// act_wait.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files").
// Original code: game.bb:3519-3563 (every floor whose FloorTimer is above 0, part A) and game.bb:5003-5029 (the
// player's floor, part B); about 72 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActWaitState {};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_WAIT, in the
// order of `For i = 0 To flooramount-1` (game.bb:3519).
void ActWaitAll(GameContext &g, const FloorEnv &env);
// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_WAIT; `env.floor`
// is PlayerFloor (game.bb:5003).
void ActWaitPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
