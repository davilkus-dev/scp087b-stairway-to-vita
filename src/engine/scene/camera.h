#pragma once

// Blitz3D camera settings and the view frustum of D-117 (M3 step 3.3). Plain C++ (no GL).
//
// Ported from reference/blitz3d/blitz3d/camera.cpp (defaults 7-17, frustum 58-67) and
// gxruntime/gxscene.cpp:338-351 (perspective projection). Blitz fixes the HORIZONTAL field of view: the near
// plane is `nr * 2 / zoom` wide (90 degrees at zoom 1), and the height follows from the viewport aspect
// ratio, `h = w * vp_h / vp_w` (camera.cpp:60-62).
//
//  - LOGIC size: the original at its shipped 800 x 600 (options.ini): h = w * 600 / 800. It fixes the vertical field
//    of view; nothing uses it as a frustum any more.
//  - RENDER frustum: the same vertical field of view (same `h`), widened to the display's aspect ratio:
//    w = h * 960 / 544 (Hor+, D-117). Same position, rotation and zoom. It is what is drawn AND what EntityInView
//    tests (bbblitz3d.cpp:1009-1023), so the game sees what the player sees: DEVIATION(D-182, OB-012).

#include "core/mat4.h"
#include "engine/scene/frustum.h"

namespace scene {

constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 544;
// The viewport of the original (options.ini width = 800, height = 600) that fixes the logic aspect ratio.
constexpr int kLogicViewportWidth = 800;
constexpr int kLogicViewportHeight = 600;

enum class FogMode : int { None = 0, Linear = 1 }; // gxscene.h:58-59

struct CameraSettings {
    float zoom = 1;      // camera.cpp:8
    float nearRange = 1; // camera.cpp:9
    float farRange = 1000;
    float clsColor[3] = {0, 0, 0}; // camera.cpp:11, 0..1 (bbCameraClsColor multiplies by ctof)
    bool clsColorBuffer = true;    // camera.cpp:12
    bool clsDepthBuffer = true;
    int projMode = 1;  // 0 off, 1 perspective (camera.cpp:13); orthographic is not ported
    float fogNear = 1; // camera.cpp:14
    float fogFar = 1000;
    float fogColor[3] = {0, 0, 0};   // camera.cpp:15, 0..1
    FogMode fogMode = FogMode::None; // camera.cpp:16
};

struct FrustumSize {
    float w, h;
};

// camera.cpp:60-62 with the original 800 x 600 viewport.
FrustumSize LogicFrustumSize(const CameraSettings &c);
// Same height, width for the display aspect ratio (D-117).
FrustumSize RenderFrustumSize(const CameraSettings &c);

Frustum RenderFrustum(const CameraSettings &c); // camera space, for drawing and EntityInView

// gxscene.cpp:338-351 (setPerspProj) in OpenGL clip space (z from -w to w, vitaGL maps it to its depth range):
// x' = x * 2 nr / w, y' = y * 2 nr / h, w' = z. The eye depth in w' is what the world shaders use for W-fog.
core::Mat4 PerspectiveProjection(float nr, float fr, float w, float h);

} // namespace scene
