#include "game/events/act_maze.h"

#include "game/events/small_events_host.h"

namespace game {

void ActMazePlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActMazePlayerT(g.s, h, g.snd, env);
}

} // namespace game
