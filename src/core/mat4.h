#pragma once

// Minimal 4x4 matrix helpers in Blitz3D's left-handed convention (x right, y up, z forward into the
// screen), 32-bit floats, plain C++ (src/core). A Mat4 is stored COLUMN-major, the layout
// glUniformMatrix4fv(.., GL_FALSE, m) takes; element (row r, column c) is m[c * 4 + r], and a point is
// transformed as p' = M * p (column vectors). The world shaders compute mul(float4(p, 1), mvp) on the
// uploaded array, which is that same product (docs: shader sources, D-133).
//
// M3 step 3.2 uses it for the resource debug screen only; the renderer proper arrives in M3 step 3.3.

#include <cmath>

namespace core {

struct Mat4 {
    float m[16];
};

inline Mat4 Identity() {
    Mat4 r = {};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

inline Mat4 Multiply(const Mat4 &a, const Mat4 &b) { // a * b: b is applied first
    Mat4 r;
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k * 4 + row] * b.m[c * 4 + k];
            }
            r.m[c * 4 + row] = sum;
        }
    }
    return r;
}

// A depth bias in clip space (M3 step 3.6, D-138): z' = z - bias * w, so after the perspective divide the normalised
// depth of every vertex is `bias` smaller (closer to the camera, depth test LEQUAL) and w, the eye depth the fog
// uses, is unchanged. Applied to the mvp matrix of the floor-sign glyph quads, which lie in the plane of the sign's
// face. Row 2 is z, row 3 is w; element (row r, column c) is m[c * 4 + r].
inline Mat4 DepthBias(const Mat4 &a, float bias) {
    Mat4 r = a;
    for (int c = 0; c < 4; ++c) {
        r.m[c * 4 + 2] -= bias * a.m[c * 4 + 3];
    }
    return r;
}

// The same in eye distance (D-191): clip z loses the constant `pull` (not pull * w), so the normalised depth is pull / w
// smaller: with the game's near plane, the depth of a point a fixed fraction of its distance nearer
// (core::DepthUnitsPull). x, y and w are unchanged, so the picture and the fog are too; negative pushes away.
inline Mat4 DepthPull(const Mat4 &a, float pull) {
    Mat4 r = a;
    r.m[14] -= pull;
    return r;
}

// Camera-relative matrices (D-191). p' = P * V * M * p is computed as (P * Vr) * Mr * p, where Vr is the view without
// its translation and Mr is the model moved by minus the eye: the same product, but no term carries the world
// coordinates. Down the stairwell (y = -250 and below) the world-space product loses so many bits that the depth of one
// room against another's is off by hundreds of depth steps, about 1 cm at 1 m; here the eye is subtracted from the
// model's position first, which is exact for nearby floats, and the error stays at a few steps on every floor.
inline Mat4 RotationOnly(const Mat4 &view) {
    Mat4 r = view;
    r.m[12] = r.m[13] = r.m[14] = 0.0f;
    return r;
}

inline Mat4 RelativeToEye(const Mat4 &model, float eyeX, float eyeY, float eyeZ) {
    Mat4 r = model;
    r.m[12] -= eyeX;
    r.m[13] -= eyeY;
    r.m[14] -= eyeZ;
    return r;
}

inline Mat4 Translation(float x, float y, float z) {
    Mat4 r = Identity();
    r.m[12] = x;
    r.m[13] = y;
    r.m[14] = z;
    return r;
}

// Rotation about the +Y axis by `radians`, left-handed: a positive angle turns +Z towards +X (Blitz
// TurnEntity with a positive yaw turns to the right, seen from above).
inline Mat4 RotationY(float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 r = Identity();
    r.m[0] = c;
    r.m[2] = -s;
    r.m[8] = s;
    r.m[10] = c;
    return r;
}

// View matrix of a camera at `eye` looking at `target`, `up` = (0, 1, 0)-like.
inline Mat4 LookAtLH(const float eye[3], const float target[3], const float up[3]) {
    float z[3] = {target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]};
    const float zl = std::sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    z[0] /= zl;
    z[1] /= zl;
    z[2] /= zl;
    float x[3] = {up[1] * z[2] - up[2] * z[1], up[2] * z[0] - up[0] * z[2], up[0] * z[1] - up[1] * z[0]};
    const float xl = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
    x[0] /= xl;
    x[1] /= xl;
    x[2] /= xl;
    const float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    Mat4 r = Identity();
    r.m[0] = x[0];
    r.m[4] = x[1];
    r.m[8] = x[2];
    r.m[1] = y[0];
    r.m[5] = y[1];
    r.m[9] = y[2];
    r.m[2] = z[0];
    r.m[6] = z[1];
    r.m[10] = z[2];
    r.m[12] = -(x[0] * eye[0] + x[1] * eye[1] + x[2] * eye[2]);
    r.m[13] = -(y[0] * eye[0] + y[1] * eye[1] + y[2] * eye[2]);
    r.m[14] = -(z[0] * eye[0] + z[1] * eye[1] + z[2] * eye[2]);
    return r;
}

// Left-handed perspective with OpenGL's clip z range (-w..w): clip.w = z_eye, so the fog distance of the
// world shaders (clipPos.w) is the eye-space depth, as W-fog needs. `fovY` is the vertical angle in radians.
inline Mat4 PerspectiveLH(float fovY, float aspect, float nearPlane, float farPlane) {
    const float f = 1.0f / std::tan(fovY * 0.5f);
    Mat4 r = {};
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (farPlane + nearPlane) / (farPlane - nearPlane);
    r.m[11] = 1.0f;
    r.m[14] = -2.0f * farPlane * nearPlane / (farPlane - nearPlane);
    return r;
}

} // namespace core
