#include "game/events/act_proceed.h"

#include "game/events/small_events_host.h"

namespace game {

void ActProceedPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActProceedPlayerT(g.s, h, g.snd, env);
}

} // namespace game
