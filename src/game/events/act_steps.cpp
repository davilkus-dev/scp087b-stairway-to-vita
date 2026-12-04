#include "game/events/act_steps.h"

#include "game/events/small_events_host.h"

namespace game {

void ActStepsPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActStepsPlayerT(g.s, h, g.snd, env);
}

} // namespace game
