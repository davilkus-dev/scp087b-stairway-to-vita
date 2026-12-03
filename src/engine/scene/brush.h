#pragma once

// Blitz3D brush data and the brush rules (M3 step 3.3). Plain C++ with no GL: textures and meshes are only
// pointers to `render::` objects that the renderer dereferences.
//
// Ported from reference/blitz3d/blitz3d/brush.cpp (Brush::Brush(a, b) 58-80, setters 100-136, getBlend 150-188) and
// texture.cpp (transparent 50-52, matrix 169-182, default blend 47). Two textures per brush (the world programs have
// two stages), not eight: a texture in a higher slot is rejected when it is set.

#include <cstdint>

namespace render {
struct Texture;
struct Mesh;
} // namespace render

namespace scene {

constexpr int kBrushTextures = 2;

// gxscene.h:33-42 (EntityFX bits). The baked world programs implement FULLBRIGHT, NOFOG and DOUBLESIDED; the other
// bits are carried and logged by the renderer once (D-133, D-135).
constexpr int kFxFullbright = 0x0001;
constexpr int kFxVertexColor = 0x0002;
constexpr int kFxFlatShaded = 0x0004;
constexpr int kFxNoFog = 0x0008;
constexpr int kFxDoubleSided = 0x0010;
constexpr int kFxVertexAlpha = 0x0020;
constexpr int kFxAlphaTest = 0x2000;
constexpr int kFxCondLight = 0x4000;
constexpr int kFxEmissive = 0x8000;

// gxscene.h:45-50.
constexpr int kBlendReplace = 0;
constexpr int kBlendAlpha = 1;
constexpr int kBlendMultiply = 2;
constexpr int kBlendAdd = 3;
constexpr int kBlendMultiply2 = 5;

// One texture of a brush as the renderer needs it: the GPU texture, the texture stage blend and flags (Texture::
// getBlend / getFlags), and the texture matrix (Texture::getMatrix) already as the two rows of world_ffp.vert:
// u' = dot((u, v, 1), uvU), v' = dot((u, v, 1), uvV).
struct TexState {
    const render::Texture *gpu = nullptr; // null: no texture in this slot (Blitz: no canvas)
    std::uint8_t blend = kBlendMultiply;  // texture.cpp:47
    bool alpha = false;                   // CANVAS_TEX_ALPHA (stage alpha op MODULATE; a mask texture counts)
    bool transparent = false;             // ALPHA && !MASK (texture.cpp:50-52)
    bool mask = false;                    // CANVAS_TEX_MASK: Blitz would switch the alpha test on (not baked)
    bool uv1 = false;                     // the stage reads UV set 1 (mesh surface records only)
    bool hasMatrix = false;               // texture.cpp:170 (mat_used): a matrix is applied
    bool mipmapped = true;                // CANVAS_TEX_MIPMAP: false samples level 0 only (M3 step 3.6, D-138)
    float uvU[3] = {1, 0, 0};
    float uvV[3] = {0, 1, 0};
};

struct BrushData {
    float color[3] = {1, 1, 1}; // brush.cpp:20
    float alpha = 1;
    float shininess = 0;
    int blend = 0; // Brush::Rep::blend: 0 = none given (brush.cpp:17)
    int fx = 0;
    TexState tex[kBrushTextures];
};

// brush.cpp:58-80, Brush( a, b ): `a` is the surface brush, `b` the entity (render) brush.
BrushData CombineBrushes(const BrushData &a, const BrushData &b);

// brush.cpp:150-188, Brush::getBlend(): the blend the brush really renders with, 0..3. `fx` of the brush is not
// modified (Blitz also sets FX_ALPHATEST from the first texture's mask flag there; see TexState::mask).
int EffectiveBlend(const BrushData &b);

// texture.cpp:172-181 matrix rows: rotation `rot` (radians), scale (sx, sy), translation (tx, ty).
void TextureMatrixRows(float rot, float sx, float sy, float tx, float ty, float (&uvU)[3], float (&uvV)[3]);

// gxscene.cpp:307-310 / 353-354: (int(r * 255) << 16) | (int(g * 255) << 8) | int(b * 255) with C truncation. The
// input is 0..1; there is NO clamp, so a component outside 0..255 spills into the next-higher byte
// (docs/ARCHITECTURE.md, "Ambient packing"). The float to int conversion saturates at the int limits (the original
// is undefined there; no value of the game gets near).
std::uint32_t PackRgb(float r, float g, float b);
// The three low bytes of a packed colour as 0..1 (Direct3D reads D3DRENDERSTATE_AMBIENT / FOGCOLOR as 0xAARRGGBB).
void UnpackRgb(std::uint32_t packed, float (&rgb)[3]);

} // namespace scene
