#pragma once

// ACT_ELEVATOR: M5 step 5.1 left this event as a stub; M5 step 5.4 filled it (the handler is a template in
// events/elevator_loop.h, this pair of files is the dispatcher's entry and the event's state). Original code:
// game.bb:5230-5301 (the player's floor, part B).

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks: nothing outside FloorTimer and the Globals of game/state.h (the original keeps
// nothing else).
struct ActElevatorState {};

// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_ELEVATOR; `env.floor`
// is PlayerFloor (game.bb:5230).
void ActElevatorPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
