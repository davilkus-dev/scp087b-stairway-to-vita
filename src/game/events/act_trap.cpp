#include "game/events/act_trap.h"

#include "game/events/small_events_host.h"

namespace game {

void ActTrapAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActTrapAllT(g.s, h, g.snd, env);
}

void ActTrapPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActTrapPlayerT(g.s, h, g.snd, env);
}

} // namespace game
