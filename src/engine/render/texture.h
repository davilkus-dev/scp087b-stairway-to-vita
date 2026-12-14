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
#include "platform/gxm_texture.h"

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

    bool anisotropic = false; // D-172: EnableTextureAnisotropy succeeded

    bool Valid() const { return id != 0; }
    bool Is2dImage() const { return (flags & assets::kTexFlagImage2d) != 0; }
};

// Decodes `data` (the entry's stored bytes) and uploads it. False with `error` set (a ParseStatus text, or
// "glGenTextures failed") on failure; nothing is created then.
bool CreateTexture(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, Texture &out,
                   const char *&error);
void DestroyTexture(Texture &texture);

// Anisotropic filtering of one 3D texture that has a mip chain (post-port batch 2, D-172). vitaGL ignores GL_TEXTURE_MAX_ANISOTROPY_EXT
// (it accepts only 1), so the texture's GXM descriptor is set through platform/gxm_texture.h: Sony's own sceGxmTextureSetAnisoMode on a
// copy, judged by sceGxmTextureValidate; if nothing validates, Sony's descriptor is written unvalidated (TEST BUILD ONLY, D-172 item 6).
// On or off only: the hardware chooses the ratio. NotApplicable: a 2D image or a single level; Rejected: Sony's function failed or changed
// nothing and the texture is as it was. Render thread (binds the texture on unit 0).
enum class AnisotropyStatus { Enabled, EnabledUnvalidated, NotApplicable, Rejected };
using AnisotropyReport = platform::AnisotropyReport;
AnisotropyStatus EnableTextureAnisotropy(Texture &texture, AnisotropyReport &report);
// Logging only (D-172, 2026-12-14): the `ANISO-DIAG:` lines of platform::DescribeAnisotropyValidation for one texture (the first one
// that gets the treatment, before it is touched), written into `out`. Binds the texture on unit 0; changes nothing.
void DescribeTextureAnisotropy(const Texture &texture, char *out, unsigned capacity);

// Binds to texture unit 0 (GL_TEXTURE0).
void BindTexture(const Texture &texture);

} // namespace render
