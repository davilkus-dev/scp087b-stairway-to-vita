#include "game/events/act_hallwaytrap.h"

#include "game/events/small_events_host.h"

namespace game {

void ActHallwayTrapPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActHallwayTrapPlayerT(g.s, h, g.snd, env);
}

} // namespace game
