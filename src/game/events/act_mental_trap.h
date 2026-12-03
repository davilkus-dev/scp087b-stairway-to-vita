#pragma once

// ACT_MENTAL_TRAP: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only
// (act_mental_trap.h and act_mental_trap.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the
// event files"). Original code: game.bb:3046-3093 (every floor whose FloorTimer is above 0, part A); about 48 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActMentalTrapState {};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_MENTAL_TRAP, in
// the order of `For i = 0 To flooramount-1` (game.bb:3046).
void ActMentalTrapAll(GameContext &g, const FloorEnv &env);

} // namespace game
