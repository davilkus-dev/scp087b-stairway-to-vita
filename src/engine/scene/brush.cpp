#include "engine/scene/brush.h"

#include <cmath>
#include <limits>

namespace scene {

BrushData CombineBrushes(const BrushData &a, const BrushData &b) {
    BrushData r = a;
    // brush.cpp:61 colour is multiplied component by component, 63 alpha, 64 shininess added.
    r.color[0] = a.color[0] * b.color[0];
    r.color[1] = a.color[1] * b.color[1];
    r.color[2] = a.color[2] * b.color[2];
    r.alpha = a.alpha * b.alpha;
    r.shininess = a.shininess + b.shininess;
    if (b.blend != 0) { // brush.cpp:66
        r.blend = b.blend;
    }
    r.fx = a.fx | b.fx;                        // brush.cpp:68
    for (int k = 0; k < kBrushTextures; ++k) { // brush.cpp:72-77
        if (b.tex[k].gpu != nullptr) {
            r.tex[k] = b.tex[k];
        }
    }
    return r;
}

int EffectiveBlend(const BrushData &b) {
    int maxTex = 0; // brush.cpp:131-134
    for (int k = 0; k < kBrushTextures; ++k) {
        if (b.tex[k].gpu != nullptr) {
            maxTex = k + 1;
        }
    }
    if (b.blend != 0) { // brush.cpp:168
        if (b.blend != kBlendAlpha) {
            return b.blend;
        }
        for (int k = 0; k < maxTex; ++k) {
            if (b.tex[k].transparent) {
                return kBlendAlpha;
            }
        }
    } else if (maxTex == 1 && b.tex[0].transparent) { // brush.cpp:177 single transparent texture
        return kBlendAlpha;
    }
    if ((b.fx & kFxVertexAlpha) != 0 || b.alpha < 1) { // brush.cpp:183 vertex alpha or entity alpha
        return kBlendAlpha;
    }
    return kBlendReplace;
}

void TextureMatrixRows(float rot, float sx, float sy, float tx, float ty, float (&uvU)[3], float (&uvV)[3]) {
    const float c = cosf(rot), s = sinf(rot);
    // texture.cpp:173-178 fill elements[row][col]; gxscene.cpp:499-502 copies them into the D3D matrix
    // (_11 = e[0][0], _12 = e[0][1], _21 = e[1][0], _22 = e[1][1], _31 = e[2][0], _32 = e[2][1]) and D3D maps
    // u' = u _11 + v _21 + _31, v' = u _12 + v _22 + _32.
    const float e00 = c * sx, e10 = s * sx, e01 = -s * sy, e11 = c * sy, e20 = tx, e21 = ty;
    uvU[0] = e00;
    uvU[1] = e10;
    uvU[2] = e20;
    uvV[0] = e01;
    uvV[1] = e11;
    uvV[2] = e21;
}

namespace {

// C float to int conversion (truncation toward zero), saturating where C is undefined.
std::int32_t TruncToInt(float f) {
    if (!(f > -2147483648.0f)) {
        return std::numeric_limits<std::int32_t>::min(); // also NaN
    }
    if (f >= 2147483648.0f) {
        return std::numeric_limits<std::int32_t>::max();
    }
    return static_cast<std::int32_t>(f);
}

} // namespace

std::uint32_t PackRgb(float r, float g, float b) {
    // Shifts are done on unsigned values: the same bits as the original's int arithmetic (two's complement).
    const std::uint32_t ur = static_cast<std::uint32_t>(TruncToInt(r * 255.0f));
    const std::uint32_t ug = static_cast<std::uint32_t>(TruncToInt(g * 255.0f));
    const std::uint32_t ub = static_cast<std::uint32_t>(TruncToInt(b * 255.0f));
    return (ur << 16) | (ug << 8) | ub;
}

void UnpackRgb(std::uint32_t packed, float (&rgb)[3]) {
    rgb[0] = static_cast<float>((packed >> 16) & 255u) / 255.0f;
    rgb[1] = static_cast<float>((packed >> 8) & 255u) / 255.0f;
    rgb[2] = static_cast<float>(packed & 255u) / 255.0f;
}

} // namespace scene
