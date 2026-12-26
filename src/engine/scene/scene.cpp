#include "engine/scene/scene.h"

#include "engine/assets/texture_entry.h"

#include <chrono>
#include <cstring>

namespace scene {

using core::b3d::kColorToFloat;
using core::b3d::kDegToRad;
using core::b3d::kRadToDeg;
using core::b3d::Matrix;
using core::b3d::Quat;
using core::b3d::Transform;
using core::b3d::Vec3;

namespace {
constexpr int kInvalidLocalTform = 1; // entity.cpp:9-12
constexpr int kInvalidWorldTform = 2;
} // namespace

Scene::Scene() = default;

// --- pool, lists ------------------------------------------------------------------------------------------

Scene::Entity *Scene::Get(EntityId e) {
    return (e >= 0 && e < kMaxEntities && entities_[e].kind != Kind::Free) ? &entities_[e] : nullptr;
}
const Scene::Entity *Scene::Get(EntityId e) const {
    return (e >= 0 && e < kMaxEntities && entities_[e].kind != Kind::Free) ? &entities_[e] : nullptr;
}
bool Scene::Alive(EntityId e) const {
    return Get(e) != nullptr;
}

// entity.cpp:26-37
void Scene::Insert(EntityId id) {
    Entity &e = entities_[id];
    e.succ = kNoEntity;
    if (e.parent != kNoEntity) {
        Entity &p = entities_[e.parent];
        e.pred = p.lastChild;
        if (e.pred != kNoEntity) {
            entities_[e.pred].succ = id;
        } else {
            p.firstChild = id;
        }
        p.lastChild = id;
    } else {
        e.pred = lastOrphan_;
        if (e.pred != kNoEntity) {
            entities_[e.pred].succ = id;
        } else {
            firstOrphan_ = id;
        }
        lastOrphan_ = id;
    }
}

// entity.cpp:14-24
void Scene::Remove(EntityId id) {
    Entity &e = entities_[id];
    if (e.parent != kNoEntity) {
        Entity &p = entities_[e.parent];
        if (p.firstChild == id) {
            p.firstChild = e.succ;
        }
        if (p.lastChild == id) {
            p.lastChild = e.pred;
        }
    } else {
        if (firstOrphan_ == id) {
            firstOrphan_ = e.succ;
        }
        if (lastOrphan_ == id) {
            lastOrphan_ = e.pred;
        }
    }
    if (e.succ != kNoEntity) {
        entities_[e.succ].pred = e.pred;
    }
    if (e.pred != kNoEntity) {
        entities_[e.pred].succ = e.succ;
    }
}

// entity.cpp:95-105
void Scene::SetParent(EntityId id, EntityId p) {
    Entity &e = entities_[id];
    if (e.parent == p) {
        return;
    }
    Remove(id);
    e.parent = p;
    Insert(id);
    InvalidateWorld(id);
}

EntityId Scene::Allocate(Kind kind, EntityId parent) {
    EntityId slot = kNoEntity;
    for (EntityId i = 0; i < kMaxEntities; ++i) {
        if (entities_[i].kind == Kind::Free) {
            slot = i;
            break;
        }
    }
    if (slot == kNoEntity) {
        return kNoEntity; // pool full: the caller gets "no entity", every command ignores it
    }
    entities_[slot] = Entity{};
    entities_[slot].kind = kind;
    ++used_;
    if (kind == Kind::Camera) {
        ++cameras_;
    }
    Insert(slot); // Entity::Entity() inserts it as an orphan (entity.cpp:39-45)
    if (parent != kNoEntity && Get(parent) != nullptr) {
        SetParent(slot, parent); // insertEntity (bbblitz3d.cpp:191-195)
    }
    return slot;
}

EntityId Scene::CreatePivot(EntityId parent) {
    return Allocate(Kind::Pivot, parent);
}

EntityId Scene::CreateSprite(EntityId parent) {
    const EntityId e = Allocate(Kind::Sprite, parent);
    if (e != kNoEntity) {
        entities_[e].brush.fx = kFxFullbright; // bbblitz3d.cpp:1111
    }
    return e;
}

EntityId Scene::CreateCamera(EntityId parent) {
    return Allocate(Kind::Camera, parent);
}

EntityId Scene::CreateModel(const render::Mesh *mesh, EntityId parent) {
    const EntityId e = Allocate(Kind::Mesh, parent);
    if (e != kNoEntity) {
        entities_[e].mesh = mesh;
    }
    return e;
}

// An animator for a new entity, or -1 if the pool is full.
int Scene::AllocateAnim(const anim::SkinModel *model) {
    for (int i = 0; i < kMaxAnimInstances; ++i) {
        if (!animUsed_[i]) {
            animUsed_[i] = true;
            animPool_[i].Init(model);
            return i;
        }
    }
    return -1;
}

EntityId Scene::LoadAnimMesh(const render::Mesh *mesh, const anim::SkinModel *skin, EntityId parent) {
    int anim = -1;
    if (skin != nullptr) {
        anim = AllocateAnim(skin);
        if (anim < 0) {
            return kNoEntity;
        }
    }
    const EntityId e = CreateModel(mesh, parent);
    if (e == kNoEntity) {
        if (anim >= 0) {
            animUsed_[anim] = false;
        }
        return kNoEntity;
    }
    entities_[e].anim = static_cast<std::int16_t>(anim);
    return e;
}

void Scene::SetAnimTime(EntityId e, float time) {
    const Entity *p = Get(e);
    if (p != nullptr && p->anim >= 0) {
        animPool_[p->anim].SetAnimTime(time);
    }
}

float Scene::AnimTime(EntityId e) const {
    const Entity *p = Get(e);
    return (p != nullptr && p->anim >= 0) ? animPool_[p->anim].AnimTime() : -1.0f;
}

Scene::SkinStats Scene::TakeSkinStats() {
    SkinStats s = skinStats_;
    s.animated = 0;
    for (int i = 0; i < kMaxAnimInstances; ++i) {
        s.animated += animUsed_[i] ? 1 : 0;
    }
    skinStats_ = SkinStats();
    return s;
}

EntityId Scene::CopyRecursive(EntityId src) {
    const Entity s = entities_[src]; // by value: the pool does not move, but Allocate rewrites a slot
    const EntityId copy = Allocate(s.kind, kNoEntity);
    if (copy == kNoEntity) {
        return kNoEntity;
    }
    Entity &c = entities_[copy];
    // Entity::Entity(const Entity &) (entity.cpp:47-55) and the Object, Model, Sprite and Camera copy
    // constructors: everything but the links is copied; both transforms are recomputed.
    const EntityId parent = c.parent, firstChild = c.firstChild, lastChild = c.lastChild, succ = c.succ, pred = c.pred;
    c = s;
    c.parent = parent;
    c.firstChild = firstChild;
    c.lastChild = lastChild;
    c.succ = succ;
    c.pred = pred;
    c.invalid = kInvalidLocalTform | kInvalidWorldTform;
    c.anim = -1;
    if (s.anim >= 0) { // CopyEntity of an animated model: its own animator at the same time (animator.cpp:6-17)
        c.anim =
            static_cast<std::int16_t>(AllocateAnim(animPool_[s.anim].Valid() ? &animPool_[s.anim].Model() : nullptr));
        if (c.anim >= 0) {
            animPool_[c.anim].SetAnimTime(animPool_[s.anim].AnimTime());
        }
    }
    c.renderCulled = false; // a copy starts drawn; the culling layer decides again (M3 step 3.4)
    // Object::Object(const Object &) (object.cpp:11-16): type, radii and pick mode are copied; then reset() takes the
    // copy's own transform (not yet parented) as the old position and forgets collisions and velocity.
    c.object.collFirst = c.object.collLast = -1;
    c.object.collCount = 0;
    c.object.collEpoch = 0;
    c.object.velocity = Vec3();
    c.object.prevTform = WorldTform(copy);
    for (EntityId child = s.firstChild; child != kNoEntity; child = entities_[child].succ) {
        const EntityId childCopy = CopyRecursive(child); // object.cpp:30-33
        if (childCopy != kNoEntity) {
            SetParent(childCopy, copy);
        }
    }
    return copy;
}

EntityId Scene::CopyEntity(EntityId e, EntityId parent) {
    if (Get(e) == nullptr) {
        return kNoEntity;
    }
    const EntityId copy = CopyRecursive(e);
    if (copy != kNoEntity && parent != kNoEntity && Get(parent) != nullptr) {
        SetParent(copy, parent);
    }
    return copy;
}

void Scene::FreeRecursive(EntityId id) {
    while (entities_[id].firstChild != kNoEntity) { // entity.cpp:58
        FreeRecursive(entities_[id].firstChild);
    }
    Remove(id);
    if (entities_[id].kind == Kind::Camera) {
        --cameras_;
    }
    if (entities_[id].anim >= 0) {
        animUsed_[entities_[id].anim] = false;
    }
    entities_[id] = Entity{};
    --used_;
}

void Scene::FreeEntity(EntityId e) {
    if (Get(e) != nullptr) {
        FreeRecursive(e);
    }
}

void Scene::HideEntity(EntityId e) {
    if (Entity *p = Get(e)) {
        p->enabled = false;
        p->visible = false;
    }
}

void Scene::ShowEntity(EntityId e) {
    if (Entity *p = Get(e)) {
        p->visible = true;
        p->enabled = true;
        ResetEntity(e); // bbblitz3d.cpp:1371: e->getObject()->reset()
    }
}

void Scene::SetCanvasText(EntityId e, const draw2d::CanvasText *text) {
    if (Entity *p = Get(e)) {
        if (p->kind == Kind::Mesh) {
            p->canvasText = text;
        }
    }
}

void Scene::SetDepthLayer(EntityId e, const core::DepthLayer &layer) {
    if (Entity *p = Get(e)) {
        if (p->kind == Kind::Mesh) {
            p->depth = layer;
        }
    }
}

void Scene::SetRenderCulled(EntityId e, bool culled) {
    if (Entity *p = Get(e)) {
        p->renderCulled = culled;
    }
}

void Scene::EntityParent(EntityId e, EntityId parent, bool global) {
    Entity *p = Get(e);
    if (p == nullptr || (parent != kNoEntity && Get(parent) == nullptr)) {
        return;
    }
    for (EntityId t = parent; t != kNoEntity; t = entities_[t].parent) { // bbblitz3d.cpp:1378-1384 (debug check)
        if (t == e) {
            return; // an entity cannot be parented to itself or to a descendant
        }
    }
    if (p->parent == parent) { // bbblitz3d.cpp:1387
        return;
    }
    if (global) {
        const Transform t = WorldTform(e);
        SetParent(e, parent);
        SetWorldTform(e, t);
    } else {
        SetParent(e, parent);
    }
}

EntityId Scene::GetParent(EntityId e) const {
    const Entity *p = Get(e);
    return p != nullptr ? p->parent : kNoEntity;
}

// --- transforms (entity.cpp:62-197) ----------------------------------------------------------------------------

void Scene::InvalidateWorld(EntityId id) {
    Entity &e = entities_[id];
    if (e.invalid & kInvalidWorldTform) {
        return;
    }
    e.invalid |= kInvalidWorldTform;
    for (EntityId c = e.firstChild; c != kNoEntity; c = entities_[c].succ) {
        InvalidateWorld(c);
    }
}

void Scene::InvalidateLocal(EntityId id) {
    entities_[id].invalid |= kInvalidLocalTform;
    InvalidateWorld(id);
}

const Transform &Scene::LocalTform(EntityId id) {
    Entity &e = entities_[id];
    if (e.invalid & kInvalidLocalTform) {
        e.localTform.m = Matrix(e.localRot);
        e.localTform.m.i *= e.localScl.x;
        e.localTform.m.j *= e.localScl.y;
        e.localTform.m.k *= e.localScl.z;
        e.localTform.v = e.localPos;
        e.invalid &= ~kInvalidLocalTform;
    }
    return e.localTform;
}

const Transform &Scene::WorldTform(EntityId id) {
    Entity &e = entities_[id];
    if (e.invalid & kInvalidWorldTform) {
        e.worldTform = e.parent != kNoEntity ? WorldTform(e.parent) * LocalTform(id) : LocalTform(id);
        e.invalid &= ~kInvalidWorldTform;
    }
    return e.worldTform;
}

Vec3 Scene::WorldScale(EntityId id) {
    const Entity &e = entities_[id];
    return e.parent != kNoEntity ? WorldScale(e.parent) * e.localScl : e.localScl; // entity.cpp:189-192
}

Quat Scene::WorldRotation(EntityId id) {
    const Entity &e = entities_[id];
    return e.parent != kNoEntity ? WorldRotation(e.parent) * e.localRot : e.localRot; // entity.cpp:194-197
}

void Scene::SetLocalPosition(EntityId id, const Vec3 &v) {
    entities_[id].localPos = v;
    InvalidateLocal(id);
}

void Scene::SetLocalScale(EntityId id, const Vec3 &v) {
    entities_[id].localScl = v;
    InvalidateLocal(id);
}

void Scene::SetLocalRotation(EntityId id, const Quat &q) {
    entities_[id].localRot = q.normalized();
    InvalidateLocal(id);
}

void Scene::SetLocalTform(EntityId id, const Transform &t) {
    Entity &e = entities_[id];
    e.localPos = t.v;
    e.localScl = Vec3(t.m.i.length(), t.m.j.length(), t.m.k.length());
    e.localRot = core::b3d::matrixQuat(t.m);
    InvalidateLocal(id);
}

void Scene::SetWorldPosition(EntityId id, const Vec3 &v) {
    const EntityId p = entities_[id].parent;
    SetLocalPosition(id, p != kNoEntity ? WorldTform(p).inverse() * v : v);
}

void Scene::SetWorldScale(EntityId id, const Vec3 &v) {
    const EntityId p = entities_[id].parent;
    SetLocalScale(id, p != kNoEntity ? v / WorldScale(p) : v);
}

void Scene::SetWorldRotation(EntityId id, const Quat &q) {
    const EntityId p = entities_[id].parent;
    SetLocalRotation(id, p != kNoEntity ? -WorldRotation(p) * q : q);
}

void Scene::SetWorldTform(EntityId id, const Transform &t) {
    const EntityId p = entities_[id].parent;
    SetLocalTform(id, p != kNoEntity ? WorldTform(p).inverse() * t : t);
}

// --- commands (bbblitz3d.cpp:1573-1601, 1809-1853) ---------------------------------------------------------------

void Scene::PositionEntity(EntityId e, float x, float y, float z, bool global) {
    if (Get(e) == nullptr) {
        return;
    }
    if (global) {
        SetWorldPosition(e, Vec3(x, y, z));
    } else {
        SetLocalPosition(e, Vec3(x, y, z));
    }
}

void Scene::MoveEntity(EntityId e, float x, float y, float z) {
    if (Entity *p = Get(e)) {
        SetLocalPosition(e, p->localPos + p->localRot * Vec3(x, y, z));
    }
}

void Scene::TranslateEntity(EntityId e, float x, float y, float z, bool global) {
    Entity *p = Get(e);
    if (p == nullptr) {
        return;
    }
    if (global) {
        SetWorldPosition(e, WorldTform(e).v + Vec3(x, y, z));
    } else {
        SetLocalPosition(e, p->localPos + Vec3(x, y, z));
    }
}

void Scene::TurnEntity(EntityId e, float pitch, float yaw, float roll, bool global) {
    Entity *p = Get(e);
    if (p == nullptr) {
        return;
    }
    const Quat q = core::b3d::rotationQuat(pitch * kDegToRad, yaw * kDegToRad, roll * kDegToRad);
    if (global) {
        SetWorldRotation(e, q * WorldRotation(e));
    } else {
        SetLocalRotation(e, p->localRot * q);
    }
}

void Scene::RotateEntity(EntityId e, float pitch, float yaw, float roll, bool global) {
    if (Get(e) == nullptr) {
        return;
    }
    const Quat q = core::b3d::rotationQuat(pitch * kDegToRad, yaw * kDegToRad, roll * kDegToRad);
    if (global) {
        SetWorldRotation(e, q);
    } else {
        SetLocalRotation(e, q);
    }
}

void Scene::ScaleEntity(EntityId e, float x, float y, float z, bool global) {
    if (Get(e) == nullptr) {
        return;
    }
    if (global) {
        SetWorldScale(e, Vec3(x, y, z));
    } else {
        SetLocalScale(e, Vec3(x, y, z));
    }
}

void Scene::PointEntity(EntityId e, EntityId target, float roll) {
    if (Get(e) == nullptr || Get(target) == nullptr) {
        return;
    }
    const Vec3 v = WorldTform(target).v - WorldTform(e).v;
    SetWorldRotation(e, core::b3d::rotationQuat(v.pitch(), v.yaw(), roll * kDegToRad));
}

float Scene::EntityX(EntityId e, bool global) {
    const Entity *p = Get(e);
    return p == nullptr ? 0.0f : (global ? WorldTform(e).v.x : p->localPos.x);
}
float Scene::EntityY(EntityId e, bool global) {
    const Entity *p = Get(e);
    return p == nullptr ? 0.0f : (global ? WorldTform(e).v.y : p->localPos.y);
}
float Scene::EntityZ(EntityId e, bool global) {
    const Entity *p = Get(e);
    return p == nullptr ? 0.0f : (global ? WorldTform(e).v.z : p->localPos.z);
}
float Scene::EntityPitch(EntityId e, bool global) {
    const Entity *p = Get(e);
    return p == nullptr ? 0.0f : core::b3d::quatPitch(global ? WorldRotation(e) : p->localRot) * kRadToDeg;
}
float Scene::EntityYaw(EntityId e, bool global) {
    const Entity *p = Get(e);
    return p == nullptr ? 0.0f : core::b3d::quatYaw(global ? WorldRotation(e) : p->localRot) * kRadToDeg;
}
float Scene::EntityRoll(EntityId e, bool global) {
    const Entity *p = Get(e);
    return p == nullptr ? 0.0f : core::b3d::quatRoll(global ? WorldRotation(e) : p->localRot) * kRadToDeg;
}

const Transform &Scene::WorldTransform(EntityId e) {
    static const Transform kIdentity;
    return Get(e) != nullptr ? WorldTform(e) : kIdentity;
}

// --- collision attributes (bbblitz3d.cpp:1680-1725, object.cpp:35-52) -----------------------------------------------

void Scene::ResetEntity(EntityId e) {
    Entity *p = Get(e);
    if (p == nullptr) {
        return;
    }
    p->object.collFirst = p->object.collLast = -1; // colls.clear()
    p->object.collCount = 0;
    p->object.velocity = Vec3();
    p->object.prevTform = WorldTform(e);
}

void Scene::EntityType(EntityId e, int type, bool recursive) {
    Entity *p = Get(e);
    if (p == nullptr || type < 0 || type > 999) {
        return;
    }
    p->object.collisionType = type;
    ResetEntity(e);
    if (recursive) {
        for (EntityId c = p->firstChild; c != kNoEntity; c = entities_[c].succ) {
            EntityType(c, type, true); // bbblitz3d.cpp:1686-1691
        }
    }
}

int Scene::GetEntityType(EntityId e) const {
    const Entity *p = Get(e);
    return p != nullptr ? p->object.collisionType : 0;
}

void Scene::EntityRadius(EntityId e, float xRadius, float yRadius) {
    if (Entity *p = Get(e)) {
        p->object.radii = Vec3(xRadius, yRadius ? yRadius : xRadius, xRadius);
    }
}

void Scene::EntityPickMode(EntityId e, int mode, bool obscurer) {
    if (Entity *p = Get(e)) {
        p->object.pickGeometry = mode;
        p->object.obscurer = obscurer;
    }
}

void Scene::SetModelGeometry(EntityId e, const ModelGeometry &geometry) {
    if (Entity *p = Get(e)) {
        p->object.geometry = geometry;
    }
}

ObjectData *Scene::Object(EntityId e) {
    Entity *p = Get(e);
    return p != nullptr ? &p->object : nullptr;
}

const ObjectData *Scene::Object(EntityId e) const {
    const Entity *p = Get(e);
    return p != nullptr ? &p->object : nullptr;
}

bool Scene::IsMeshModel(EntityId e) const {
    const Entity *p = Get(e);
    return p != nullptr && p->kind == Kind::Mesh;
}

bool Scene::Enabled(EntityId e) const {
    const Entity *p = Get(e);
    return p != nullptr && p->enabled;
}

void Scene::EnumEnabledWalk(EntityId id, EntityId *out, int capacity, int &count) const {
    const Entity &e = entities_[id];
    if (!e.enabled) {
        return; // entity.cpp:128: a disabled entity hides its subtree
    }
    if (count < capacity) {
        out[count++] = id; // every entity is an Object in Blitz (entity.cpp:129: getObject())
    }
    for (EntityId c = e.firstChild; c != kNoEntity; c = entities_[c].succ) {
        EnumEnabledWalk(c, out, capacity, count);
    }
}

int Scene::EnumEnabled(EntityId *out, int capacity) const {
    int count = 0;
    for (EntityId e = firstOrphan_; e != kNoEntity; e = entities_[e].succ) {
        EnumEnabledWalk(e, out, capacity, count);
    }
    return count;
}

void Scene::EnumAllWalk(EntityId id, EntityId *out, int capacity, int &count) const {
    const Entity &e = entities_[id];
    if (count < capacity) {
        out[count++] = id;
    }
    for (EntityId c = e.firstChild; c != kNoEntity; c = entities_[c].succ) {
        EnumAllWalk(c, out, capacity, count);
    }
}

int Scene::EnumAll(EntityId *out, int capacity) const {
    int count = 0;
    for (EntityId e = firstOrphan_; e != kNoEntity; e = entities_[e].succ) {
        EnumAllWalk(e, out, capacity, count);
    }
    return count;
}

// --- brush and textures ----------------------------------------------------------------------------------------

void Scene::EntityColor(EntityId e, float r, float g, float b) {
    if (Entity *p = Get(e)) {
        p->brush.color[0] = r * kColorToFloat; // bbblitz3d.cpp:1526
        p->brush.color[1] = g * kColorToFloat;
        p->brush.color[2] = b * kColorToFloat;
    }
}

void Scene::EntityAlpha(EntityId e, float alpha) {
    if (Entity *p = Get(e)) {
        p->brush.alpha = alpha;
    }
}

void Scene::EntityFX(EntityId e, int fx) {
    if (Entity *p = Get(e)) {
        p->brush.fx = fx; // Brush::setFX replaces the bits (brush.cpp:119-122)
    }
}

void Scene::EntityBlend(EntityId e, int blend) {
    if (Entity *p = Get(e)) {
        p->brush.blend = blend;
    }
}

void Scene::EntityOrder(EntityId e, int order) {
    Entity *p = Get(e);
    if (p != nullptr && (p->kind == Kind::Mesh || p->kind == Kind::Sprite || p->kind == Kind::Camera)) {
        p->order = order; // bbblitz3d.cpp:1560-1568: models and cameras only
    }
}

void Scene::EntityTexture(EntityId e, TextureId t, int index) {
    Entity *p = Get(e);
    if (p == nullptr || index < 0 || index >= kBrushTextures || p->kind == Kind::Pivot || p->kind == Kind::Camera) {
        return;
    }
    if (t != kNoTexture && (t < 0 || t >= kMaxTextures || !textures_[t].used)) {
        return;
    }
    p->texture[index] = t;
}

bool Scene::ReadState(EntityId id, EntityState &out) const {
    const Entity *e = Get(id);
    if (e == nullptr) {
        return false;
    }
    out.visible = e->visible;
    out.pos = e->localPos;
    out.scl = e->localScl;
    out.rot = e->localRot;
    for (int k = 0; k < 3; ++k) {
        out.color[k] = e->brush.color[k];
    }
    out.alpha = e->brush.alpha;
    out.blend = e->brush.blend;
    out.fx = e->brush.fx;
    for (int k = 0; k < kBrushTextures; ++k) {
        out.texture[k] = e->texture[k];
    }
    out.collisionType = e->object.collisionType;
    out.radii = e->object.radii;
    out.pickGeometry = e->object.pickGeometry;
    out.obscurer = e->object.obscurer;
    out.prevTform = e->object.prevTform;
    out.velocity = e->object.velocity;
    return true;
}

void Scene::WriteState(EntityId id, const EntityState &in) {
    Entity *e = Get(id);
    if (e == nullptr) {
        return;
    }
    if (in.visible) {
        ShowEntity(id);
    } else {
        HideEntity(id);
    }
    SetLocalPosition(id, in.pos);
    SetLocalScale(id, in.scl);
    SetLocalRotation(id, in.rot);
    e->localRot = in.rot; // the very bits: SetLocalRotation normalises
    for (int k = 0; k < 3; ++k) {
        e->brush.color[k] = in.color[k];
    }
    e->brush.alpha = in.alpha;
    e->brush.blend = in.blend;
    e->brush.fx = in.fx;
    for (int k = 0; k < kBrushTextures; ++k) {
        EntityTexture(id, in.texture[k], k);
    }
    e->object.collisionType = in.collisionType;
    e->object.radii = in.radii;
    e->object.pickGeometry = in.pickGeometry;
    e->object.obscurer = in.obscurer;
    e->object.prevTform = in.prevTform;
    e->object.velocity = in.velocity;
}

TextureId Scene::AddTexture(const render::Texture *gpu, std::uint16_t flags) {
    for (TextureId i = 0; i < kMaxTextures; ++i) {
        if (!textures_[i].used) {
            textures_[i] = TextureObject{};
            textures_[i].used = true;
            textures_[i].gpu = gpu;
            textures_[i].flags = flags;
            return i;
        }
    }
    return kNoTexture;
}

void Scene::ScaleTexture(TextureId t, float u, float v) {
    if (t >= 0 && t < kMaxTextures && textures_[t].used) {
        textures_[t].sx = u;
        textures_[t].sy = v;
        textures_[t].matUsed = true;
    }
}

void Scene::PositionTexture(TextureId t, float u, float v) {
    if (t >= 0 && t < kMaxTextures && textures_[t].used) {
        textures_[t].tx = u;
        textures_[t].ty = v;
        textures_[t].matUsed = true;
    }
}

void Scene::RotateTexture(TextureId t, float angleDegrees) {
    if (t >= 0 && t < kMaxTextures && textures_[t].used) {
        textures_[t].rot = angleDegrees * kDegToRad; // bbRotateTexture converts degrees like the other angle commands
        textures_[t].matUsed = true;
    }
}

void Scene::RefreshTexState(const Entity &e, int slot, TexState &out) const {
    out = TexState{};
    const TextureId t = e.texture[slot];
    if (t < 0 || t >= kMaxTextures || !textures_[t].used) {
        return;
    }
    const TextureObject &o = textures_[t];
    const bool alphaFlag = (o.flags & assets::kTexFlagAlpha) != 0;
    const bool maskFlag = (o.flags & assets::kTexFlagMask) != 0;
    out.gpu = o.gpu;
    out.blend = static_cast<std::uint8_t>(o.blend);
    out.alpha = alphaFlag || maskFlag;        // texture.cpp:81: a mask texture gets the alpha flag too
    out.transparent = out.alpha && !maskFlag; // texture.cpp:50-52
    out.mask = maskFlag;
    out.uv1 = false;
    out.mipmapped = (o.flags & assets::kTexFlagMips) != 0;
    out.hasMatrix = o.matUsed;
    if (o.matUsed) {
        TextureMatrixRows(o.rot, o.sx, o.sy, o.tx, o.ty, out.uvU, out.uvV);
    }
}

// --- sprites ----------------------------------------------------------------------------------------------------

void Scene::ScaleSprite(EntityId e, float x, float y) {
    Entity *p = Get(e);
    if (p != nullptr && p->kind == Kind::Sprite) {
        p->sprite.xscale = x;
        p->sprite.yscale = y;
    }
}
void Scene::RotateSprite(EntityId e, float angleDegrees) {
    Entity *p = Get(e);
    if (p != nullptr && p->kind == Kind::Sprite) {
        p->sprite.rot = angleDegrees * kDegToRad;
    }
}
void Scene::HandleSprite(EntityId e, float x, float y) {
    Entity *p = Get(e);
    if (p != nullptr && p->kind == Kind::Sprite) {
        p->sprite.xhandle = x;
        p->sprite.yhandle = y;
    }
}
void Scene::SpriteViewMode(EntityId e, int mode) {
    Entity *p = Get(e);
    if (p != nullptr && p->kind == Kind::Sprite) {
        p->sprite.viewMode = mode;
    }
}

// --- camera and light ---------------------------------------------------------------------------------------------

const CameraSettings *Scene::Camera(EntityId c) const {
    const Entity *p = Get(c);
    return (p != nullptr && p->kind == Kind::Camera) ? &p->camera : nullptr;
}

#define SCENE_CAMERA(c)                                                                                                \
    Entity *p = Get(c);                                                                                                \
    if (p == nullptr || p->kind != Kind::Camera) {                                                                     \
        return;                                                                                                        \
    }                                                                                                                  \
    CameraSettings &cam = p->camera

void Scene::CameraZoom(EntityId c, float zoom) {
    SCENE_CAMERA(c);
    cam.zoom = zoom;
}
void Scene::CameraRange(EntityId c, float nearRange, float farRange) {
    SCENE_CAMERA(c);
    cam.nearRange = nearRange;
    cam.farRange = farRange;
}
void Scene::CameraClsColor(EntityId c, float r, float g, float b) {
    SCENE_CAMERA(c);
    cam.clsColor[0] = r * kColorToFloat;
    cam.clsColor[1] = g * kColorToFloat;
    cam.clsColor[2] = b * kColorToFloat;
}
void Scene::CameraClsMode(EntityId c, bool color, bool depth) {
    SCENE_CAMERA(c);
    cam.clsColorBuffer = color;
    cam.clsDepthBuffer = depth;
}
void Scene::CameraFogMode(EntityId c, int mode) {
    SCENE_CAMERA(c);
    cam.fogMode = mode == 1 ? FogMode::Linear : FogMode::None; // only FOG_LINEAR enables fog (gxscene.cpp:255)
}
void Scene::CameraFogRange(EntityId c, float nearRange, float farRange) {
    SCENE_CAMERA(c);
    cam.fogNear = nearRange;
    cam.fogFar = farRange;
}
void Scene::CameraFogColor(EntityId c, float r, float g, float b) {
    SCENE_CAMERA(c);
    cam.fogColor[0] = r * kColorToFloat;
    cam.fogColor[1] = g * kColorToFloat;
    cam.fogColor[2] = b * kColorToFloat;
}
#undef SCENE_CAMERA

void Scene::AmbientLight(float r, float g, float b) {
    const Vec3 t(r * kColorToFloat, g * kColorToFloat, b * kColorToFloat); // bbblitz3d.cpp:259
    ambient_ = PackRgb(t.x, t.y, t.z);
}

// --- snapshot -----------------------------------------------------------------------------------------------------

void Scene::PublishWalk(EntityId id, Snapshot &out, std::uint32_t &sequence) {
    const Entity &e = entities_[id];
    if (!e.visible || e.renderCulled) { // entity.cpp:121: a hidden entity hides its children; renderCulled: step 3.4
        return;
    }
    const std::uint32_t mySequence = sequence++;
    if (e.kind == Kind::Mesh || e.kind == Kind::Sprite) {
        if (e.brush.alpha > 0) { // model.cpp:72-82
            if (out.itemCount < kMaxItems) {
                DrawItem &item = out.items[out.itemCount++];
                item.kind = e.kind == Kind::Sprite ? ItemKind::Sprite : ItemKind::Mesh;
                item.order = e.order;
                item.sequence = mySequence;
                item.mesh = e.mesh;
                item.tform = WorldTform(id);
                item.brush = e.brush;
                for (int k = 0; k < kBrushTextures; ++k) {
                    RefreshTexState(e, k, item.brush.tex[k]);
                }
                item.sprite = e.sprite;
                item.canvasText = -1;
                item.skin = -1;
                item.depth = e.depth;
                if (e.anim >= 0 && e.kind == Kind::Mesh && out.skinCount < kMaxSkinned) {
                    // The pose is built here, only for a model that is drawn and only if the time changed since its
                    // last pose (SetAnimTime marks it): the palette stays in the animator, the snapshot gets a copy.
                    anim::AnimInstance &instance = animPool_[e.anim];
                    const auto begin = std::chrono::steady_clock::now();
                    if (instance.Update()) {
                        const auto nanos =
                            static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                           std::chrono::steady_clock::now() - begin)
                                                           .count());
                        ++skinStats_.poses;
                        skinStats_.totalNanos += nanos;
                        publishNanos_ += nanos;
                    }
                    std::memcpy(&out.skins[out.skinCount], &instance.Palette(), sizeof(anim::BonePalette));
                    item.skin = static_cast<std::int16_t>(out.skinCount++);
                }
                if (e.canvasText != nullptr && e.kind == Kind::Mesh) {
                    if (out.canvasTextCount < kMaxCanvasTexts) {
                        out.canvasTexts[out.canvasTextCount] =
                            *e.canvasText; // a copy: the renderer reads the snapshot only
                        item.canvasText = static_cast<std::int16_t>(out.canvasTextCount++);
                    } else {
                        ++out.canvasTextsDropped;
                    }
                }
            } else {
                ++out.itemsDropped;
            }
        }
    } else if (e.kind == Kind::Camera) {
        if (out.cameraCount < kMaxCameras) {
            CameraItem &item = out.cameras[out.cameraCount++];
            item.order = e.order;
            item.sequence = mySequence;
            item.tform = WorldTform(id);
            item.settings = e.camera;
        }
    }
    for (EntityId c = e.firstChild; c != kNoEntity; c = entities_[c].succ) {
        PublishWalk(c, out, sequence);
    }
}

void Scene::Publish(Snapshot &out) {
    out.frame = ++publishCount_;
    out.ambient = ambient_;
    out.blurCreated = blurCreated_;
    out.blurUpdates = blurUpdates_;
    out.blurPower = blurPower_;
    out.blurTexelOffset = blurTexelOffset_;
    out.blurDrops = blurDrops_;
    out.itemCount = 0;
    out.cameraCount = 0;
    out.itemsDropped = 0;
    out.canvasTextCount = 0;
    out.canvasTextsDropped = 0;
    out.skinCount = 0;
    publishNanos_ = 0;
    std::uint32_t sequence = 0;
    for (EntityId e = firstOrphan_; e != kNoEntity; e = entities_[e].succ) {
        PublishWalk(e, out, sequence);
    }
    if (publishNanos_ != 0) {
        ++skinStats_.publishes;
        if (publishNanos_ > skinStats_.maxPublishNanos) {
            skinStats_.maxPublishNanos = static_cast<std::uint32_t>(publishNanos_);
        }
    }
}

} // namespace scene
