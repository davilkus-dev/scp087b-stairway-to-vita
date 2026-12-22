#pragma once

// The light of the walls' relief, as the CPU hands it to world_ffp_bump (OB-002, D-188). Plain C++.
//
// The shader takes one point light (`lightPos`) and the model's world matrix, which it uses for the light only (`mvp`
// draws the surface). Both are chosen so that the light is fixed and lies along the wall:
//   * the point is kBumpLightRise above the camera, so far that its direction is the same for every pixel and frame;
//   * the matrix is sheared, y' = y + shearX * x + shearZ * z, which tilts the "up" the shader sees towards one side of
//     the wall. A vertical wall stays where it is (the shear moves points along y only, inside the wall's plane), so
//     the light has no part along its normal: a wall gets no darker however close the camera comes.
//
// lightPos.w is only used to choose the side of the face normal (lightPos - (0, w, 0) - vertex). A wall's normal is
// level, so w does not matter there. For a face that is not level (brick floors and ledges) twice the rise turns the
// normal downwards from every camera position; with w = the rise it would turn one way or the other with the camera,
// and the brightness of such a face would jump.
//
// The header comment of world_ffp_bump.vert still calls the light "a point just above the camera": it is left as it is
// until the shader is next baked, because any change of the source needs a new bake.

#include "core/mat4.h"

namespace core {

constexpr float kBumpLightRise = 1.0e4f;             // world units above the camera
constexpr float kBumpLightW = 2.0f * kBumpLightRise; // lightPos.w

// `world` with the shear applied after it (in world space). Column-major, as Mat4.
inline Mat4 BumpLightModel(const Mat4 &world, float shearX, float shearZ) {
    Mat4 r = world;
    for (int c = 0; c < 4; ++c) {
        r.m[c * 4 + 1] += shearX * world.m[c * 4] + shearZ * world.m[c * 4 + 2];
    }
    return r;
}

} // namespace core
