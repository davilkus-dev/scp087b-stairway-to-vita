#pragma once

// ACT_LIGHTS: M5 step 5.1 left this event as an empty stub; its step fills THIS pair of files only (act_lights.h and
// act_lights.cpp) and touches no shared file (docs/ARCHITECTURE.md "UpdateFloors and the event files").
// Original code: game.bb:3094-3118 (every floor whose FloorTimer is above 0, part A) and game.bb:4530-4538 (the
// player's floor, part B); about 34 lines.

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps it in Globals or in the FloorTimer; anything that has to
// survive a tick and is not in game/state.h goes here, and is reset by RestartGame like the rest of the game state.
struct ActLightsState {};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_LIGHTS, in the
// order of `For i = 0 To flooramount-1` (game.bb:3094).
void ActLightsAll(GameContext &g, const FloorEnv &env);
// Part B: called once per tick when the player's floor has FloorTimer > 0 and FloorActions = ACT_LIGHTS; `env.floor`
// is PlayerFloor (game.bb:4530).
void ActLightsPlayer(GameContext &g, const FloorEnv &env);

} // namespace game
