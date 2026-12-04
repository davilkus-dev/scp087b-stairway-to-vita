#include "game/events/act_spider.h"

#include "game/events/small_events_host.h"

namespace game {

void ActSpiderPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActSpiderPlayerT(g.s, h, g.snd, env);
}

} // namespace game
