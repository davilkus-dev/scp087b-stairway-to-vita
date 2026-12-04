#include "game/events/act_turnaround.h"

#include "game/events/small_events_host.h"

namespace game {

void ActTurnAroundPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActTurnAroundPlayerT(g.s, h, g.snd, env);
}

} // namespace game
