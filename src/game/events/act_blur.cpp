#include "game/events/act_blur.h"

#include "game/events/small_events_host.h"

namespace game {

void ActBlurPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActBlurPlayerT(g.s, h, g.snd, env);
}

} // namespace game
