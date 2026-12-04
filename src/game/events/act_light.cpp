#include "game/events/act_light.h"

#include "game/events/small_events_host.h"

namespace game {

void ActLightAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActLightAllT(g.s, h, g.snd, env);
}

} // namespace game
