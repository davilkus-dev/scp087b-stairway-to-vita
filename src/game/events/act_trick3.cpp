#include "game/events/act_trick3.h"

#include "game/events/small_events_host.h"

namespace game {

void ActTrick3Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActTrick3PlayerT(g.s, h, g.snd, env);
}

} // namespace game
