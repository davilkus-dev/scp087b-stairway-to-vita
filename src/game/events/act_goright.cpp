#include "game/events/act_goright.h"

#include "game/events/small_events_host.h"

namespace game {

void ActGoRightPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActGoRightPlayerT(g.s, h, g.snd, env);
}

} // namespace game
