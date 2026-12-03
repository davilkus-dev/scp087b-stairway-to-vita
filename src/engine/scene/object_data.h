#pragma once

// The collision-related fields of a Blitz3D Object (reference/blitz3d/blitz3d/object.h:60-90) that every scene entity
// carries from M4 step 4.1 on (D-139 Proposed). Plain C++, no GL. The scene stores them; collision::World reads and
// writes them. Nothing here knows the game's collision types (hit_map ...): a type is just a number 0..999
// (bbblitz3d.cpp:1693).

#include "core/b3d_geom.h"

#include <cstdint>

namespace collision {
class MeshCollider;
}

namespace scene {

// What a mesh entity stands on for collision and EntityInView. Both come from the mesh, so every copy of a mesh gets
// the same (D-135 item 1: CopyMesh shares the mesh), and a copy keeps what its source had (Object::Object(const Object
// &)).
struct ModelGeometry {
    const collision::MeshCollider *collider = nullptr; // null: no polygon geometry (a pivot, a sprite, a skinned mesh)
    // The box of every vertex as loaded: MeshModel::getBox, the rest-pose box EntityInView tests (bbblitz3d.cpp:1013).
    // For a skinned mesh it is NOT the box of the animated pose (docs/HANDOVER.md, pitfalls).
    core::b3d::Box restBox;
    bool hasRestBox = false;
};

struct ObjectData {
    // object.cpp:6-9 and 41-43: type 0 collides with nothing, radii (1, 1, 1) until EntityRadius.
    int collisionType = 0;
    core::b3d::Vec3 radii{1, 1, 1};
    // EntityPickMode: 0 not pickable, 2 polygon (the only mode the game uses); `obscurer` is the flag EntityVisible
    // reads.
    int pickGeometry = 0;
    bool obscurer = false;
    // object.cpp:48-52: the transform of the end of the last UpdateWorld (or of the last ResetEntity), the "old
    // position" every sweep starts from, and the velocity UpdateWorld derived from it.
    core::b3d::Transform prevTform;
    core::b3d::Vec3 velocity;
    // The collisions of the last UpdateWorld that touched this entity: a list in collision::World's record pool
    // (object.h:86 `colls`). `collEpoch` says which UpdateWorld the list belongs to.
    std::int32_t collFirst = -1, collLast = -1, collCount = 0;
    std::uint32_t collEpoch = 0;
    ModelGeometry geometry;
};

} // namespace scene
