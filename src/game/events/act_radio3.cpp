#include "game/events/act_radio3.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRadio3Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRadio3PlayerT(g.s, h, g.snd, env);
}

} // namespace game
