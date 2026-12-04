#include "game/events/act_charge173.h"

#include "game/events/small_events_host.h"

namespace game {

void ActCharge173Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActCharge173PlayerT(g.s, h, g.snd, env);
}

} // namespace game
