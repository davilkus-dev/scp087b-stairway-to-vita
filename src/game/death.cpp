#include "game/death.h"

#include "game/death_loop.h"
#include "game/scene_host.h"

namespace game {

void Kill(GameContext &g) {
    SceneHost host(g);
    Kill<false>(g.s, host, g.snd, g.cfg.Brightness); // death_loop.h, game.bb:5429-5535 (solo: PlayState = GAME_SOLO)
}

} // namespace game
