#include "game/floor_placement.h"

#include "core/blitz_primitives.h"
#include "core/depth_layers.h"
#include "game/collision_types.h"

#include <cmath>

namespace game {

bool IsEvenFloor(int floornum) {
    const float half = static_cast<float>(floornum) / 2.0f;
    return std::floor(half) == std::ceil(half); // game.bb:2049
}

FloorPlacement PlaceFloor(int floornum) {
    FloorPlacement p;
    const float y = static_cast<float>(-floornum * kFloorStep); // an Int expression, then a Float argument
    if (IsEvenFloor(floornum)) {
        p.x = 0.0f; // game.bb:2050
        p.y = y;
        p.z = 0.0f;
    } else {
        p.turnYaw = 180.0f; // game.bb:2052
        p.x = 8.0f;         // game.bb:2053
        p.y = y;
        p.z = -7.0f;
    }
    return p;
}

bool FloorHasSign(int floornum) {
    return !(floornum == 0 || floornum == 140); // game.bb:2056
}

SignPlacement PlaceSign(int floornum) {
    SignPlacement p;
    const float y = static_cast<float>(-floornum * kFloorStep) - 0.6f;
    if (IsEvenFloor(floornum)) {
        p.x = -0.24f; // game.bb:2114
        p.y = y;
        p.z = -0.5f;
    } else {
        p.x = 7.4f + 0.6f + 0.24f; // game.bb:2116, evaluated left to right in 32-bit floats
        p.y = y;
        p.z = -7.0f + 0.5f;
    }
    return p;
}

scene::EntityId CreateFloorRoom(scene::Scene &scene, const render::Mesh *room, const scene::ModelGeometry &geometry,
                                int floornum) {
    const scene::EntityId entity = scene.CreateModel(room); // game.bb:2044 CopyMesh: shares the GPU mesh (D-135)
    if (entity == scene::kNoEntity) {
        return entity;
    }
    scene.SetModelGeometry(entity, geometry); // CopyMesh shares the collider with the mesh (meshmodel.cpp:133-160)
    scene.EntityPickMode(entity, 2);          // game.bb:2046
    scene.EntityType(entity, hit_map);        // game.bb:2047
    const FloorPlacement p = PlaceFloor(floornum);
    if (p.turnYaw != 0.0f) {
        scene.TurnEntity(entity, 0.0f, p.turnYaw, 0.0f); // game.bb:2052
    }
    scene.PositionEntity(entity, p.x, p.y, p.z); // game.bb:2050, 2053
    return entity;
}

DoorAndLabel CreateDoorAndLabel(scene::Scene &scene, const render::Mesh *cube, const scene::ModelGeometry &cubeGeometry,
                                scene::TextureId doorTexture, scene::TextureId labelTexture) {
    DoorAndLabel r;
    r.door = scene.CreateModel(cube); // game.bb:2273
    scene.SetModelGeometry(r.door, cubeGeometry);
    scene.ScaleEntity(r.door, 0.5f, 1.0f, 0.5f);       // game.bb:2274
    scene.EntityType(r.door, hit_map);                 // game.bb:2275
    scene.PositionEntity(r.door, -3.5f, -1.0f, -0.5f); // game.bb:2276
    scene.EntityTexture(r.door, doorTexture);          // game.bb:2279
    r.label = scene.CreateModel(cube);                 // game.bb:2281
    scene.SetModelGeometry(r.label, cubeGeometry);
    scene.ScaleEntity(r.label, 0.35f, 0.35f, 0.35f);     // game.bb:2282
    scene.EntityType(r.label, hit_map);                  // game.bb:2283
    scene.PositionEntity(r.label, 0.34f, -0.7f, -1.49f); // game.bb:2284
    scene.EntityTexture(r.label, labelTexture);          // game.bb:2287
    // DEVIATION(D-191): both take floor 0's depth layer and stay in front of its walls up to the far plane.
    core::DepthLayer layer;
    layer.floor = 0;
    layer.units = core::kOnWallDepthUnits;
    scene.SetDepthLayer(r.door, layer);
    scene.SetDepthLayer(r.label, layer);
    return r;
}

} // namespace game
