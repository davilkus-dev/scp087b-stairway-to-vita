#include "game/events/act_ending_2.h"

#include "game/events/ending_loop.h"
#include "game/events/event_host.h"
#include "game/game_context.h"

namespace game {

// ACT_ENDING_2 part A, game.bb:4082-4375.
void ActEnding2All(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/ending_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::Ending2All(run.ctx, env);
}

// One pass of the credits loop, game.bb:4294-4357 (see act_ending_2.h).
bool Ending2CreditsStep(GameContext &g, ScreenState &screen, const FramePublisher &publisher, PassTiming &timing) {
    EventRun run(g);
    run.host.screen = &screen;
    run.host.publisher = publisher;
    const bool over = set_pieces::Ending2CreditsPass(run.ctx, g.s.events.ending_2.floor);
    timing = run.host.timing;
    return over;
}

} // namespace game
