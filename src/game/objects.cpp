#include "game/objects.h"

namespace game {

// game.bb:2121-2126.
scene::EntityId CreateObject(GameContext &g) {
    if (g.res.cube == nullptr) {
        return scene::kNoEntity;
    }
    const scene::EntityId mesh = g.scene.CreateModel(g.res.cube); // CreateCube()
    if (mesh == scene::kNoEntity) {
        return scene::kNoEntity;
    }
    g.scene.SetModelGeometry(mesh, g.res.cubeGeometry); // the cube's collider, as CreateDoorAndLabel does
    GameObject obj;
    obj.mesh = mesh;
    if (g.s.objects.Add(obj) == nullptr) {
        g.scene.FreeEntity(mesh);
        return scene::kNoEntity;
    }
    return mesh;
}

} // namespace game
