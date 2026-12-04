#include "game/events/act_ending.h"

#include "game/events/ending_loop.h"
#include "game/events/event_host.h"
#include "game/game_context.h"

namespace game {

// ACT_ENDING part A, game.bb:3824-4081.
void ActEndingAll(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/ending_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::EndingAll(run.ctx, env);
}

// One pass of the white-out loop, game.bb:4012-4017 (see act_ending.h).
bool EndingWhiteoutStep(GameContext &g, PassTiming &timing) {
    EventRun run(g);
    const bool over = set_pieces::EndingWhiteoutPass(run.ctx);
    timing = run.host.timing;
    return over;
}

} // namespace game
