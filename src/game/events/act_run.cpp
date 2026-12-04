#include "game/events/act_run.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRunAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRunAllT(g.s, h, g.snd, env);
}

void ActRunPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRunPlayerT(g.s, h, g.snd, env);
}

} // namespace game
