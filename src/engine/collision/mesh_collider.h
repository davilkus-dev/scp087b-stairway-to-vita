#pragma once

// A static triangle mesh as Blitz3D collides with it (M4 step 4.1, D-139 Proposed): the bounding-volume tree of
// reference/blitz3d/blitz3d/meshcollider.cpp with the same construction and the same visiting order, so that the
// triangle that wins a tie of hit times is the one Blitz picks (Collision::Update keeps the LAST of equal times).
// Plain C++17, no GL, no Vita headers.
//
// Built once at load time (it allocates; Blitz builds it lazily at the first collision, MeshModel::getCollider,
// meshmodel.cpp:133-160). Queries allocate nothing and never write to the collider, so one collider is shared by every
// copy of a mesh (CopyMesh shares the mesh data, D-135 item 1) and may be read by any thread that does not rebuild it.
//
// Triangle order: surfaces in order, each surface's triangles in order, vertex numbers offset by the vertices of the
// earlier surfaces (meshmodel.cpp:138-155). The mesh entries of the packs keep exactly the original's triangle order
// (D-129), and D-134 item 3 keeps the positions and indices in RAM; run-time meshes (CreateMesh / AddVertex /
// AddTriangle, which GetMentalRoomMesh uses, M5) hand the same two arrays per surface to Build.

#include "core/b3d_geom.h"
#include "engine/collision/collision.h"

#include <cstdint>
#include <vector>

namespace collision {

// One surface of a mesh: `positions` has 3 floats per vertex, `indices` 3 per triangle.
struct SurfaceSource {
    const float *positions = nullptr;
    std::uint32_t vertexCount = 0;
    const std::uint16_t *indices = nullptr;
    std::uint32_t triangleCount = 0;
};

// Counters of one query, summed by the caller (World::Stats). stats3d[0] of Blitz is `leafTriangles`.
struct QueryStats {
    std::uint32_t leafTriangles = 0;   // triangles of the leaves whose box overlapped the sweep (meshcollider.cpp:94)
    std::uint32_t trianglesTested = 0; // of them, those whose own box overlapped and reached Collision::TriangleCollide
    std::uint32_t nodesPruned = 0; // nodes the exact ray rejection skipped although their box overlapped the sweep box
    std::uint32_t trianglesPruned = 0; // triangles it skipped although their box overlapped the sweep box
};

class MeshCollider {
  public:
    static constexpr int kMaxLeafTriangles = 16; // meshcollider.cpp:4 (MAX_COLL_TRIS)

    // Replaces the content. False (and an empty collider) if an index is out of range or the mesh is too large for
    // 32-bit counts. An empty mesh (no triangles) is valid and never collides (mapnothing).
    bool Build(const SurfaceSource *surfaces, unsigned surfaceCount);

    // meshcollider.cpp:66-77 and 79-122: the sphere of `radius` swept along `line` (world space) against the mesh
    // placed by `tform`. `curr` keeps the nearest hit; returns true if this call lowered it (and then sets curr.surface
    // / curr.index to the triangle).
    //
    // SPEED-UP WITH IDENTICAL RESULTS (M5 step 5.4, D-139 note): a node or a triangle whose box overlaps the
    // AXIS-ALIGNED box of the sweep is also tested against the sweep itself, as the RAY of the line (from minus
    // infinity to its end: a contact slightly behind the start is a hit, Collision::Update) against the box grown by
    // radius + 1 cm. A swept sphere that touches a triangle has its centre within `radius` of the triangle, so on the
    // ray and inside that box; when the ray misses the box the triangle cannot be hit and the call of
    // Collision::TriangleCollide that would have answered false is left out. Nothing else changes: the order of the
    // remaining tests, the ties, the times and the normals are the same bit for bit (tests/test_pick_prune_54.py
    // compares CollideReference with this over the real rooms).
    bool Collide(const core::b3d::Line &line, float radius, const core::b3d::Transform &tform, Collision &curr,
                 QueryStats &stats) const;

    // The traversal exactly as meshcollider.cpp:79-122 runs it, without the rejection above. FOR TESTS ONLY (the oracle
    // of the comparison); the game never calls it.
    bool CollideReference(const core::b3d::Line &line, float radius, const core::b3d::Transform &tform, Collision &curr,
                          QueryStats &stats) const;

    // The box of the vertices the triangles use (the root node, meshcollider.cpp:125-133) and the box of every vertex
    // of the mesh (MeshModel::getBox, meshmodel.cpp:115-127; what EntityInView tests, bbblitz3d.cpp:1013).
    const core::b3d::Box &TreeBox() const { return nodes_.empty() ? emptyBox_ : nodes_[0].box; }
    const core::b3d::Box &VertexBox() const { return vertexBox_; }

    std::uint32_t TriangleCount() const { return static_cast<std::uint32_t>(tris_.size()); }
    std::uint32_t VertexCount() const { return static_cast<std::uint32_t>(verts_.size()); }
    std::uint32_t NodeCount() const { return static_cast<std::uint32_t>(nodes_.size()); }
    // Bytes held by the collider (vectors' payload).
    std::uint32_t Bytes() const;

  private:
    struct Tri {
        std::int32_t v[3];
        std::int32_t surface;
        std::uint32_t index;
        // False for a sliver or a point of a triangle (twice the area under 5% of the square of its longest edge):
        // Collision::TriangleCollide computes its plane from a cross product of rounding noise, so a "hit" of it can
        // lie anywhere. It is not rejected by the ray test (the reference traversal is kept for it, bit for bit).
        bool robust = true;
    };
    struct Node {
        core::b3d::Box box;
        std::int32_t left = -1, right = -1; // inner node: both children (or none for an empty mesh)
        std::uint32_t first = 0, count = 0; // leaf: `count` triangle numbers from leafTris_[first]
        bool robust = true;                 // every triangle below it is robust (only then may the ray test skip it)
    };

    std::int32_t CreateNode(const std::vector<std::int32_t> &tris, const std::vector<core::b3d::Vec3> &centres);
    core::b3d::Box NodeBox(const std::vector<std::int32_t> &tris) const;
    // The sweep in the mesh's own space for the rejection: the ray and the margin of the box test. `valid` is false
    // when the transform has no usable inverse (then nothing is rejected).
    struct LocalRay {
        core::b3d::Vec3 o, d;
        float margin = 0;
        bool valid = false;
    };
    template <bool kPrune>
    bool CollideNode(const core::b3d::Box &lineBox, const core::b3d::Line &line, float radius,
                     const core::b3d::Transform &tform, const LocalRay &ray, Collision &curr, QueryStats &stats,
                     std::int32_t node) const;
    template <bool kPrune>
    bool CollideImpl(const core::b3d::Line &line, float radius, const core::b3d::Transform &tform, Collision &curr,
                     QueryStats &stats) const;

    std::vector<core::b3d::Vec3> verts_;
    std::vector<Tri> tris_;
    std::vector<Node> nodes_;
    std::vector<std::int32_t> leafTris_;
    core::b3d::Box vertexBox_;
    core::b3d::Box emptyBox_;
};

} // namespace collision
