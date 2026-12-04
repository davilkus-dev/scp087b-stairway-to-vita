#include "game/events/act_flash.h"

#include "game/events/small_events_host.h"

namespace game {

void ActFlashPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActFlashPlayerT(g.s, h, g.snd, env);
}

} // namespace game
