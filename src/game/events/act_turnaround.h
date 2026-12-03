#pragma once

// ACT_TURNAROUND: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only
// (act_turnaround.h and act_turnaround.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the
// event files"). Original code: game.bb:4496-4507 (the player's floor, part B); about 12 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActTurnAroundState {};

// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_TURNAROUND;
// `env.floor` is PlayerFloor (game.bb:4496).
void ActTurnAroundPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
