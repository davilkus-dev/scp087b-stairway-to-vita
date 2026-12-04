#include "game/events/act_radio2.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRadio2Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRadio2PlayerT(g.s, h, g.snd, env);
}

} // namespace game
