#include "game/events/act_lock.h"

#include "game/events/small_events_host.h"

namespace game {

void ActLockPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActLockPlayerT(g.s, h, g.snd, env);
}

} // namespace game
