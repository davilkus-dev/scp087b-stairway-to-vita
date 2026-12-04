#include "game/events/act_sudden_attack.h"

#include "game/events/small_events_host.h"

namespace game {

void ActSuddenAttackAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActSuddenAttackAllT(g.s, h, g.snd, env);
}

} // namespace game
