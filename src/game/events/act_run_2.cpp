#include "game/events/act_run_2.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRun2All(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRun2AllT(g.s, h, g.snd, env);
}

void ActRun2Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRun2PlayerT(g.s, h, g.snd, env);
}

} // namespace game
