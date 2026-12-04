#include "game/events/act_elevator_start.h"

#include "game/events/elevator_loop.h"
#include "game/events/event_host.h"
#include "game/game_context.h"

namespace game {

// ACT_ELEVATOR_START part A, game.bb:2906-3001.
void ActElevatorStartAll(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/elevator_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::ElevatorStartAll(run.ctx, env);
}

} // namespace game
