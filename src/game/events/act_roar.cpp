#include "game/events/act_roar.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRoarPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRoarPlayerT(g.s, h, g.snd, env);
}

} // namespace game
