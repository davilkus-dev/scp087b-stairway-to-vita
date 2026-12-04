#include "game/events/act_lights.h"

#include "game/events/small_events_host.h"

namespace game {

void ActLightsAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActLightsAllT(g.s, h, g.snd, env);
}

void ActLightsPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActLightsPlayerT(g.s, h, g.snd, env);
}

} // namespace game
