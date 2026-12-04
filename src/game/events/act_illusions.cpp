#include "game/events/act_illusions.h"

#include "game/events/event_host.h"
#include "game/events/room_events_loop.h"
#include "game/game_context.h"

namespace game {

// ACT_ILLUSIONS part A, game.bb:3674-3748.
void ActIllusionsAll(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/room_events_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::IllusionsAll(run.ctx, env);
}

} // namespace game
