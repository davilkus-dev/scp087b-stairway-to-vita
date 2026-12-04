#include "game/events/act_173_2.h"

#include "game/events/event_host.h"
#include "game/events/room_events_loop.h"
#include "game/game_context.h"

namespace game {

// ACT_173_2 part A, game.bb:3390-3435.
void Act173_2All(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/room_events_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::Act173_2All(run.ctx, env);
}

// ACT_173_2 part B, game.bb:4612-4672.
void Act173_2Player(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/room_events_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::Act173_2Player(run.ctx, env);
}

} // namespace game
