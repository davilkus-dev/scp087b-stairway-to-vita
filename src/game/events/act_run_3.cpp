#include "game/events/act_run_3.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRun3All(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRun3AllT(g.s, h, g.snd, env);
}

void ActRun3Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRun3PlayerT(g.s, h, g.snd, env);
}

} // namespace game
