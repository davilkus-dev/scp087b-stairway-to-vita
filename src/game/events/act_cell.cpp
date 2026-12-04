#include "game/events/act_cell.h"

#include "game/events/small_events_host.h"

namespace game {

void ActCellPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActCellPlayerT(g.s, h, g.snd, env);
}

} // namespace game
