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
    std::uint8_t anisotropyFilter = 0; // D-172: 0 = not treated; else the min filter value that EnableTextureAnisotropy wrote (1 = none, 2, 3)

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

// Anisotropic filtering of one 3D texture that has a mip chain, the galaxy-vita method (post-port batch 2, D-172): the min filter field
// of vitaGL's own GXM descriptor of the texture gets `value` (platform::kAnisotropicMinFilter in the release; the debug toggle also uses
// platform::kPlainMinFilter and 2; platform/gxm_texture.h; no bit 14, no validate). NotApplicable: a 2D image, a single level, or a
// texture that is not trilinear; nothing changes. Binds the texture on unit 0 and records `value` in texture.anisotropyFilter.
// vitaGL rewrites the min filter whenever the same texture is uploaded or its filter is set again, so this is called after the upload
// and again after such a rewrite (ResourceSet::SwitchLanguage; ReapplyBoundTextureAnisotropy below). Render thread.
enum class AnisotropyStatus { Applied, NotApplicable };
AnisotropyStatus EnableTextureAnisotropy(Texture &texture, unsigned value);
// The same for the texture that is bound to unit 0 right now (no record): used right after a glTexParameteri of its min filter.
void ReapplyBoundTextureAnisotropy(unsigned value);

} // namespace render
