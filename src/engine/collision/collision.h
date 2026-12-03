#pragma once

// The narrow phase of Blitz3D's collision system (M4 step 4.1, D-139 Proposed): the swept SPHERE against a triangle or
// another sphere, ported from reference/blitz3d/blitz3d/collision.cpp (the "NEW VERSION", lines 150-307; the OLD
// VERSION in the comment block there is not what Blitz3D runs). Plain C++17, no GL, no Vita headers, no allocation,
// 32-bit floats with the operation order of the original (the build passes -ffp-contract=off for this module).
//
// A sweep is a Line: `o` is the start of the sphere's centre, `d` the whole move of this update; the "time" of a hit is
// the fraction of `d` at which the sphere touches. The ellipsoid of the game (x radius 0.2, y radius 0.72) is turned
// into a sphere by scaling the world's y, which collision::World does (world.cpp:131-146); this file only knows
// spheres.
//
// Not ported, because the game never reaches them (Collisions calls: game.bb:644-652, EntityPickMode: 2046 only):
// Collision::boxCollide (method 3, box) and the sphere-vs-sphere overload with an ellipsoid dest. See world.h.

#include "core/b3d_geom.h"

#include <cstdint>

namespace collision {

// collision.cpp:4: moves a contact plane out by this much, and is the slack of Collision::update.
constexpr float kCollisionEpsilon = .001f;

// collision.h:8-21. `surface` and `index` name the triangle that was hit (Blitz keeps a Surface pointer and an
// unsigned short): the surface number in the mesh and the triangle number in that surface, as MeshCollider was built.
struct Collision {
    float time = 1;
    core::b3d::Vec3 normal;
    std::int32_t surface = -1;
    std::uint32_t index = ~0u;

    // collision.cpp:146-156. True and the new nearest hit when the contact at `t` is ahead of (or within
    // kCollisionEpsilon behind) the start of the sweep, the sphere moves INTO the surface and the hit is nearer than
    // the one kept.
    bool Update(const core::b3d::Line &line, float t, const core::b3d::Vec3 &n);

    // collision.cpp:162-180 (sphere against a sphere of radius `destRadius` centred at `dest`; radii add).
    bool SphereCollide(const core::b3d::Line &line, float radius, const core::b3d::Vec3 &dest, float destRadius);

    // collision.cpp:259-292 (the sphere of radius `radius` swept along `line` against one triangle; face hit, then the
    // three edge capsules, which include the corner spheres).
    bool TriangleCollide(const core::b3d::Line &line, float radius, const core::b3d::Vec3 &v0,
                         const core::b3d::Vec3 &v1, const core::b3d::Vec3 &v2);
};

} // namespace collision
