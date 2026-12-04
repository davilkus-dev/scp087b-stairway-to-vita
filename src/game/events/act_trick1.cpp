#include "game/events/act_trick1.h"

#include "game/events/small_events_host.h"

namespace game {

void ActTrick1Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActTrick1PlayerT(g.s, h, g.snd, env);
}

} // namespace game
