#include "game/events/act_trick2.h"

#include "game/events/small_events_host.h"

namespace game {

void ActTrick2Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActTrick2PlayerT(g.s, h, g.snd, env);
}

} // namespace game
