#include "engine/collision/world.h"

#include "engine/scene/camera.h"
#include "engine/scene/frustum.h"

#include <chrono>
#include <cmath>
#include <cstring>

namespace collision {

using core::b3d::Box;
using core::b3d::kEpsilon;
using core::b3d::Line;
using core::b3d::Plane;
using core::b3d::Transform;
using core::b3d::Vec3;
using scene::EntityId;
using scene::kNoEntity;
using scene::ObjectData;

namespace {

// geom.h:78-80 Vector::operator==: every axis within EPSILON (not bit equality).
bool ApproxEqual(const Vec3 &a, const Vec3 &b) {
    return std::fabs(a.x - b.x) <= kEpsilon && std::fabs(a.y - b.y) <= kEpsilon && std::fabs(a.z - b.z) <= kEpsilon;
}

// A matrix whose three columns each point along one world axis, up to a sliver (the identity, the half turn of an odd
// floor whose sinf(pi) is 8.7e-8, scales, mirrors). A box through such a matrix is a box again, so a box test in world
// space and Blitz's local-space test of the same boxes agree to rounding.
bool AxisAligned(const core::b3d::Matrix &m) {
    for (int c = 0; c < 3; ++c) {
        const Vec3 &v = m[c];
        const float ax = std::fabs(v.x), ay = std::fabs(v.y), az = std::fabs(v.z);
        const float big = ax > ay ? (ax > az ? ax : az) : (ay > az ? ay : az);
        const float energy = ax * ax + ay * ay + az * az;
        if (!(big * big >= energy * (1.0f - 1e-8f))) { // off-axis part below 1e-4 of the column; false for NaN
            return false;
        }
    }
    return true;
}

} // namespace

World::World(scene::Scene &scene) : scene_(scene) {
    for (int k = 0; k <= kMaxCollisionTypes; ++k) {
        typeStart_[k] = 0;
    }
}

// --- the table ----------------------------------------------------------------------------------------------------

void World::ClearCollisions() {
    ruleCount_ = 0;
}

bool World::Collisions(int srcType, int dstType, int method, int response) {
    if (srcType < 0 || srcType >= kMaxCollisionTypes || dstType < 0 || dstType >= kMaxCollisionTypes) {
        ++stats_.rejectedRules;
        return false;
    }
    // Only what the game reaches is ported (world.h): sphere and polygon, slide and slide-in-xz.
    if ((method != kMethodSphere && method != kMethodPolygon) ||
        (response != kResponseSlide && response != kResponseSlideXZ)) {
        ++stats_.rejectedRules;
        return false;
    }
    for (int k = 0; k < ruleCount_; ++k) { // world.cpp:66-69: the first rule of a pair of types stays
        if (rules_[k].src == srcType && rules_[k].dst == dstType) {
            return true;
        }
    }
    if (ruleCount_ >= kMaxRules) {
        ++stats_.rejectedRules;
        return false;
    }
    rules_[ruleCount_++] = Rule{srcType, dstType, method, response};
    return true;
}

// --- the broad phase ----------------------------------------------------------------------------------------------

const World::BoxCache &World::CacheFor(EntityId obj, const Transform &tf, const MeshCollider *collider) {
    BoxCache &c = cache_[obj];
    if (!c.valid || c.collider != collider || std::memcmp(&c.key, &tf, sizeof(Transform)) != 0) {
        c.key = tf;
        c.collider = collider;
        c.box = tf * collider->TreeBox(); // the eight corners of the root box, geom.h:425-428
        c.aligned = AxisAligned(tf.m);
        c.valid = true;
    }
    return c;
}

// THE BROAD PHASE (D-139). MeshCollider::collide (meshcollider.cpp:66-77) starts with `line_box.overlaps(node->box)`
// for the root: the sweep box (the segment's box widened by the radius, taken into the mesh's local space as the box of
// its eight transformed corners) against the box of all the mesh's triangles; when that fails it returns false and
// changes nothing. This function rejects a mesh only when that test would fail too, so skipping it cannot change a
// result:
//  - a mesh with no triangles has an empty root box, which nothing overlaps (geom.h:381-386);
//  - when the mesh's matrix keeps boxes boxes (AxisAligned) the local test is the same two boxes as the world test
//  below up
//    to the rounding of the transform, at most about 2e-4 for coordinates below 512 (float spacing 3e-5 at 420, a few
//    roundings). The world test widens the sweep by kBroadMargin = 0.05 first, so a sweep box that the local test
//    accepts is never rejected here;
//  - any other matrix: the local box is larger than the real sweep, no world test is as loose, so the mesh is always
//  sent on
//    (the floors of the game are all axis aligned: a half turn or none).
// What is left is the narrow phase exactly as Blitz runs it, over the survivors in their original order, so every tie
// of hit times resolves as in Blitz.
bool World::BroadAccepts(EntityId obj, const Transform &tf, const MeshCollider *collider, const Box &sweepBox,
                         float yScale) {
    if (collider->TreeBox().empty()) {
        return false;
    }
    const BoxCache &c = CacheFor(obj, tf, collider);
    if (!c.aligned) {
        return true;
    }
    // The sweep is in the y-scaled world (world.cpp:131-146), so scale the mesh box in y too (yScale > 0 keeps a <= b).
    Box w = c.box;
    if (yScale != 1) {
        w.a.y *= yScale;
        w.b.y *= yScale;
    }
    return sweepBox.overlaps(w);
}

// --- hit test (world.cpp:82-97)
// -----------------------------------------------------------------------------------------

bool World::HitTest(const Line &line, float radius, EntityId obj, const Transform &tf, int method, Collision &curr) {
    const ObjectData *od = scene_.Object(obj);
    switch (method) {
    case kMethodSphere:
        return curr.SphereCollide(line, radius, tf.v, od->radii.x);
    case kMethodPolygon: {
        const MeshCollider *collider = od->geometry.collider;
        if (collider == nullptr) {
            return false; // Object::collide of a pivot, a sprite, a camera (object.h:49)
        }
        QueryStats q;
        const bool hit = collider->Collide(line, radius, tf, curr, q);
        ++stats_.meshQueries;
        stats_.leafTriangles += q.leafTriangles;
        stats_.trianglesTested += q.trianglesTested;
        return hit;
    }
    default:
        return false; // method 3 (box) is not ported
    }
}

// --- UpdateWorld (world.cpp:349-378)
// ----------------------------------------------------------------------------------------

int World::AllocRecord(EntityId with, const Vec3 &coords, const Collision &coll) {
    if (recordCount_ >= kMaxRecords) {
        ++stats_.recordOverflow;
        return -1;
    }
    Record &r = records_[recordCount_];
    r.with = with;
    r.coords = coords;
    r.collision = coll;
    r.next = -1;
    return recordCount_++;
}

void World::AddRecord(EntityId owner, int record) {
    ObjectData *o = scene_.Object(owner);
    if (record < 0 || o == nullptr) {
        return;
    }
    if (o->collEpoch != epoch_) { // a list of an older update: it is gone (Blitz's pointers would dangle)
        o->collFirst = o->collLast = -1;
        o->collCount = 0;
        o->collEpoch = epoch_;
    }
    if (o->collLast >= 0) {
        records_[o->collLast].next = record;
    } else {
        o->collFirst = record;
    }
    o->collLast = record;
    ++o->collCount;
}

// world.cpp:41-51
void World::Collided(EntityId src, EntityId dest, const Line &line, const Collision &coll, float yScale) {
    const Vec3 coords = line * coll.time - coll.normal * scene_.Object(src)->radii.x;
    ++stats_.collisions;

    int c = AllocRecord(dest, coords, coll);
    if (c >= 0) {
        records_[c].coords.y *= yScale;
    }
    AddRecord(src, c);

    c = AllocRecord(src, coords, coll);
    if (c >= 0) {
        records_[c].coords.y *= yScale;
    }
    AddRecord(dest, c);
}

void World::UpdateWorld(float elapsed) {
    ++stats_.updates;
    ++epoch_; // world.cpp:353-355: the records of the last update go back to the pool
    recordCount_ = 0;

    const int n = scene_.EnumEnabled(enabled_, scene::kMaxEntities);

    // world.cpp:359-364: the enabled entities with a collision type, per type, in enumeration order (a stable counting
    // sort).
    int counts[kMaxCollisionTypes + 1] = {};
    for (int i = 0; i < n; ++i) {
        const int type = scene_.Object(enabled_[i])->collisionType;
        if (type > 0) {
            ++counts[type];
        }
    }
    int total = 0;
    for (int t = 0; t < kMaxCollisionTypes; ++t) {
        typeStart_[t] = total;
        total += counts[t];
        counts[t] = typeStart_[t]; // now the next free slot of the type
    }
    typeStart_[kMaxCollisionTypes] = total;
    for (int i = 0; i < n; ++i) {
        const int type = scene_.Object(enabled_[i])->collisionType;
        if (type > 0) {
            byType_[counts[type]++] = enabled_[i];
        }
    }

    // world.cpp:366-375
    for (int i = 0; i < n; ++i) {
        const EntityId id = enabled_[i];
        ObjectData &o = *scene_.Object(id);

        // beginUpdate (object.cpp:66-70): the collision list is cleared, then Object::animate (the animator: M4
        // step 4.2).
        o.collFirst = o.collLast = -1;
        o.collCount = 0;
        o.collEpoch = epoch_;

        if (o.collisionType) {
            Collide(id);
        }

        // endUpdate (object.cpp:80-83)
        const Transform &w = scene_.WorldTransform(id);
        o.velocity = (w.v - o.prevTform.v) / elapsed;
        o.prevTform = w;
    }
}

// world.cpp:145-282, the "NEW VERSION" (the commented OLD VERSION at 284-347 is not run).
void World::Collide(EntityId srcId) {
    ObjectData &src = *scene_.Object(srcId);

    Vec3 dv = scene_.WorldTransform(srcId).v;
    Vec3 sv = src.prevTform.v;

    if (ApproxEqual(sv, dv)) {
        if (dv.x != sv.x || dv.y != sv.y || dv.z != sv.z) {
            scene_.PositionEntity(srcId, sv.x, sv.y, sv.z, true); // src->setWorldPosition( sv )
        }
        return;
    }

    // world.cpp:150: the rules of this source type. A mover with none (floors, doors, buttons ...) would break out of
    // the loop at its first pass with nothing changed, so it is not run.
    bool hasRule = false;
    for (int k = 0; k < ruleCount_; ++k) {
        if (rules_[k].src == src.collisionType) {
            hasRule = true;
            break;
        }
    }
    if (!hasRule) {
        return;
    }
    ++stats_.sweeps;

    const Vec3 panic = sv;

    Transform yTform; // world.cpp:131: `static Transform y_tform`, identity but for m.j.y
    const Vec3 radii = src.radii;

    const float radius = radii.x;
    float yScale, invYScale;
    yScale = invYScale = yTform.m.j.y = 1;

    if (radii.x != radii.y) {
        yScale = yTform.m.j.y = radius / radii.y;
        invYScale = 1 / yScale;
        sv.y *= yScale;
        dv.y *= yScale;
    }

    int nHit = 0;
    Plane planes[2];
    Line collLine(sv, dv - sv);
    const Vec3 dir = collLine.d;

    float td = collLine.d.length();
    float tdXz = Vec3(collLine.d.x, 0, collLine.d.z).length();

    int hits = 0;
    for (;;) {
        ++stats_.passes;

        Collision coll;
        EntityId collObj = kNoEntity;
        const Rule *collInfo = nullptr;

        // The sweep box of this pass (the line moves after every hit), widened by the radius and the broad phase
        // margin.
        Box sweepBox(collLine);
        sweepBox.expand(radius + kBroadMargin);

        for (int r = 0; r < ruleCount_; ++r) {
            const Rule &rule = rules_[r];
            if (rule.src != src.collisionType) {
                continue;
            }
            const int first = rule.dst > 0 ? typeStart_[rule.dst] : 0;
            const int last = rule.dst > 0 ? typeStart_[rule.dst + 1] : 0;
            for (int k = first; k < last; ++k) {
                const EntityId dst = byType_[k];
                if (dst == srcId) {
                    continue;
                }
                const ObjectData &dod = *scene_.Object(dst);
                const Transform &dstTform = dod.prevTform; // the OLD transform of the destination (world.cpp:171)

                if (rule.method == kMethodPolygon) {
                    const MeshCollider *collider = dod.geometry.collider;
                    if (collider == nullptr) {
                        continue; // Object::collide returns false
                    }
                    if (!BroadAccepts(dst, yScale == 1 ? dstTform : yTform * dstTform, collider, sweepBox, 1.0f)) {
                        ++stats_.broadRejected;
                        continue;
                    }
                }
                ++stats_.candidates;

                bool hit;
                if (yScale == 1) {
                    hit = HitTest(collLine, radius, dst, dstTform, rule.method, coll);
                } else {
                    hit = HitTest(collLine, radius, dst, yTform * dstTform, rule.method, coll);
                }
                if (hit) {
                    collObj = dst;
                    collInfo = &rule;
                }
            }
        }
        if (collObj == kNoEntity) {
            break;
        }

        // register collision
        if (++hits == kMaxHits) {
            break;
        }

        Collided(srcId, collObj, collLine, coll, invYScale);

        Plane collPlane(collLine * coll.time, coll.normal);

        collPlane.d -= kCollisionEpsilon;
        coll.time = -collPlane.distance(collLine.o) / collPlane.n.dot(collLine.d); // t_intersect

        if (coll.time > 0) { // update source position - ONLY IF AHEAD!
            sv = collLine * coll.time;
            td *= 1 - coll.time;
            tdXz *= 1 - coll.time;
        }

        // (response 1, stop, is not ported)

        // find nearest point on plane to dest
        const Vec3 nv = collPlane.nearest(dv);

        if (nHit == 0) {
            dv = nv;
        } else if (nHit == 1) {
            if (planes[0].distance(nv) >= 0) {
                dv = nv;
                nHit = 0;
            } else if (std::fabs(planes[0].n.dot(collPlane.n)) < 1 - kEpsilon) {
                dv = collPlane.intersect(planes[0]).nearest(dv);
            } else {
                // SQUISHED!
                hits = kMaxHits;
                break;
            }
        } else if (planes[0].distance(nv) >= 0 && planes[1].distance(nv) >= 0) {
            dv = nv;
            nHit = 0;
        } else {
            dv = sv;
            break;
        }

        Vec3 dd(dv - sv);

        // going behind initial direction? really necessary?
        if (dd.dot(dir) <= 0) {
            dv = sv;
            break;
        }

        if (collInfo->response == kResponseSlide) {
            const float d = dd.length();
            if (d <= kEpsilon) {
                dv = sv;
                break;
            }
            if (d > td) {
                dd *= td / d;
            }
        } else if (collInfo->response == kResponseSlideXZ) {
            const float d = Vec3(dd.x, 0, dd.z).length();
            if (d <= kEpsilon) {
                dv = sv;
                break;
            }
            if (d > tdXz) {
                dd *= tdXz / d;
            }
        }

        collLine.o = sv;
        collLine.d = dd;
        dv = sv + dd;
        planes[nHit++] = collPlane;
    }

    if (hits) {
        if (hits < kMaxHits) {
            dv.y *= invYScale;
            scene_.PositionEntity(srcId, dv.x, dv.y, dv.z, true);
        } else {
            ++stats_.hitLimit;
            scene_.PositionEntity(srcId, panic.x, panic.y, panic.z, true);
        }
    }
}

// --- results
// ----------------------------------------------------------------------------------------------------------------

const World::Record *World::RecordAt(EntityId e, int index) const {
    const ObjectData *o = scene_.Object(e);
    if (o == nullptr || o->collEpoch != epoch_ || index < 1 || index > o->collCount) {
        return nullptr;
    }
    int r = o->collFirst;
    for (int k = 1; k < index && r >= 0; ++k) {
        r = records_[r].next;
    }
    return r >= 0 ? &records_[r] : nullptr;
}

void World::RestoreContacts(EntityId e, const float *y, int count) {
    scene::ObjectData *o = scene_.Object(e);
    if (o == nullptr) {
        return;
    }
    ++epoch_;
    recordCount_ = 0;
    o->collFirst = o->collLast = -1;
    o->collCount = 0;
    o->collEpoch = epoch_;
    for (int i = 0; i < count; ++i) {
        AddRecord(e, AllocRecord(scene::kNoEntity, Vec3(0, y[i], 0), Collision{}));
    }
}

int World::CountCollisions(EntityId e) const {
    const ObjectData *o = scene_.Object(e);
    return o != nullptr && o->collEpoch == epoch_ ? o->collCount : 0;
}

float World::CollisionX(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->coords.x : 0.0f;
}
float World::CollisionY(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->coords.y : 0.0f;
}
float World::CollisionZ(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->coords.z : 0.0f;
}
float World::CollisionNX(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->collision.normal.x : 0.0f;
}
float World::CollisionNY(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->collision.normal.y : 0.0f;
}
float World::CollisionNZ(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->collision.normal.z : 0.0f;
}
float World::CollisionTime(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->collision.time : 0.0f;
}
EntityId World::CollisionEntity(EntityId e, int index) const {
    const Record *r = RecordAt(e, index);
    return r != nullptr ? r->with : kNoEntity;
}

// bbblitz3d.cpp:1734-1743
EntityId World::EntityCollided(EntityId e, int type) const {
    const int count = CountCollisions(e);
    for (int i = 1; i <= count; ++i) {
        const Record *r = RecordAt(e, i);
        if (r != nullptr && scene_.GetEntityType(r->with) == type) {
            return r->with;
        }
    }
    return kNoEntity;
}

// --- picks and visibility
// --------------------------------------------------------------------------------------------------

void World::SetPickWhenHidden(EntityId e, bool on) {
    if (e >= 0 && e < scene::kMaxEntities) {
        pickWhenHidden_[e] = on;
    }
}

bool World::PickWhenHidden(EntityId e) const {
    return e >= 0 && e < scene::kMaxEntities && pickWhenHidden_[e];
}

// The list of picks and visibility tests: enumEnabled's order (every entity, a parent before its children, orphans in
// creation order) with the entities that are hidden but marked counted as enabled. Without marks it is exactly
// Scene::EnumEnabled, so a scene with no marked entity behaves as before. D-139 item 6, step 4.1b.
int World::EnumPickable() {
    const int n = scene_.EnumAll(all_, scene::kMaxEntities);
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const EntityId id = all_[i];
        const EntityId parent = scene_.GetParent(id);
        const bool ok = (scene_.Enabled(id) || pickWhenHidden_[id]) && (parent == kNoEntity || pickable_[parent]);
        pickable_[id] = ok; // the parent came earlier in the list, so its flag is of this walk
        if (ok) {
            enabled_[count++] = id;
        }
    }
    return count;
}

namespace {
// Adds the microseconds of its scope to a counter (the picks of one tick, logged when the tick is slow).
struct PickTimer {
    explicit PickTimer(std::uint32_t &sink) : sink_(sink), start_(std::chrono::steady_clock::now()) {}
    ~PickTimer() {
        sink_ += static_cast<std::uint32_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start_).count());
    }
    std::uint32_t &sink_;
    std::chrono::steady_clock::time_point start_;
};
} // namespace

// bbblitz3d.cpp:955-959 (doPick) and world.cpp:121-139 (traceRay)
EntityId World::LinePick(float x, float y, float z, float dx, float dy, float dz, float radius) {
    ++stats_.picks;
    const PickTimer timer(stats_.pickMicros);
    picked_.collision.time = 1;
    const Line line(Vec3(x, y, z), Vec3(dx, dy, dz));

    Box sweepBox(line);
    sweepBox.expand(radius + kBroadMargin);

    const int n = EnumPickable();
    EntityId collObj = kNoEntity;
    for (int i = 0; i < n; ++i) {
        const EntityId id = enabled_[i];
        const ObjectData &od = *scene_.Object(id);
        if (!od.pickGeometry) {
            continue;
        }
        if (od.pickGeometry != kMethodPolygon && od.pickGeometry != kMethodSphere) {
            ++stats_.unsupportedPicks;
            continue;
        }
        const Transform &tf = scene_.WorldTransform(id); // the CURRENT transform (world.cpp:129), not the old one
        if (od.pickGeometry == kMethodPolygon) {
            if (od.geometry.collider == nullptr) {
                continue;
            }
            ++stats_.pickBoxTests;
            if (!scene_.Enabled(id)) {
                ++stats_.pickHiddenBoxTests;
            }
            if (!BroadAccepts(id, tf, od.geometry.collider, sweepBox, 1.0f)) {
                continue;
            }
            ++stats_.pickCandidates;
        }
        if (HitTest(line, radius, id, tf, od.pickGeometry, picked_.collision)) {
            collObj = id;
        }
    }
    picked_.with = collObj;
    if (collObj != kNoEntity) {
        picked_.coords = line * picked_.collision.time - picked_.collision.normal * radius;
    }
    return collObj;
}

// world.cpp:99-119
bool World::EntityVisible(EntityId src, EntityId dest) {
    ++stats_.visibilityTests;
    const PickTimer timer(stats_.pickMicros);
    if (!scene_.Alive(src) || !scene_.Alive(dest)) {
        return false;
    }
    const int n = EnumPickable();

    Collision curr;
    const Vec3 sp = scene_.WorldTransform(src).v;
    const Vec3 dp = scene_.WorldTransform(dest).v;
    const Line line(sp, dp - sp);

    Box sweepBox(line);
    sweepBox.expand(kBroadMargin);

    for (int i = 0; i < n; ++i) {
        const EntityId id = enabled_[i];
        if (id == src || id == dest) {
            continue;
        }
        const ObjectData &od = *scene_.Object(id);
        if (!od.pickGeometry || !od.obscurer) {
            continue;
        }
        if (od.pickGeometry != kMethodPolygon && od.pickGeometry != kMethodSphere) {
            ++stats_.unsupportedPicks;
            continue;
        }
        const Transform &tf = scene_.WorldTransform(id);
        if (od.pickGeometry == kMethodPolygon) {
            if (od.geometry.collider == nullptr) {
                continue;
            }
            ++stats_.pickBoxTests;
            if (!scene_.Enabled(id)) {
                ++stats_.pickHiddenBoxTests;
            }
            if (!BroadAccepts(id, tf, od.geometry.collider, sweepBox, 1.0f)) {
                continue;
            }
            ++stats_.pickCandidates;
        }
        if (HitTest(line, 0, id, tf, od.pickGeometry, curr)) {
            return false;
        }
    }
    return true;
}

// bbblitz3d.cpp:1009-1023
bool World::EntityInView(EntityId e, EntityId camera) {
    ++stats_.inViewTests;
    const scene::CameraSettings *cs = scene_.Camera(camera);
    const ObjectData *od = scene_.Object(e);
    if (cs == nullptr || od == nullptr) {
        return false;
    }
    const Transform cam = scene_.WorldTransform(camera);
    const Transform ent = scene_.WorldTransform(e);
    // DEVIATION(D-182, OB-012): the original tests its own view; here it is the 16:9 picture the player sees (D-117 had
    // kept the 4:3 frustum of 800 x 600 for the logic). Same zoom, range and rest-pose box (D-139).
    const scene::Frustum frustum = scene::RenderFrustum(*cs);
    const Transform inv = cam.inverse();
    if (scene_.IsMeshModel(e)) {
        if (od->geometry.hasRestBox) {
            const Box &b = od->geometry.restBox;
            const Transform t = inv * ent; // -c->getWorldTform() * e->getWorldTform()
            Vec3 p[8];
            for (int k = 0; k < 8; ++k) {
                p[k] = t * b.corner(k);
            }
            return frustum.cull(p, 8);
        }
        ++stats_.inViewNoBox;
    }
    const Vec3 p[1] = {inv * ent.v}; // -c->getWorldTform() * e->getWorldPosition()
    return frustum.cull(p, 1);
}

Stats World::TakeStats() {
    const Stats s = stats_;
    stats_ = Stats();
    return s;
}

} // namespace collision
