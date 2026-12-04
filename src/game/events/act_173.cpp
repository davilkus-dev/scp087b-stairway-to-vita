#include "game/events/act_173.h"

#include "game/events/small_events_host.h"

namespace game {

void Act173All(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    Act173AllT(g.s, h, g.snd, env);
}

void Act173Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    Act173PlayerT(g.s, h, g.snd, env);
}

} // namespace game
