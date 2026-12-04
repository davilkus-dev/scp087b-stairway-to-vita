#include "game/events/act_cell_2.h"

#include "game/events/small_events_host.h"

namespace game {

void ActCell2Player(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActCell2PlayerT(g.s, h, g.snd, env);
}

} // namespace game
