#include "game/events/act_unknown.h"

#include "game/events/small_events_host.h"

namespace game {

void ActUnknownPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActUnknownPlayerT(g.s, h, g.snd, env);
}

} // namespace game
