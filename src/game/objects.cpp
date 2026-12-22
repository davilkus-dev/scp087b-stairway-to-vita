#include "game/objects.h"

#include "core/depth_layers.h"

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
    // DEVIATION(D-191): where an event's door or block lies in the plane of a wall, floor or ceiling, the room is drawn
    // in front (the original flickers there). Drawing only: the collider is the cube as it was.
    core::DepthLayer layer;
    layer.units = core::kEventCubeDepthUnits;
    g.scene.SetDepthLayer(mesh, layer);
    GameObject obj;
    obj.mesh = mesh;
    if (g.s.objects.Add(obj) == nullptr) {
        g.scene.FreeEntity(mesh);
        return scene::kNoEntity;
    }
    return mesh;
}

} // namespace game
