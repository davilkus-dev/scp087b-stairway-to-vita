#include "game/events/act_corner_trap.h"

#include "game/events/small_events_host.h"

namespace game {

void ActCornerTrapPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActCornerTrapPlayerT(g.s, h, g.snd, env);
}

} // namespace game
