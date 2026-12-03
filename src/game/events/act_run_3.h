#pragma once

// ACT_RUN_3: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_run_3.h and
// act_run_3.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files").
// Original code: game.bb:3287-3342 (every floor whose FloorTimer is above 0, part A) and game.bb:4592-4600 (the
// player's floor, part B); about 65 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActRun3State {};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_RUN_3, in the
// order of `For i = 0 To flooramount-1` (game.bb:3287).
void ActRun3All(GameContext &g, const FloorEnv &env);
// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_RUN_3; `env.floor`
// is PlayerFloor (game.bb:4592).
void ActRun3Player(GameContext &g, const FloorEnv &env);

} // namespace game
