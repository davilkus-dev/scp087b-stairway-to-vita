#pragma once

// The Blitz3D scene graph (M3 step 3.3): entities, pivots, mesh models, sprites and cameras with parent/child
// transforms, ported from reference/blitz3d/blitz3d/entity.cpp (lazy local and world transforms, child lists),
// model.cpp / brush.cpp (the brush), sprite.cpp, camera.cpp and the command layer bbruntime/bbblitz3d.cpp. Plain C++,
// no GL, no allocation after construction.
//
// THREADING (D-116): a Scene is changed by ONE thread, the simulation thread (core 1). The renderer never touches
// it; Publish() copies what drawing needs into a Snapshot, and the renderer (core 0) draws that copy
// (snapshot_exchange.h).
//
// Entities are slots of a fixed pool addressed by an EntityId (the Blitz handle). A freed slot is reused, so a
// stale id is as invalid here as a freed handle is in Blitz; ids out of range or free are ignored by the setters and
// answer 0 from the getters.
//
// Commands game.bb uses (counts: docs/ARCHITECTURE.md): CreateCamera, CreatePivot, CreateSprite, CreateCube / CopyMesh
// / LoadMesh (as CreateModel), FreeEntity, EntityParent, PositionEntity, MoveEntity, TurnEntity, RotateEntity,
// ScaleEntity, TranslateEntity, EntityX/Y/Z/Pitch/Yaw/Roll, EntityAlpha, EntityBlend, EntityFX, EntityOrder,
// EntityTexture, ScaleSprite, ScaleTexture, AmbientLight, CameraRange/Zoom/FogMode/FogRange/FogColor. Also ported
// although game.bb does not use them: CopyEntity, HideEntity, ShowEntity, EntityColor, PointEntity, CameraClsColor,
// CameraClsMode, PositionTexture, RotateTexture, RotateSprite, HandleSprite, SpriteViewMode.

#include "core/b3d_geom.h"
#include "core/depth_layers.h"
#include "engine/anim/anim_instance.h"
#include "engine/scene/brush.h"
#include "engine/scene/camera.h"
#include "engine/scene/object_data.h"
#include "engine/scene/snapshot.h"

#include <cstdint>

namespace scene {

using EntityId = std::int32_t;
constexpr EntityId kNoEntity = -1;
using TextureId = std::int32_t;
constexpr TextureId kNoTexture = -1;

constexpr int kMaxEntities = 1024; // D-135; the debug scene uses about 40, the game about 400 live at a time
constexpr int kMaxTextures = 64;
// Entities made by LoadAnimMesh that have an animator (mental.b3d). The game makes one per enemy (game.bb:2018) and
// frees it with the enemy; the largest event creates four at once (game.bb:3677-3680, 3752-3755, 4086-4089) and an
// enemy is freed when the player passes its floor, so 16 is the estimate of D-140 item 4 with a margin of two or three.
// Equal to scene::kMaxSkinned, the number of bone palettes of a snapshot.
constexpr int kMaxAnimInstances = static_cast<int>(kMaxSkinned);

// Everything of an entity without an animator, without a parent and with a mesh, a sprite or nothing to draw, that a
// later command or collision reads: the exact numbers, not the angles (D-197, the saved run).
struct EntityState {
    bool visible = true;
    core::b3d::Vec3 pos, scl{1, 1, 1};
    core::b3d::Quat rot;
    float color[3] = {1, 1, 1};
    float alpha = 1;
    int blend = 0, fx = 0;
    TextureId texture[kBrushTextures] = {kNoTexture, kNoTexture};
    int collisionType = 0;
    core::b3d::Vec3 radii{1, 1, 1};
    int pickGeometry = 0;
    bool obscurer = false;
    core::b3d::Transform prevTform; // where the next sweep starts (object.cpp:48-52)
    core::b3d::Vec3 velocity;
};

class Scene {
  public:
    Scene();

    // --- creation and destruction (bbblitz3d.cpp:1099-1148 pivot and sprite, 1342-1359 copy and free) -------
    EntityId CreatePivot(EntityId parent = kNoEntity);
    // bbCreateSprite also sets EntityFX FULLBRIGHT (bbblitz3d.cpp:1111).
    EntityId CreateSprite(EntityId parent = kNoEntity);
    EntityId CreateCamera(EntityId parent = kNoEntity); // viewport 960 x 544 (bbblitz3d.cpp:859-866)
    // A mesh model (LoadMesh, CopyMesh, CreateCube): the GPU mesh is shared, never copied (D-135).
    EntityId CreateModel(const render::Mesh *mesh, EntityId parent = kNoEntity);
    // bbLoadAnimMesh (bbblitz3d.cpp:562-572; M4 step 4.2, D-140): a model of a mesh whose hierarchy was kept. With the
    // skin model of the mesh (mental.b3d) it gets an animator in the state `animate(1, 0, 0, 0)` leaves: time 0, the
    // pose at time 0, never advanced by itself. Without one (spider.x has no animation) it is a static hierarchy: Blitz
    // makes no animator then, so SetAnimTime does nothing here (Blitz raises a runtime error) and AnimTime answers -1.
    // The mesh and the skin model are shared by every instance. kNoEntity when the entity pool or the animator pool
    // (kMaxAnimInstances) is full.
    EntityId LoadAnimMesh(const render::Mesh *mesh, const anim::SkinModel *skin, EntityId parent = kNoEntity);
    // bbSetAnimTime (bbblitz3d.cpp:1441-1448, animator.cpp:137-154); only sequence 0 exists. Simulation thread.
    void SetAnimTime(EntityId e, float time);
    // bbAnimTime (bbblitz3d.cpp:1495-1499): the float SetAnimTime stored, or -1 for an entity without an animator.
    float AnimTime(EntityId e) const;
    // Time spent building bone palettes in Publish() since the last call (the debug log; D-140 item 5).
    struct SkinStats {
        std::uint32_t poses = 0;           // palettes built
        std::uint32_t publishes = 0;       // Publish() calls that built at least one
        std::uint64_t totalNanos = 0;      // time of all builds
        std::uint32_t maxPublishNanos = 0; // the longest single Publish() worth of builds
        std::uint32_t animated = 0;        // live animated entities now
    };
    SkinStats TakeSkinStats();
    // Object::copy() (object.cpp:28-36): a deep copy including children; a mesh is shared.
    EntityId CopyEntity(EntityId e, EntityId parent = kNoEntity);
    void FreeEntity(EntityId e); // children first (entity.cpp:57-60)
    void HideEntity(EntityId e); // bbblitz3d.cpp:1361-1365
    void ShowEntity(EntityId e); // bbblitz3d.cpp:1367-1372
    // Render-only skip (M3 step 3.4, D-136): the entity and its subtree are left out of Publish() while it stays
    // enabled for logic, collision and picking, which HideEntity would end. Not a Blitz command: it is the culling
    // layer's way to say "not drawn this frame". Set it only on an entity whose whole subtree lies inside the bounds
    // that were tested.
    void SetRenderCulled(EntityId e, bool culled);
    // D-191: the depth bias the entity is drawn with (core/depth_layers.h), a mesh model only. Not a Blitz command and
    // drawing only: transforms, collisions and picks do not see it. A copy of an entity keeps it.
    void SetDepthLayer(EntityId e, const core::DepthLayer &layer);
    // Text drawn as glyph quads on the faces of a CreateCube model (the floor sign, M3 step 3.6, D-138): `text` is kept
    // by pointer, owned by the caller (the game), and copied into the snapshot at every Publish(), so the caller
    // changes it on the simulation thread only, like the scene itself. nullptr removes it. Not a Blitz command: it
    // stands for the Text / CopyRect pair that bakes the text into the sign's texture (game.bb:2104-2109).
    void SetCanvasText(EntityId e, const draw2d::CanvasText *text);
    // bbblitz3d.cpp:1374-1397. `global` keeps the world transform (the command default).
    void EntityParent(EntityId e, EntityId parent, bool global = true);
    EntityId GetParent(EntityId e) const;
    bool Alive(EntityId e) const;

    // --- transforms (bbblitz3d.cpp:1809-1853) --------------------------------------------------------------
    void PositionEntity(EntityId e, float x, float y, float z, bool global = false);
    void MoveEntity(EntityId e, float x, float y, float z);
    void TranslateEntity(EntityId e, float x, float y, float z, bool global = false);
    void TurnEntity(EntityId e, float pitch, float yaw, float roll, bool global = false); // degrees
    void RotateEntity(EntityId e, float pitch, float yaw, float roll, bool global = false);
    void ScaleEntity(EntityId e, float x, float y, float z, bool global = false);
    void PointEntity(EntityId e, EntityId target, float roll = 0);
    // D-197: reads and puts back the state above. Not a Blitz command; no other command follows from it.
    bool ReadState(EntityId e, EntityState &out) const;
    void WriteState(EntityId e, const EntityState &in);
    // bbblitz3d.cpp:1573-1601. Angles in degrees.
    float EntityX(EntityId e, bool global = false);
    float EntityY(EntityId e, bool global = false);
    float EntityZ(EntityId e, bool global = false);
    float EntityPitch(EntityId e, bool global = false);
    float EntityYaw(EntityId e, bool global = false);
    float EntityRoll(EntityId e, bool global = false);
    // The world transform (entity.cpp:87-93), for tests and for M4 collision.
    const core::b3d::Transform &WorldTransform(EntityId e);

    // --- collision attributes (M4 step 4.1, D-139 Proposed): the Object fields of object.h, set by the commands of
    // bbblitz3d.cpp:1680-1725 and read by collision::World. The scene only stores them. -----------------------------
    // ResetEntity (bbblitz3d.cpp:1680-1683, object.cpp:48-52): forget this entity's collisions and velocity and take
    // its current world transform as its "old position".
    void ResetEntity(EntityId e);
    // EntityType (bbblitz3d.cpp:1693-1703): `type` 0..999 (others are ignored, Blitz stops with an error in debug
    // mode), then ResetEntity; with `recursive` the children too (bbblitz3d.cpp:1686-1691).
    void EntityType(EntityId e, int type, bool recursive = false);
    int GetEntityType(EntityId e) const;
    // EntityRadius (bbblitz3d.cpp:1721-1725): radii (x, y or x when y is 0, x).
    void EntityRadius(EntityId e, float xRadius, float yRadius = 0);
    // EntityPickMode (bbblitz3d.cpp:1705-1709).
    void EntityPickMode(EntityId e, int mode, bool obscurer = true);
    // What a mesh entity collides and is tested with; see object_data.h. A copy of an entity keeps it.
    void SetModelGeometry(EntityId e, const ModelGeometry &geometry);
    ObjectData *Object(EntityId e);
    const ObjectData *Object(EntityId e) const;
    // True for entities made by CreateModel (a MeshModel: EntityInView tests its box, not just its position).
    bool IsMeshModel(EntityId e) const;
    bool Enabled(EntityId e) const;
    // World::enumEnabled (world.cpp:12-17, entity.cpp:127-133): every enabled entity, orphans in creation order, each
    // one before its children; a hidden entity hides its subtree. Writes at most `capacity` ids, returns how many.
    int EnumEnabled(EntityId *out, int capacity) const;
    // The same walk with the enabled flags ignored: every entity of the scene, in the order EnumEnabled would give if
    // nothing were hidden (M4 step 4.1b, D-139 item 6: picks also test the floors the floor window hides, in creation
    // order). Not a Blitz function; the caller decides what a hidden entity means.
    int EnumAll(EntityId *out, int capacity) const;

    // --- brush (bbblitz3d.cpp:1524-1565) ----------------------------------------------------------------------
    void EntityColor(EntityId e, float r, float g, float b); // 0..255
    void EntityAlpha(EntityId e, float alpha);
    void EntityFX(EntityId e, int fx);
    void EntityBlend(EntityId e, int blend);
    void EntityOrder(EntityId e, int order);
    // index 0 or 1; kNoTexture removes it.
    void EntityTexture(EntityId e, TextureId t, int index = 0);

    // Texture objects: a GPU texture plus the Blitz texture state (blend 2 multiply, matrix). `flags` are the
    // pack entry's texture flags (assets::kTexFlag*): the loader passes them so that this module needs no GL header.
    TextureId AddTexture(const render::Texture *gpu, std::uint16_t flags);
    void ScaleTexture(TextureId t, float u, float v); // texture.cpp:113-118
    void PositionTexture(TextureId t, float u, float v);
    void RotateTexture(TextureId t, float angleDegrees);

    // --- sprites (bbblitz3d.cpp:1130-1148) -----------------------------------------------------------------
    void ScaleSprite(EntityId e, float x, float y);
    void RotateSprite(EntityId e, float angleDegrees);
    void HandleSprite(EntityId e, float x, float y);
    void SpriteViewMode(EntityId e, int mode);

    // --- camera (bbblitz3d.cpp:859-911) and light ----------------------------------------------------------------
    void CameraZoom(EntityId c, float zoom);
    void CameraRange(EntityId c, float nearRange, float farRange);
    void CameraClsColor(EntityId c, float r, float g, float b); // 0..255
    void CameraClsMode(EntityId c, bool color, bool depth);
    void CameraFogMode(EntityId c, int mode);
    void CameraFogRange(EntityId c, float nearRange, float farRange);
    void CameraFogColor(EntityId c, float r, float g, float b); // 0..255
    const CameraSettings *Camera(EntityId c) const;
    // bbblitz3d.cpp:257-261: packs r, g, b (0..255) as gxScene::setAmbient does, without clamping.
    void AmbientLight(float r, float g, float b);
    std::uint32_t Ambient() const { return ambient_; }
    void RestoreAmbient(std::uint32_t packed) { ambient_ = packed; } // D-197: what Ambient() gave

    // dreamfilter.bb:3-39. CreateBlurImage makes the history blur exist (the renderer owns the history texture);
    // UpdateBlur(power) is called once after RenderWorld with the strength of the next frame's trail: the power goes
    // into EntityAlpha unchanged (1.0 or more gives a fully opaque history; the renderer clamps,
    // draw2d::BlurShaderPower). Simulation thread.
    void CreateBlurImage() { blurCreated_ = true; }
    void UpdateBlur(float power) {
        blurPower_ = power;
        ++blurUpdates_;
    }
    // D-171: how the renderer samples the blur history (Snapshot::blurTexelOffset, in texels; 0 = exact). Presentation only;
    // the run sets it for the pause screen and back to 0 at the resume. Simulation thread.
    void SetBlurTexelOffset(float texels) { blurTexelOffset_ = texels; }
    // D-186: what is in the history is another run's picture: it is not drawn until the next UpdateBlur has replaced
    // it (Snapshot::blurDrops). The run calls it when a new run starts, and when the debug menu ends a pause.
    // Simulation thread.
    void DropBlurHistory() { ++blurDrops_; }

    // Copies the visible models and cameras into `out` in the order of World::enumVisible (world.cpp:12-26,
    // entity.cpp:119-125), skipping models with alpha <= 0 (model.cpp:81). The render transform is the world
    // transform (tween 1). No allocation.
    void Publish(Snapshot &out);

    int EntityCount() const { return used_; }
    // Live cameras (the culling rules need to know that this camera is the only one, view_cull.h).
    int CameraCount() const { return cameras_; }

  private:
    enum class Kind : std::uint8_t { Free, Pivot, Mesh, Sprite, Camera };

    struct Entity {
        Kind kind = Kind::Free;
        EntityId parent = kNoEntity, firstChild = kNoEntity, lastChild = kNoEntity, succ = kNoEntity, pred = kNoEntity;
        bool visible = true, enabled = true;
        bool renderCulled = false; // SetRenderCulled
        int invalid = 0;
        core::b3d::Quat localRot;
        core::b3d::Vec3 localPos, localScl{1, 1, 1};
        core::b3d::Transform localTform, worldTform;
        int order = 0;
        BrushData brush;
        TextureId texture[kBrushTextures] = {kNoTexture, kNoTexture};
        const render::Mesh *mesh = nullptr;
        const draw2d::CanvasText *canvasText = nullptr;
        std::int16_t anim = -1; // index into animPool_ (LoadAnimMesh with a skin model), or -1
        SpriteData sprite;
        core::DepthLayer depth; // D-191
        CameraSettings camera;
        ObjectData object; // collision fields (M4 step 4.1)
    };

    struct TextureObject {
        bool used = false;
        const render::Texture *gpu = nullptr;
        std::uint16_t flags = 0;
        int blend = kBlendMultiply;
        float sx = 1, sy = 1, tx = 0, ty = 0, rot = 0;
        bool matUsed = false;
    };

    Entity *Get(EntityId e);
    const Entity *Get(EntityId e) const;
    EntityId Allocate(Kind kind, EntityId parent);
    void Insert(EntityId e);
    void Remove(EntityId e);
    void SetParent(EntityId e, EntityId p);
    void InvalidateLocal(EntityId e);
    void InvalidateWorld(EntityId e);
    const core::b3d::Transform &LocalTform(EntityId e);
    const core::b3d::Transform &WorldTform(EntityId e);
    core::b3d::Vec3 WorldScale(EntityId e);
    core::b3d::Quat WorldRotation(EntityId e);
    void SetLocalPosition(EntityId e, const core::b3d::Vec3 &v);
    void SetLocalScale(EntityId e, const core::b3d::Vec3 &v);
    void SetLocalRotation(EntityId e, const core::b3d::Quat &q);
    void SetLocalTform(EntityId e, const core::b3d::Transform &t);
    void SetWorldPosition(EntityId e, const core::b3d::Vec3 &v);
    void SetWorldScale(EntityId e, const core::b3d::Vec3 &v);
    void SetWorldRotation(EntityId e, const core::b3d::Quat &q);
    void SetWorldTform(EntityId e, const core::b3d::Transform &t);
    EntityId CopyRecursive(EntityId e);
    void FreeRecursive(EntityId e);
    int AllocateAnim(const anim::SkinModel *model);
    void EnumEnabledWalk(EntityId e, EntityId *out, int capacity, int &count) const;
    void EnumAllWalk(EntityId e, EntityId *out, int capacity, int &count) const;
    void RefreshTexState(const Entity &e, int slot, TexState &out) const;
    void PublishWalk(EntityId e, Snapshot &out, std::uint32_t &sequence);

    Entity entities_[kMaxEntities];
    anim::AnimInstance animPool_[kMaxAnimInstances];
    bool animUsed_[kMaxAnimInstances] = {};
    SkinStats skinStats_;
    std::uint64_t publishNanos_ = 0;
    TextureObject textures_[kMaxTextures];
    EntityId firstOrphan_ = kNoEntity, lastOrphan_ = kNoEntity;
    int used_ = 0;
    int cameras_ = 0;
    std::uint32_t ambient_ = 0;
    std::uint32_t publishCount_ = 0;
    bool blurCreated_ = false;
    std::uint32_t blurUpdates_ = 0;
    float blurPower_ = 1.0f;
    float blurTexelOffset_ = 0.0f;
    std::uint32_t blurDrops_ = 0;
};

} // namespace scene
