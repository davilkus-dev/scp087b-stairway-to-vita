#pragma once

// ACT_ENDING_2: M5 step 5.1 left this event as a stub; M5 step 5.4 filled it (the handler is a template in
// events/ending_loop.h, this pair of files is the dispatcher's entry and the event's state). Original code:
// game.bb:4082-4375 (every floor whose FloorTimer is above 0, part A).

#include "game/events/floor_env.h"
#include "game/events/sequence_types.h"
#include "game/screen_state.h"

namespace game {

// What this event keeps between ticks. The credits of the original (game.bb:4294-4357, `While QUIT ... Delay 16 ...
// Wend`) are a sequence: the handler starts it (`credits`), game::Run runs its passes (Ending2CreditsStep) until QUIT
// is False and calls the handler again with `resume`, which carries on after the loop (4360). The credits' passes are
// the original's, one per 16 ms.
struct ActEnding2State {
    bool credits = false; // the loop is running: the tick waits
    bool resume = false;  // the loop is over: the next call of the handler carries on after it
    int floor = 0;        // the floor whose handler started it
};

// Part A: called once per tick for every floor `env.floor` with FloorTimer > 0 and FloorActions = ACT_ENDING_2, in the
// order of `For i = 0 To flooramount-1` (game.bb:4082).
void ActEnding2All(GameContext &g, const FloorEnv &env);

// One pass of the credits loop (game.bb:4294-4357) for game::Run: `screen` is what the pass's Flips show, `publisher`
// the frame of the passes that render the world, `timing` the Delays and Flips the pass called. True when the loop is
// over (QUIT is False).
bool Ending2CreditsStep(GameContext &g, ScreenState &screen, const FramePublisher &publisher, PassTiming &timing);

} // namespace game
