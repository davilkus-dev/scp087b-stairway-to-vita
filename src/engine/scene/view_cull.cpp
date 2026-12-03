#include "engine/scene/view_cull.h"

#include "engine/scene/brush.h"

namespace scene {

using core::b3d::Transform;
using core::b3d::Vec3;

namespace {

void Extent(const Frustum &worldFrustum, float &yMin, float &yMax) {
    yMin = yMax = worldFrustum.Corner(0).y;
    for (int n = 1; n < Frustum::kCornerCount; ++n) {
        const float y = worldFrustum.Corner(n).y;
        if (y < yMin) {
            yMin = y;
        }
        if (y > yMax) {
            yMax = y;
        }
    }
}

// The packed word as gxScene::setAmbient / clear store it; the low 24 bits are the colour the shader and the clear use
// (docs/ARCHITECTURE.md, "Ambient packing").
bool SameColor(const float (&a)[3], const float (&b)[3]) {
    return ((PackRgb(a[0], a[1], a[2]) ^ PackRgb(b[0], b[1], b[2])) & 0xFFFFFFu) == 0;
}

} // namespace

void ViewCull::Begin(const Transform &cameraWorld, const CameraSettings &camera, int cameraCount) {
    camera_ = cameraWorld;
    fullFar_ = camera.farRange;
    fogLimitedFar_ = camera.farRange;

    // Rule 2 and its conditions (see the header).
    bool fog = camera.fogMode == FogMode::Linear && camera.fogFar > camera.fogNear && cameraCount == 1 &&
               camera.clsColorBuffer && camera.clsDepthBuffer && SameColor(camera.fogColor, camera.clsColor);
    if (fog) {
        const float limit = camera.fogFar + kFogMargin;
        fog = limit < camera.farRange && limit > camera.nearRange;
        if (fog) {
            fogLimitedFar_ = limit;
        }
    }
    fogActive_ = fog;

    // Local frusta first (for the reach radius), then moved to the world (frustum.cpp:22-27).
    const Frustum localFull = RenderFrustum(camera);
    full_ = Frustum(localFull, cameraWorld);
    fullRadius_ = localFull.Corner(4).length(); // the top-left far corner: all four are equally far
    Extent(full_, fullYMin_, fullYMax_);
    if (fog) {
        CameraSettings limited = camera;
        limited.farRange = fogLimitedFar_;
        const Frustum localFog = RenderFrustum(limited);
        fogLimited_ = Frustum(localFog, cameraWorld);
        fogRadius_ = localFog.Corner(4).length();
        Extent(fogLimited_, fogYMin_, fogYMax_);
    } else {
        fogLimited_ = full_;
        fogRadius_ = fullRadius_;
        fogYMin_ = fullYMin_;
        fogYMax_ = fullYMax_;
    }
}

CullResult ViewCull::TestBox(const Box &worldBox, const CullTarget &target) const {
    if (!full_.cull(worldBox)) {
        return CullResult::OutsideFrustum;
    }
    if (UsesFogLimit(target) && !fogLimited_.cull(worldBox)) {
        return CullResult::BeyondFog;
    }
    return CullResult::Visible;
}

CullResult ViewCull::TestModel(const Transform &model, const Box &localBox, const CullTarget &target) const {
    const Transform inverse = model.inverse();
    if (!Frustum(full_, inverse).cull(localBox)) {
        return CullResult::OutsideFrustum;
    }
    if (UsesFogLimit(target) && !Frustum(fogLimited_, inverse).cull(localBox)) {
        return CullResult::BeyondFog;
    }
    return CullResult::Visible;
}

CullResult ViewCull::TestPoints(const Vec3 *points, int count, const CullTarget &target) const {
    if (!full_.cull(points, count)) {
        return CullResult::OutsideFrustum;
    }
    if (UsesFogLimit(target) && !fogLimited_.cull(points, count)) {
        return CullResult::BeyondFog;
    }
    return CullResult::Visible;
}

} // namespace scene
