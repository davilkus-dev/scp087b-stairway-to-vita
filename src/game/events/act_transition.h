#pragma once

// ACT_TRANSITION: M5 step 5.1 left this event as a stub; M5 step 5.4 filled it (the handler is a template in
// events/room_events_loop.h, this pair of files is the dispatcher's entry and the event's state). Original code:
// game.bb:3590-3673 (every floor whose FloorTimer is above 0, part A).

#include "game/events/floor_env.h"

namespace game {

// What this event keeps between ticks. The original keeps nothing outside FloorTimer and the Globals of game/state.h.
struct ActTransitionState {
    int lost = 0; // D-195: ticks the hunter spent at a place where it lost the player
};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_TRANSITION, in
// the order of `For i = 0 To flooramount-1` (game.bb:3590).
void ActTransitionAll(GameContext &g, const FloorEnv &env);

} // namespace game
