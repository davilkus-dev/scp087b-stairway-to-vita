#include "game/teleport.h"

#include "game/death_loop.h"
#include "game/scene_host.h"

namespace game {

void TeleportToFloor(GameContext &g, int num) {
    SceneHost host(g);
    TeleportToFloor(g.s, host, num); // death_loop.h, game.bb:5537-5562
}

} // namespace game
