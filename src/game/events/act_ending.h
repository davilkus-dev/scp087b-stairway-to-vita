#pragma once

// ACT_ENDING: M5 step 5.1 left this event as a stub; M5 step 5.4 filled it (the handler is a template in
// events/ending_loop.h, this pair of files is the dispatcher's entry and the event's state). Original code:
// game.bb:3824-4081 (every floor whose FloorTimer is above 0, part A).

#include "game/events/floor_env.h"
#include "game/events/sequence_types.h"

namespace game {

// What this event keeps between ticks. The white-out loop of the original (game.bb:4012-4017, `For j = 0 To 30 : Cls :
// UpdateWorld : RenderWorld : Delay 20 : Next`) is a sequence: the handler starts it (`whiteout`), game::Run runs its
// 31 passes (EndingWhiteoutStep) and calls the handler again with `resume`, which goes on after the loop
// (docs/ARCHITECTURE.md "Sequences").
struct ActEndingState {
    int liftWaited = 0;    // D-195: ticks the lift has waited at the bottom
    bool whiteout = false; // the loop is running: the tick waits
    bool resume = false;   // the loop is over: the next call of the handler carries on after it (4018)
    int pass = 0;          // passes done (j)
    int floor = 0;         // the floor whose handler started it (the resume point of UpdateFloors)
};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_ENDING, in the
// order of `For i = 0 To flooramount-1` (game.bb:3824).
void ActEndingAll(GameContext &g, const FloorEnv &env);

// One pass of the white-out loop (game.bb:4012-4017) for game::Run, which calls it on the original's clock (20 ms per
// pass, `Delay 20`): the pass's Delays go to `timing`. True after the 31st pass, when the loop is over.
bool EndingWhiteoutStep(GameContext &g, PassTiming &timing);

} // namespace game
