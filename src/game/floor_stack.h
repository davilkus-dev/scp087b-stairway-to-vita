#pragma once

// The stack of floors with the culling layers of plan section 9 (M3 step 3.4, D-136). Game layer, plain C++. It owns no
// GPU object: a floor is an entity of the scene (made by CreateFloorRoom) and a world box. Everything is done on the
// simulation thread (D-116), once per tick before Scene::Publish, so the renderer never sees a floor that was culled.
//
// Layers, tested in this order for every floor; a floor stops at the first one that removes it:
//   window     the floor is outside game::FloorWindow AND the frustum cannot reach it     -> HideEntity (not published,
//              and from M4 not in the collision broad phase)
//   span       its world y interval does not meet the y interval of the camera frustum    -> SetRenderCulled
//   frustum    its world box is outside a plane of the render frustum (far plane included)-> SetRenderCulled
//   fog        its box is deeper than fog end + 0.5 (view_cull.h rule 2)                  -> SetRenderCulled
// A floor outside the window but reachable by the frustum is kept ("kept by reach"): the window is a minimum, never a
// reason to hide something that can be seen. A floor with a no-fog entity (SetNoFog; M5 events) is judged against the
// full camera range instead of the fog-limited one. Logic is never culled: nothing here touches an update loop
// (plan 9; UpdateFloors keeps running over every floor).
//
// A floor's sign (M3 step 3.6, D-136 item 2, D-138) is a separate top-level cube entity, as in the original, and
// follows its floor: it is hidden, shown and render-culled together with the floor, and the floor's world box includes
// the sign's, so a sign that sticks out of the room's box is never culled while it can be seen. Hidden or culled floors
// draw no sign and no glyph quads (the glyph list rides on the sign entity).
//
// A culled floor's whole subtree is left out, so entities that belong to a floor but lie outside its room box must not
// be parented to it (the original parents nothing to a floor: game.bb:2044).

#include "core/depth_layers.h"
#include "engine/draw2d/canvas_text.h"
#include "engine/scene/scene.h"
#include "engine/scene/view_cull.h"
#include "game/floor_sign.h"
#include "game/floor_window.h"

namespace render {
struct Mesh;
}

namespace game {

constexpr int kMaxFloors = 256;

struct FloorRoom {
    const render::Mesh *mesh = nullptr;
    scene::ModelGeometry geometry; // the mesh's collider and rest box (render::MeshGeometry)
    scene::Box bounds;             // model-space box of the mesh (render::Mesh::boundsMin / boundsMax)
    bool noFog = false;            // the mesh has a surface with EntityFX 8 (Mesh::fxUnion)
    // D-191, drawing only: the room takes its floor number's depth layer (not the ending scene, which nothing is
    // stacked with), and the patch of a triangle range that needs a bias of its own.
    bool depthLayered = true;
    const core::DepthPatch *depthPatch = nullptr;
};

struct FloorStats {
    int total = 0;
    int active = 0;       // not hidden by the window
    int windowHidden = 0; // outside the window and out of reach
    int keptByReach = 0;  // outside the window but inside the frustum's vertical reach (counted in `active`)
    int culledSpan = 0;
    int culledFrustum = 0;
    int culledFog = 0;
    int drawn = 0;
    int windowLo = 0, windowHi = 0;
};

class FloorStack {
  public:
    // The shared sign texture, the cube and the Pretext font (game/floor_sign.h). Optional: a stack without them makes
    // no signs. `fontView` is `font->view` (the game layer keeps no GL header). Set it before AddFloor.
    void SetSignResources(const SignResources &resources, const assets::FontView *fontView);
    // CreateFloor placement (floor_placement.h) plus the world box. False if the floor number is already there or the
    // stack is full. Floors may be added in any order. With sign resources set and a floor that has a sign (not 0 and
    // 140), also the sign cube showing `signText` (UTF-8; nullptr: a sign without text). Which text a floor gets is
    // M5's business (game.bb:2058-2096); the debug scene passes fixed ones.
    bool AddFloor(scene::Scene &scene, const FloorRoom &room, int floornum, const char *signText = nullptr);
    // Replaces the text of the floor's sign (debug scene); false if the floor has no sign. Simulation thread only.
    bool SetSignText(int floornum, const char *signText);
    scene::EntityId SignOf(int floornum) const;
    const draw2d::CanvasText *SignTextOf(int floornum) const;
    void SetNoFog(int floornum, bool noFog);
    // M5 step 5.4 (the debug tools that force an event on a floor with its room): frees one floor's entity and sign
    // cube and leaves its slot empty (a later AddFloor takes it), so that the glyph lists the scene points at never
    // move. False if the floor is not there. The caller clears World::SetPickWhenHidden of the entity first. Simulation
    // thread only.
    bool RemoveFloor(scene::Scene &scene, int floornum);
    // Frees every floor entity and sign cube and forgets the floors (the window starts again): the Each FLOORS loop of
    // RestartGame (game.bb:5349-5353) and the debug restart of M5 step 5.1. The caller clears World::SetPickWhenHidden
    // of every floor entity first. Simulation thread only.
    void Clear(scene::Scene &scene);

    // Once per tick, after the camera moved and before Publish. `view` was Begin()-ed with the camera of this tick.
    void Update(scene::Scene &scene, const scene::ViewCull &view, int playerFloor);

    // M5 step 5.4 (console finding C): shows the floors of the window around `playerFloor` and hides nothing, so that
    // the collisions of the coming UpdateWorld see the floor under the player. A hidden floor does not collide, and the
    // original has no window: after a jump of the player (the end of the elevator ride, TeleportToFloor) the floor he
    // lands on was hidden for the first ticks, and a collider that fell 2 cm through it in that time started inside
    // the floor, which Blitz's sweep ignores (collision.cpp:205): it fell through. Update decides the rest as before.
    void Follow(scene::Scene &scene, int playerFloor);

    int Count() const { return count_; }
    const FloorStats &Stats() const { return stats_; }
    scene::EntityId EntityOf(int floornum) const;
    bool IsActive(int floornum) const;
    bool IsRenderCulled(int floornum) const;
    const FloorWindow &Window() const { return window_; }
    void RestoreWindow(int lo, int hi) { window_.Restore(lo, hi); } // D-197: before the first Update of a loaded run

  private:
    struct Floor {
        int number = 0;
        scene::EntityId entity = scene::kNoEntity;
        scene::EntityId sign = scene::kNoEntity; // the sign cube (game.bb:2100), kNoEntity for floors 0 and 140
        draw2d::CanvasText signText;             // its glyphs; the scene reads it by pointer at every Publish
        scene::Box world;                        // the room's box and the sign's
        bool noFog = false;
        bool active = true;
        bool culled = false;
    };
    int Find(int floornum) const;

    Floor floors_[kMaxFloors];
    SignResources signs_;
    const assets::FontView *signFont_ = nullptr;
    int count_ = 0;
    FloorWindow window_;
    FloorStats stats_;
};

} // namespace game
