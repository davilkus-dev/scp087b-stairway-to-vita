#include "game/enemies.h"

#include "game/act.h"
#include "game/enemy_loop.h"
#include "game/leftover_enemies.h"
#include "game/scene_host.h"

namespace game {

int CreateEnemy(GameContext &g, float nx, float ny, float nz, scene::TextureId texture) {
    SceneHost host(g);
    const int handle = CreateEnemy(g.s, host, nx, ny, nz, texture); // enemy_loop.h, game.bb:2002-2040
    if (handle < 0) {
        g.log.Write(
            "GAME: FAIL CreateEnemy at %.1f %.1f %.1f: enemies %d of %d, entities %d of %d (the original has no "
            "limit; the event goes on with Null)",
            static_cast<double>(nx), static_cast<double>(ny), static_cast<double>(nz), g.s.enemies.Size(),
            HandlePool<Enemy, kMaxEnemies>::Capacity(), g.scene.EntityCount(), scene::kMaxEntities);
    }
    return handle;
}

void DeleteEnemy(GameContext &g, int handle) {
    Enemy *enemy = EnemyOf(g.s, handle);
    if (enemy == nullptr) {
        return;
    }
    SceneHost host(g);
    host.FreeEntity(enemy->collider);
    host.FreeEntity(enemy->obj);
    host.FreeEntity(enemy->soundemitter); // DEVIATION(D-143): a leaked pivot in the original
    g.s.enemies.Delete(handle);
}

void PruneLeftoverEnemies(GameContext &g) {
    RemoveLeftoverEnemies(g.s, [&g](int handle) {
        const Enemy &e = *EnemyOf(g.s, handle);
        g.log.Write("GAME: leftover enemy removed (made by %s on floor %d, player on floor %d)", ActName(e.homeAct),
                    e.homeFloor, g.s.PlayerFloor);
        for (const scene::EntityId entity : {e.collider, e.obj, e.soundemitter}) {
            g.audio.StopEntitySounds(g.scene, entity);
        }
        DeleteEnemy(g, handle);
    });
}

void UpdateEnemies(GameContext &g) {
    SceneHost host(g);
    UpdateEnemies(g.s, host, g.snd); // enemy_loop.h, game.bb:1943-2000
}

} // namespace game
