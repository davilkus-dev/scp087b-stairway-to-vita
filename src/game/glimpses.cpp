#include "game/glimpses.h"

#include "game/enemy_loop.h"
#include "game/scene_host.h"

namespace game {

// game.bb:2129-2135.
bool CreateGlimpse(GameContext &g, float nx, float ny, float nz, scene::TextureId texture) {
    scene::Scene &scene = g.scene;
    const scene::EntityId obj = scene.CreateSprite(); // g\obj = CreateSprite()
    if (obj == scene::kNoEntity) {
        return false;
    }
    Glimpse entry;
    entry.obj = obj;
    if (g.s.glimpses.Add(entry) == nullptr) {
        scene.FreeEntity(obj);
        return false;
    }
    scene.EntityTexture(obj, texture);
    scene.ScaleSprite(obj, 0.3f, 0.3f);
    scene.PositionEntity(obj, nx, ny, nz);
    return true;
}

void CreateGlimpseSprites(GameContext &g) {
    for (int k = 0; k < g.s.plan.glimpseCount; ++k) {
        const GlimpsePlan &p = g.s.plan.glimpses[k];
        CreateGlimpse(g, p.x, p.y, p.z, g.res.GlimpseTextures[p.texture & 3]);
    }
}

// game.bb:2137-2155 UpdateGlimpses; the call site is the main loop at 1266 (game/run.cpp).
void UpdateGlimpses(GameContext &g) {
    SceneHost host(g);
    UpdateGlimpses(g.s, host, g.snd); // enemy_loop.h
}

} // namespace game
