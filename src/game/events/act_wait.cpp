#include "game/events/act_wait.h"

#include "game/events/small_events_host.h"

namespace game {

void ActWaitAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActWaitAllT(g.s, h, g.snd, env);
}

void ActWaitPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActWaitPlayerT(g.s, h, g.snd, env);
}

} // namespace game
