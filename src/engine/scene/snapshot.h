#pragma once

// What the simulation thread hands to the renderer each time it publishes (D-116, plan section 4): a plain
// copy of everything the renderer needs, so the renderer never reads the live scene graph. Fixed size, filled
// in place, never allocated per frame. Plain C++ with no GL.

#include "core/b3d_geom.h"
#include "core/depth_layers.h"
#include "engine/anim/anim_instance.h"
#include "engine/draw2d/canvas_text.h"
#include "engine/scene/brush.h"
#include "engine/scene/camera.h"

#include <cstdint>

namespace scene {

constexpr unsigned kMaxItems = 512; // models and sprites per snapshot (D-135); more are dropped and counted
constexpr unsigned kMaxCameras = 2; // the game has one
// Glyph lists (floor-sign texts, M3 step 3.6, D-138) copied into one snapshot: one per drawn model that has one. The
// floors that are drawn are fewer than 16 (plan 9), each with one sign.
constexpr unsigned kMaxCanvasTexts = 32;
// Bone palettes (M4 step 4.2, D-140): one per drawn skinned model, 36 x 3 x 4 floats = 1,728 bytes each. The pool of
// animated entities (scene.h kMaxAnimInstances) is this size, so a drawn skinned model always has a place.
constexpr unsigned kMaxSkinned = 16;

enum class ItemKind : std::uint8_t { Mesh, Sprite };

// Sprite.h fields (sprite.cpp:42-48): view mode 1 free, 2 fixed, 3 upright, 4 upright2 (sprite.h:12-15).
struct SpriteData {
    float rot = 0; // radians (bbRotateSprite multiplies by dtor)
    float xscale = 1, yscale = 1;
    float xhandle = 0, yhandle = 0;
    int viewMode = 1;
};

// One drawable Model, in the order World::enumVisible visits it (entity.cpp:119-125): `sequence` is its place in that
// walk and breaks ties of order and distance (D-135).
struct DrawItem {
    ItemKind kind = ItemKind::Mesh;
    std::int32_t order = 0; // EntityOrder
    std::uint32_t sequence = 0;
    const render::Mesh *mesh = nullptr;
    core::b3d::Transform tform; // render transform = world transform (RenderWorld tween 1, object.cpp:87-91)
    BrushData brush;            // Model::brush with its alpha (model.cpp:72-82 skips alpha <= 0)
    SpriteData sprite;
    // Index into Snapshot::canvasTexts: text drawn as glyph quads on the faces of this cube model (the floor sign), or
    // -1.
    std::int16_t canvasText = -1;
    // Index into Snapshot::skins: the bone palette of this skinned model (LoadAnimMesh of mental.b3d), or -1 for every
    // other model. The renderer draws such an item with world_skinned (M4 step 4.2, D-140).
    std::int16_t skin = -1;
    // D-191: which surface wins where two share a plane; drawing only.
    core::DepthLayer depth;
};

struct CameraItem {
    std::int32_t order = 0;
    std::uint32_t sequence = 0;
    core::b3d::Transform tform;
    CameraSettings settings;
};

struct Snapshot {
    std::uint32_t frame = 0;   // number of Publish calls so far
    std::uint32_t ambient = 0; // packed D3DRENDERSTATE_AMBIENT as AmbientLight sets it (PackRgb)
    std::uint32_t itemCount = 0;
    std::uint32_t cameraCount = 0;
    std::uint32_t itemsDropped = 0;
    std::uint32_t canvasTextCount = 0;
    std::uint32_t canvasTextsDropped = 0; // a model whose glyph list did not fit is drawn without its text
    std::uint32_t skinCount = 0;          // palettes in `skins`
    // The feedback blur of dreamfilter.bb (M3 step 3.5, D-137 Proposed): CreateBlurImage sets `blurCreated`;
    // every UpdateBlur(power) adds one to `blurUpdates` and sets `blurPower`. The renderer draws the history with the
    // power of the previous update, copies the frame to the history when `blurUpdates` changed since the last frame it
    // drew, then takes `blurPower` for the next frame (UpdateBlur follows RenderWorld in the original).
    bool blurCreated = false;
    std::uint32_t blurUpdates = 0;
    float blurPower = 1.0f; // an entity's alpha starts at 1 (EntityAlpha not yet called)
    // D-171 (the pause screen's blur, post-port): sample the history bilinear and `blurTexelOffset` of a texel up and to the
    // left of the pixel centre (Blitz3D's D3D7 sprite is half a texel off), so that a feedback of a still picture softens and
    // drifts a little on every pass. 0 (the default): exact 1:1 sampling, a still picture is a fixed point.
    float blurTexelOffset = 0.0f;
    // D-186: every new run (and a pause the debug menu ends) adds one (Scene::DropBlurHistory): the history holds a
    // stale picture and must not be drawn until a copy has replaced it (engine/scene/blur_history.h).
    std::uint32_t blurDrops = 0;
    DrawItem items[kMaxItems];
    CameraItem cameras[kMaxCameras];
    draw2d::CanvasText canvasTexts[kMaxCanvasTexts];
    anim::BonePalette skins[kMaxSkinned];
};

} // namespace scene
