#include "game/events/act_behind.h"

#include "game/events/small_events_host.h"

namespace game {

void ActBehindPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActBehindPlayerT(g.s, h, g.snd, env);
}

} // namespace game
