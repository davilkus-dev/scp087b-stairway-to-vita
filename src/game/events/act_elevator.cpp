#include "game/events/act_elevator.h"

#include "game/events/elevator_loop.h"
#include "game/events/event_host.h"
#include "game/game_context.h"

namespace game {

// ACT_ELEVATOR part B, game.bb:5230-5301.
void ActElevatorPlayer(GameContext &g, const FloorEnv &env) {
    // The handler is the template of events/elevator_loop.h (M5 step 5.1 left a stub here, step 5.4 filled it).
    EventRun run(g);
    set_pieces::ElevatorPlayer(run.ctx, env);
}

} // namespace game
