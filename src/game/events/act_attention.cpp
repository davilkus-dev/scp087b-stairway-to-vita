#include "game/events/act_attention.h"

#include "game/events/small_events_host.h"

namespace game {

void ActAttentionAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActAttentionAllT(g.s, h, g.snd, env);
}

} // namespace game
