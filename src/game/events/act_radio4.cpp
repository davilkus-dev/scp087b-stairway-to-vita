#include "game/events/act_radio4.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRadio4Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRadio4PlayerT(g.s, h, g.snd, env);
}

} // namespace game
