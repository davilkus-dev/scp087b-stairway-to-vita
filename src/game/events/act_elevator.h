#pragma once

// ACT_ELEVATOR: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_elevator.h
// and act_elevator.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files"). Original
// code: game.bb:5230-5301 (the player's floor, part B); about 72 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActElevatorState {};

// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_ELEVATOR; `env.floor`
// is PlayerFloor (game.bb:5230).
void ActElevatorPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
