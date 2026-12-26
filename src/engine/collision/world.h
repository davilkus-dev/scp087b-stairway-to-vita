#pragma once

// Blitz3D's World: the collision table, UpdateWorld's collision pass, the collision results, LinePick, EntityVisible
// and EntityInView (M4 step 4.1, D-139 Proposed). Ported from reference/blitz3d/blitz3d/world.cpp (addCollision 62-80,
// hitTest 82-97, checkLOS 99-119, traceRay 121-139, collide 145-282 "NEW VERSION", update 349-378), the command
// wrappers of reference/blitz3d/bbruntime/bbblitz3d.cpp (bbCollisions 268, bbUpdateWorld 275, bbLinePick 987,
// bbEntityVisible 1003, bbEntityInView 1009, bbPicked* 1026-1065, bbEntityCollided 1734, bbCountCollisions 1745,
// bbCollision* 1750-1790) and object.cpp (beginUpdate / endUpdate 66-86). Plain C++17: no GL, no Vita headers, no
// allocation after construction.
//
// THREADING (D-116): like the Scene it works on, a World is used by the simulation thread only. The renderer never
// sees it.
//
// What is ported, and what is not (the game's use decides, docs/SOURCE_MAP.md "Collision"):
//   Collisions(src, dst, method, response)  methods 1 (sphere, ellipsoid-vs-sphere) and 2 (ellipsoid-vs-polygon);
//                                            responses 2 (slide) and 3 (slide in xz). The game's table
//                                            (game.bb:644-652) has exactly these. Method 3 (box, EntityBox) and
//                                            response 1 (stop) are never reached: Collisions() refuses them and counts
//                                            it (Stats::rejectedRules).
//   EntityPickMode                           mode 2 (polygon); mode 1 works as in Blitz (a sphere of the entity's
//   radius);
//                                            mode 3 (box) is not ported.
//   LinePick / PickedX..Z / PickedNX..NZ / PickedTime / PickedEntity / PickedSurface / PickedTriangle, EntityVisible,
//   EntityInView, CountCollisions, CollisionX..Z / NX..NZ / Entity / Time, EntityCollided, UpdateWorld, Collisions,
//   ClearCollisions. ResetEntity, EntityType, EntityRadius, EntityPickMode, Hide/ShowEntity are Scene commands.
//   Not ported (unused): EntityPick, CameraPick, EntityBox, CollisionSurface / Triangle, TFormPoint-style helpers.
//
// Fixed pools (nothing is allocated after the constructor): 32 collision rules, 512 collision records (two per
// registered hit; at most 9 hits per mover and update, so 28 movers fit), the entity list of the scene
// (1024).

#include "core/b3d_geom.h"
#include "engine/collision/collision.h"
#include "engine/collision/mesh_collider.h"
#include "engine/scene/scene.h"

#include <cstdint>

namespace collision {

constexpr int kMaxCollisionTypes = 1000; // bbblitz3d.cpp:1697: EntityType IDs are 0..999
constexpr int kMaxRules = 32;            // the game registers 7 (game.bb:644-652)
constexpr int kMaxRecords = 512;
constexpr int kMaxHits = 10; // world.cpp:123: a sweep registers at most 9 hits (the tenth stops it)
// How far the broad phase widens the sweep box before it may reject a mesh (see World::BroadAccepts). 5 cm against
// float errors below 2e-4 for coordinates up to 512 (floor 210 is at y = -420).
constexpr float kBroadMargin = 0.05f;

enum CollisionMethod { kMethodSphere = 1, kMethodPolygon = 2, kMethodBox = 3 }; // world.h:12-16
enum CollisionResponse {
    kResponseNone = 0,
    kResponseStop = 1,
    kResponseSlide = 2,
    kResponseSlideXZ = 3
}; // world.h:19-24

// Counters since the last TakeStats(); the debug HUD logs them once a second.
struct Stats {
    std::uint32_t updates = 0;    // UpdateWorld calls
    std::uint32_t sweeps = 0;     // movers that actually moved (world.cpp:114: sv != dv) and have a rule
    std::uint32_t passes = 0;     // iterations of the sweep loop (hit tests of all rules, world.cpp:150)
    std::uint32_t candidates = 0; // destination meshes that passed the broad phase and were sent to MeshCollider
    std::uint32_t broadRejected =
        0; // meshes the broad phase left out (each is a mesh Blitz's own root test also rejects)
    std::uint32_t meshQueries = 0;     // = candidates for polygon rules; MeshCollider::Collide calls
    std::uint32_t leafTriangles = 0;   // stats3d[0] of Blitz: triangles of the leaves reached
    std::uint32_t trianglesTested = 0; // triangles that reached Collision::TriangleCollide
    std::uint32_t collisions = 0;      // registered hits (Collided() calls)
    std::uint32_t hitLimit = 0;        // sweeps ended by MAX_HITS or "squished": position restored (world.cpp:277-281)
    std::uint32_t picks = 0;           // LinePick calls
    std::uint32_t visibilityTests = 0; // EntityVisible calls
    std::uint32_t inViewTests = 0;     // EntityInView calls
    std::uint32_t pickCandidates = 0;  // meshes that passed the broad phase in picks and visibility tests
    std::uint32_t pickBoxTests = 0;    // box tests of picks and visibility tests (one per pickable mesh, hidden or not)
    std::uint32_t pickHiddenBoxTests = 0; // of those, the tests of hidden entities marked SetPickWhenHidden
    std::uint32_t recordOverflow = 0;   // collisions not recorded because the record pool was full (never in the game)
    std::uint32_t rejectedRules = 0;    // Collisions() calls for a method or response that is not ported
    std::uint32_t unsupportedPicks = 0; // entities skipped by a pick because their pick mode is not ported
    std::uint32_t pickMicros = 0;  // microseconds spent in LinePick and EntityVisible (step 5.3, the slow-tick line)
    std::uint32_t inViewNoBox = 0; // EntityInView on a mesh entity without a rest box (a missing SetModelGeometry)
};

class World {
  public:
    explicit World(scene::Scene &scene);
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    // --- the collision table (bbblitz3d.cpp:262-270, world.cpp:62-80) -------------------------------------------
    void ClearCollisions();
    // The first rule for a pair of types stays (world.cpp:66-69). False if the call was refused (unsupported method or
    // response, type out of 0..999, table full).
    bool Collisions(int srcType, int dstType, int method, int response);

    // --- UpdateWorld (bbblitz3d.cpp:275-285, world.cpp:349-378) ----------------------------------------------------
    // The collision pass over every enabled entity in enumeration order; `elapsed` only scales the velocity.
    void UpdateWorld(float elapsed = 1.0f);

    // --- the results of the last UpdateWorld that touched an entity (bbblitz3d.cpp:1734-1790); index is 1-based ----
    int CountCollisions(scene::EntityId e) const;
    float CollisionX(scene::EntityId e, int index) const;
    float CollisionY(scene::EntityId e, int index) const;
    float CollisionZ(scene::EntityId e, int index) const;
    float CollisionNX(scene::EntityId e, int index) const;
    float CollisionNY(scene::EntityId e, int index) const;
    float CollisionNZ(scene::EntityId e, int index) const;
    float CollisionTime(scene::EntityId e, int index) const;
    scene::EntityId CollisionEntity(scene::EntityId e, int index) const;
    // The first collision whose partner has collision type `type`, else kNoEntity.
    scene::EntityId EntityCollided(scene::EntityId e, int type) const;

    // D-197 (the saved run): gives `e` the collision list an UpdateWorld left it with, of which only the y of each contact is
    // kept (the one thing the game reads, game.bb:1222-1225). For the first tick after a load. Not a Blitz command.
    void RestoreContacts(scene::EntityId e, const float *y, int count);

    // --- picks (bbblitz3d.cpp:955-1065, world.cpp:121-139) ----------------------------------------------------------
    // The floor window (D-136) hides the floors far from the player with HideEntity, which takes them out of every
    // sweep. The original has no window: its picks and line-of-sight tests see all floors. SetPickWhenHidden(e, true)
    // tells LinePick and EntityVisible to test the entity even while it is hidden (box test first, then the narrow
    // phase), at its place in the creation order, so the result is the one a scan over every floor gives (D-139
    // item 6, step 4.1b). Sweeps (UpdateWorld) are not affected and keep the window. The mark is for a top-level floor
    // that the window hides, not for anything the game hides itself; clear it before FreeEntity.
    void SetPickWhenHidden(scene::EntityId e, bool on);
    bool PickWhenHidden(scene::EntityId e) const;
    // The nearest entity with a pick mode that the segment (x, y, z) + (dx, dy, dz) hits with a sphere of `radius`, or
    // kNoEntity. Like Blitz, a miss leaves PickedX/Y/Z and the normal at their earlier values.
    scene::EntityId LinePick(float x, float y, float z, float dx, float dy, float dz, float radius = 0);
    float PickedX() const { return picked_.coords.x; }
    float PickedY() const { return picked_.coords.y; }
    float PickedZ() const { return picked_.coords.z; }
    float PickedNX() const { return picked_.collision.normal.x; }
    float PickedNY() const { return picked_.collision.normal.y; }
    float PickedNZ() const { return picked_.collision.normal.z; }
    float PickedTime() const { return picked_.collision.time; }
    scene::EntityId PickedEntity() const { return picked_.with; }
    std::int32_t PickedSurface() const { return picked_.collision.surface; }
    std::uint32_t PickedTriangle() const { return picked_.collision.index; }

    // --- visibility (bbblitz3d.cpp:1003-1023, world.cpp:99-119)
    // -------------------------------------------------------- True if no enabled entity with a pick mode and the
    // obscurer flag (other than the two) lies between the two entities' positions.
    bool EntityVisible(scene::EntityId src, scene::EntityId dest);
    // True if the entity (its rest-pose box for a mesh, else its position) is not outside the frustum of the camera as
    // it is drawn, 16:9 (DEVIATION(D-182, OB-012); the original's is 4:3).
    bool EntityInView(scene::EntityId e, scene::EntityId camera);

    // The counters since the last call; resets them.
    Stats TakeStats();
    const Stats &PeekStats() const { return stats_; }
    // How many collision records the last update used (of kMaxRecords), for the HUD.
    int RecordsUsed() const { return recordCount_; }

  private:
    struct Rule {
        int src, dst, method, response;
    };
    struct Record {
        scene::EntityId with = scene::kNoEntity;
        core::b3d::Vec3 coords;
        Collision collision;
        std::int32_t next = -1;
    };
    // The world box of a mesh entity's collision geometry for one transform (the broad phase's cache; it is only a
    // function of (transform, collider), so a stale slot is detected, never trusted).
    struct BoxCache {
        core::b3d::Transform key;
        const MeshCollider *collider = nullptr;
        core::b3d::Box box;
        bool aligned = false;
        bool valid = false;
    };
    struct Picked {
        scene::EntityId with = scene::kNoEntity;
        core::b3d::Vec3 coords;
        Collision collision;
    };

    void Collide(scene::EntityId src);
    // The entities a pick tests, in creation order, written to enabled_: the enabled ones and the marked hidden ones
    // (a parent that is hidden and not marked takes its subtree with it, as in enumEnabled). Returns how many.
    int EnumPickable();
    bool HitTest(const core::b3d::Line &line, float radius, scene::EntityId obj, const core::b3d::Transform &tf,
                 int method, Collision &curr);
    const BoxCache &CacheFor(scene::EntityId obj, const core::b3d::Transform &tf, const MeshCollider *collider);
    // The broad phase: false only if Blitz's own first test, MeshCollider::collide's root box test, would also fail.
    bool BroadAccepts(scene::EntityId obj, const core::b3d::Transform &tf, const MeshCollider *collider,
                      const core::b3d::Box &sweepBox, float yScale);
    void Collided(scene::EntityId src, scene::EntityId dest, const core::b3d::Line &line, const Collision &coll,
                  float yScale);
    int AllocRecord(scene::EntityId with, const core::b3d::Vec3 &coords, const Collision &coll);
    void AddRecord(scene::EntityId owner, int record);
    const Record *RecordAt(scene::EntityId e, int index) const;

    scene::Scene &scene_;
    Rule rules_[kMaxRules];
    int ruleCount_ = 0;
    Record records_[kMaxRecords];
    int recordCount_ = 0;
    std::uint32_t epoch_ = 1; // bumped by every UpdateWorld; a collision list of an older epoch is empty
    scene::EntityId enabled_[scene::kMaxEntities];
    scene::EntityId all_[scene::kMaxEntities]; // EnumPickable's scratch: every entity
    bool pickWhenHidden_[scene::kMaxEntities] = {};
    bool pickable_[scene::kMaxEntities] = {}; // EnumPickable's scratch: this entity and all its parents are tested
    scene::EntityId
        byType_[scene::kMaxEntities]; // enabled entities with a collision type, grouped by type, creation order
    int typeStart_[kMaxCollisionTypes + 1];
    BoxCache cache_[scene::kMaxEntities];
    Picked picked_;
    Stats stats_;
};

} // namespace collision
