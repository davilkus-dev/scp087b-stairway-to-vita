#include "game/events/act_breath.h"

#include "game/events/small_events_host.h"

namespace game {

void ActBreathPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActBreathPlayerT(g.s, h, g.snd, env);
}

} // namespace game
