#pragma once

// Where CreateFloor and CreateMap put things (M3 step 3.4). Ported from game.bb with its line numbers (original source
// after iconv -f cp1252 and stripping CR). Game layer: plain C++ over the scene graph, no GL, NO random numbers: the
// choice of WHICH room goes on a floor (CreateMap, game.bb:2543-2740, with its Rand calls) is M5; M5 calls
// CreateFloorRoom(scene, mesh, floornum) unchanged.
//
// What the original does with a floor (CreateFloor, game.bb:2042-2054):
//   room\mesh = CopyMesh(mesh)                         the copy is a new top-level entity, NOT parented to anything,
//   and
//                                                       shares the GPU buffers with every other copy (D-135)
//   even floor (Floor(n/2.0) = Ceil(n/2.0)):           PositionEntity(room\mesh, 0, -n*2, 0)
//   odd floor:                                         TurnEntity room\mesh, 0, 180, 0
//                                                       PositionEntity(room\mesh, 8, -n*2, -7)
// so floors are 2 units apart, and odd floors are the even layout turned half a turn about the vertical axis through
// (4, y, -3.5): x -> 8 - x, z -> -7 - z.
// The sign cube (game.bb:2100-2117) gets its position here too, as data; the sign itself (texture, glyph quads) is M3
// step 3.6, and the original creates none for floors 0 and 140 (game.bb:2056).

#include "engine/scene/scene.h"
#include "game/player_floor.h"

namespace render {
struct Mesh;
}

namespace game {

constexpr int kFloorStep = 2; // game.bb:2050, 2053, 2114, 2116: y = -floornum * 2

struct FloorPlacement {
    float x = 0, y = 0, z = 0;
    float turnYaw = 0; // degrees of TurnEntity before the position: 0 (even floor) or 180 (odd floor)
};

struct SignPlacement {
    float x = 0, y = 0, z = 0;
};
constexpr float kSignScale = 0.25f; // game.bb:2101

// game.bb:2049 / 2113: Floor(floornum / 2.0) = Ceil(floornum / 2.0).
bool IsEvenFloor(int floornum);
// game.bb:2049-2054.
FloorPlacement PlaceFloor(int floornum);
// game.bb:2056: no sign on floor 0 and floor 140 (the first floors of the two areas).
bool FloorHasSign(int floornum);
// game.bb:2113-2117.
SignPlacement PlaceSign(int floornum);
// game.bb:827, 1032: PlayerFloor = (-EntityY(collider) - 0.3) / 2 + 0.1, an Int variable (nearest-even rounding):
// PlayerFloorAtY, in player_floor.h (header only since M5 step 5.1).

// CreateFloor without the sign (game.bb:2044-2054): CopyMesh, EntityPickMode 2, EntityType hit_map, then TurnEntity and
// PositionEntity, in that order (the first UpdateWorld therefore sweeps against the identity placement of a new floor,
// docs/DECISIONS.md D-139). `geometry` is the collider and rest box of the room mesh (render::MeshGeometry). Returns
// the new entity (kNoEntity if the pool is full).
scene::EntityId CreateFloorRoom(scene::Scene &scene, const render::Mesh *room, const scene::ModelGeometry &geometry,
                                int floornum);

struct DoorAndLabel {
    scene::EntityId door = scene::kNoEntity, label = scene::kNoEntity;
};
// The door and the label cube of CreateMap (game.bb:2272-2287), made once, before the floors, at the world origin:
// door: CreateCube, ScaleEntity 0.5, 1, 0.5, PositionEntity -3.5, -1, -0.5 and its texture;
// label: CreateCube, ScaleEntity 0.35 on each axis, PositionEntity 0.34, -0.7, -1.49 and its texture.
// `cube` is the Blitz CreateCube mesh (render::CreateCubeMesh), `cubeGeometry` its collider (render::MeshGeometry).
// Both get EntityType hit_map (2275, 2283) right after ScaleEntity and before PositionEntity, as in the original.
DoorAndLabel CreateDoorAndLabel(scene::Scene &scene, const render::Mesh *cube, const scene::ModelGeometry &cubeGeometry,
                                scene::TextureId doorTexture, scene::TextureId labelTexture);

} // namespace game
