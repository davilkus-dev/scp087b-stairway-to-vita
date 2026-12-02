#include "engine/scene/camera.h"

namespace scene {

FrustumSize LogicFrustumSize(const CameraSettings &c) {
    const float ar = static_cast<float>(kLogicViewportHeight) / kLogicViewportWidth; // camera.cpp:60
    const float w = c.nearRange * 2 / c.zoom;                                        // camera.cpp:61
    const float h = c.nearRange * 2 / c.zoom * ar;                                   // camera.cpp:62
    return {w, h};
}

FrustumSize RenderFrustumSize(const CameraSettings &c) {
    // DEVIATION(D-117): the render camera keeps the original height and widens to 960 x 544.
    const FrustumSize logic = LogicFrustumSize(c);
    const float aspect = static_cast<float>(kScreenWidth) / kScreenHeight;
    return {logic.h * aspect, logic.h};
}

Frustum LogicFrustum(const CameraSettings &c) {
    const FrustumSize s = LogicFrustumSize(c);
    return Frustum(c.nearRange, c.farRange, s.w, s.h); // camera.cpp:63
}

Frustum RenderFrustum(const CameraSettings &c) {
    const FrustumSize s = RenderFrustumSize(c);
    return Frustum(c.nearRange, c.farRange, s.w, s.h);
}

core::Mat4 PerspectiveProjection(float nr, float fr, float w, float h) {
    const float W = 2 * nr / w; // gxscene.cpp:341
    const float H = 2 * nr / h; // gxscene.cpp:342
    core::Mat4 r = {};
    r.m[0] = W;
    r.m[5] = H;
    // D3D maps z to 0..1 with Q = fr / (fr - nr) (gxscene.cpp:343-345); OpenGL clip space wants -w..w.
    r.m[10] = (fr + nr) / (fr - nr);
    r.m[11] = 1.0f;
    r.m[14] = -2.0f * fr * nr / (fr - nr);
    return r;
}

} // namespace scene
