#pragma once

// The culling rules of plan section 9 (M3 step 3.4, D-136): what may be left out of a frame without changing a single
// visible pixel of the original. Plain C++, no GL, no allocation. The renderer uses it per entity, the floor stack
// (game/floor_stack.h) per floor.
//
// Three rules, in the order they are tested:
//  1. FRUSTUM. A box (or the corners of a sprite) that lies entirely outside one plane of the RENDER frustum (D-117,
//     16:9) is never visible. This is Blitz3D's own test (frustum.cpp:29-42, meshmodel.cpp:213), unchanged.
//     EntityInView tests the same frustum (D-182) against the rest-pose box, without any of the other two rules.
//  2. FOG DISTANCE. A fragment at eye depth >= fog end has fog factor 0 and the shader writes exactly the fog colour
//     (world_ffp.frag: mix(fogColor, lit, f) with f clamped to 0). When the fog colour equals the clear colour (both
//     black in the game) such a fragment is the pixel that was already there: the clear colour, or geometry that is
//     itself beyond the fog end. So an entity whose every point is deeper than `fog end + kFogMargin` can be skipped.
//     It holds only while ALL of these are true, so each one is tested:
//       - fog is linear, with end > start (start == end is the D-135 step case whose real D3D result is not known);
//       - the fog colour and the clear colour are the same 8-bit colour (the white-fog ending fails this);
//       - this is the only camera and it clears colour and depth (no other picture can show through);
//       - the entity is depth tested (EntityOrder 0): an ordered entity (vignette, -1000) draws without depth and could
//         blacken pixels in front of it;
//       - the entity is fogged: EntityFX 8 (no fog) on the entity or on any surface of its mesh keeps it visible beyond
//         the fog end, so it is culled by the far plane only.
//     Additive, multiply and alpha blends of a fully fogged fragment change nothing on a black pixel, and a
//     depth-tested fragment can only land on pixels that are already black (anything deeper is beyond the fog end too).
//  3. VERTICAL REACH of a floor (plan 9 "floor culling"): a floor whose world y interval does not meet the y interval
//  of
//     the frustum's corners is outside the frustum for the same reason, with two cheap compares.
//
// The "fog-limited" frustum is the render frustum with its far plane at min(CameraRange far, fog end + kFogMargin). The
// margin is the plan's 0.5; the test is exact in eye depth (a frustum plane at that depth), so it only absorbs float
// rounding.

#include "core/b3d_geom.h"
#include "engine/scene/camera.h"
#include "engine/scene/frustum.h"

#include <cstdint>

namespace scene {

enum class CullResult : std::uint8_t {
    Visible,
    OutsideFrustum, // the far plane included: the camera range
    BeyondFog       // inside the camera range but deeper than fog end + margin (fog-distance rule)
};

struct CullTarget {
    bool depthTested = true; // EntityOrder == 0
    bool noFog = false;      // EntityFX 8 on the entity or any surface of its mesh
};

class ViewCull {
  public:
    static constexpr float kFogMargin = 0.5f; // plan 9: fog end + 0.5 units

    // Builds both frusta from the camera's world transform. `cameraCount` is the number of cameras in the scene.
    void Begin(const core::b3d::Transform &cameraWorld, const CameraSettings &camera, int cameraCount);

    // True when the fog-distance rule may be used for fogged, depth-tested entities this frame, and it is stricter
    // than the camera range.
    bool FogDistanceActive() const { return fogActive_; }
    float FullFar() const { return fullFar_; }
    float FogLimitedFar() const { return fogLimitedFar_; }
    // Distance from the eye to the farthest corner of the frustum, with the far plane at FullFar() or FogLimitedFar().
    // No visible point is farther than this from the camera, whatever the orientation (the window uses it).
    float ReachRadius(bool fogLimited) const { return fogLimited ? fogRadius_ : fullRadius_; }
    // World y interval spanned by the corners of that frustum.
    float YMin(bool fogLimited) const { return fogLimited ? fogYMin_ : fullYMin_; }
    float YMax(bool fogLimited) const { return fogLimited ? fogYMax_ : fullYMax_; }
    bool SpanReaches(float yLow, float yHigh, bool fogLimited) const {
        return yHigh >= YMin(fogLimited) && yLow <= YMax(fogLimited);
    }
    // The y of the eye, for the floor window.
    float EyeY() const { return camera_.v.y; }

    // `fogLimited` of the tests below is `FogDistanceActive() && !target.noFog && target.depthTested`.
    bool UsesFogLimit(const CullTarget &t) const { return fogActive_ && t.depthTested && !t.noFog; }

    // A box in world space (a floor).
    CullResult TestBox(const Box &worldBox, const CullTarget &target) const;
    // A model: `localBox` in model space, `model` its world transform. Tested in model space as meshmodel.cpp:213 does.
    CullResult TestModel(const core::b3d::Transform &model, const Box &localBox, const CullTarget &target) const;
    // Points in world space (the quad of a sprite).
    CullResult TestPoints(const core::b3d::Vec3 *points, int count, const CullTarget &target) const;

    const Frustum &WorldFrustum() const { return full_; }

  private:
    core::b3d::Transform camera_;
    Frustum full_, fogLimited_; // world space
    bool fogActive_ = false;
    float fullFar_ = 0, fogLimitedFar_ = 0;
    float fullRadius_ = 0, fogRadius_ = 0;
    float fullYMin_ = 0, fullYMax_ = 0, fogYMin_ = 0, fogYMax_ = 0;
};

} // namespace scene
