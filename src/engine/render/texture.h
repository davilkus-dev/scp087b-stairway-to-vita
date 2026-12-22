#pragma once

// A GPU texture made from a `texture` pack entry (type 1; D-125). vitaGL calls live in texture.cpp
// only (layering rule 8). Everything happens at load time: CreateTexture uploads every stored mip
// level, nothing allocates while a frame is drawn.
//
// Sampler state (set before the upload, because vitaGL decides from the minification filter whether
// the chain is used):
//  - 3D textures (texture flag 0x8000 clear): minification LINEAR_MIPMAP_LINEAR (trilinear) when the
//    entry stores a chain, LINEAR for a single level; magnification LINEAR. Wrap REPEAT, except
//    CLAMP_TO_EDGE on S when flag 16 is set and on T when flag 32 is set (Blitz clamp u / clamp v).
//  - 2D images (flag 0x8000, one level): NEAREST both ways, CLAMP_TO_EDGE. Blitz DrawImage is an
//    unfiltered copy, and the project's earlier test S-2 on the Vita showed nearest is the right
//    match (D-134 item 1).

#include "engine/assets/texture_entry.h"

#include <cstdint>
#include <vitaGL.h>

namespace render {

struct Texture {
    GLuint id = 0;
    std::uint16_t width = 0; // level 0
    std::uint16_t height = 0;
    std::uint8_t mipCount = 0;
    std::uint16_t flags = 0; // the entry's flags (assets::kTexFlag*)
    assets::TextureFormat format = assets::TextureFormat::Dxt1;
    std::uint32_t diskBytes = 0; // stored entry bytes
    std::uint32_t gpuBytes = 0;  // estimated payload (gpu_sizes.h)
    bool lodBiased = false;      // D-173: EnableTextureLodBias treated it (a replacement texture of the language switch gets the bias again)
    // OB-002 (D-183): a surface whose only texture is this one is drawn with world_ffp_bump and this normal map (null:
    // flat), read at (u, v * bumpScaleV + bumpOffsetV). Set once by ResourceSet::SetNormalMap; points into the same
    // set. The brush colour of such a surface is scaled by bumpTone, and its light leans by bumpShearX / Z
    // (core/bump_light.h, D-188).
    const Texture *normalMap = nullptr;
    float bumpScaleV = 1.0f, bumpOffsetV = 0.0f, bumpStrength = 0.0f;
    float bumpTone = 1.0f, bumpShearX = 0.0f, bumpShearZ = 0.0f;

    bool Valid() const { return id != 0; }
    bool Is2dImage() const { return (flags & assets::kTexFlagImage2d) != 0; }
};

// Decodes `data` (the entry's stored bytes) and uploads it. False with `error` set (a ParseStatus text, or
// "glGenTextures failed") on failure; nothing is created then.
bool CreateTexture(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, Texture &out,
                   const char *&error);
void DestroyTexture(Texture &texture);

// Binds to texture unit 0 (GL_TEXTURE0).
void BindTexture(const Texture &texture);

// A small NEGATIVE texture LOD bias on the 3D textures that have a mip chain (post-port batch 2, D-173; owner request 2026-12-14): GXM cannot
// sample anisotropically (D-172), so floors and walls at grazing angles are sharpened by choosing a finer mip level. vitaGL's
// `glTexParameteri(GL_TEXTURE_LOD_BIAS, n)` stores the integer n (plus 31) in the texture's own state AND in the descriptor's 6-bit lod_bias
// field, and writes it again from that state on every upload and filter change, so the value sticks without any re-apply. The unit is the
// FIELD's: one step is 1/8 of a mip level (Vita3K reads the field as (lod_bias - 31) / 8; the pinned vitaGL adds no scale).
constexpr int kLodBiasStepsPerLevel = 8;
// The value, locked by the owner's Vita A/B of 2026-12-14 (0, -0.25, -0.5, -0.75 compared at one spot: -0.5 looked best, -0.75 starts to shimmer):
// -4 steps = -0.5 mip level, the only value (D-173).
constexpr int kReleaseLodBiasSteps = -4;
// NotApplicable: a 2D image or a single level; nothing changes. Binds the texture on unit 0 and records `lodBiased`. Render thread.
enum class LodBiasStatus { Applied, NotApplicable };
LodBiasStatus EnableTextureLodBias(Texture &texture);

} // namespace render
