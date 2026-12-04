#include "game/events/act_run_4.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRun4All(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRun4AllT(g.s, h, g.snd, env);
}

void ActRun4Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRun4PlayerT(g.s, h, g.snd, env);
}

} // namespace game
