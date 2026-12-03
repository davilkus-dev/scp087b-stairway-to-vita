#pragma once

// ACT_BREATH: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_breath.h and
// act_breath.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files").
// Original code: game.bb:4552-4564 (the player's floor, part B); about 13 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActBreathState {};

// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_BREATH; `env.floor`
// is PlayerFloor (game.bb:4552).
void ActBreathPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
