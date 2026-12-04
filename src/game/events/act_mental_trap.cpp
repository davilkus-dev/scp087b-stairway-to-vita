#include "game/events/act_mental_trap.h"

#include "game/events/small_events_host.h"

namespace game {

void ActMentalTrapAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActMentalTrapAllT(g.s, h, g.snd, env);
}

} // namespace game
