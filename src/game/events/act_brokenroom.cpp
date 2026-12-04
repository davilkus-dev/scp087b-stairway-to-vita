#include "game/events/act_brokenroom.h"

#include "game/events/small_events_host.h"

namespace game {

void ActBrokenRoomAll(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActBrokenRoomAllT(g.s, h, g.snd, env);
}

void ActBrokenRoomPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActBrokenRoomPlayerT(g.s, h, g.snd, env);
}

} // namespace game
