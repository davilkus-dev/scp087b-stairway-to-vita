#pragma once

// Anisotropic filtering of one GXM texture, the galaxy-vita method (post-port batch 2, owner request 2026-12-12, TODO C6, D-172).
// The only place that includes <psp2/gxm.h> for it (hard rule 8); the renderer hands over vitaGL's own GXM texture as an opaque pointer.
//
// WHAT IS KNOWN. vitaGL (pinned a226645) accepts GL_TEXTURE_MAX_ANISOTROPY_EXT only with the value 1 and does nothing with it. The
// system API has no way in: sceGxmTextureValidate rejects the min filter value 2 and bit 14 on every descriptor (the owner's ANISO-DIAG
// run), and the export sceGxmTextureSetAnisoMode is not in firmware 3.65 (crash dump). What the Super Mario Galaxy Vita port
// (CBOC-Vita-Lab/galaxy-vita, the maintainer's GitHub code search) does on a console instead: its patched vitaGL's
// vglSetAnisotropicFilter(f) gives a TRILINEAR texture (minification LINEAR with the mip filter on) the minification filter value
// f = 2 or 3 instead, the values VitaSDK names MIPMAP_LINEAR / MIPMAP_POINT, "believed to be the hardware's anisotropic modes";
// no bit 14, no sceGxmTextureValidate (vitaGL builds descriptors by hand and never calls it). Their quality table marks 3 ("the
// hardware's top mode") as proven on a console: free at 960x544. NOT measured or seen by this project: the owner's look decides.
//
// WHAT THIS DOES. For a texture that is not linear-strided, has at least two mip levels and is trilinear (min filter field 1 and the
// mip filter bit set), the min filter field of control word 0 (bits 10-11, the field vitaGL's own vglSetTexMinFilter writes) is set
// to the requested value: kAnisotropicMinFilter in the release. Nothing else is touched: the mip filter bit, the mag filter and the
// image data stay as they are. The release value is one constant (3; 2 is the documented alternative if 3 looks wrong); no runtime
// switch in the release. The DEBUG toggle (debug mode only, D-172 item 6) re-applies 1 (vitaGL's normal trilinear), 2 or 3 to the
// treated textures; a texture whose field already holds one of the three is accepted again, so the value can be changed freely.
//
// vitaGL REWRITES the field from its own `tex->min_filter` on glTexParameteri, glTexImage2D / glCompressedTexImage2D /
// glGenerateMipmap and on the fixed-function draw path (ffp.c, never used: rule 7); its custom-shader draw path writes it only for a
// texture that a sampler object overrode (none is used). So the value is applied after the upload and again after anything that
// uploads or sets the filter of the same texture again (ResourceSet::SwitchLanguage, the base-level-only draw): D-172 item 3.

namespace platform {

// The minification filter value of the release (SCE_GXM_TEXTURE_FILTER_MIPMAP_POINT in VitaSDK's names). 2 (MIPMAP_LINEAR) is the alternative.
constexpr unsigned kAnisotropicMinFilter = 3;
// vitaGL's normal value for a trilinear texture (SCE_GXM_TEXTURE_FILTER_LINEAR): "none" of the debug toggle.
constexpr unsigned kPlainMinFilter = 1;

enum class AnisotropyResult {
    Applied,      // the min filter field of the descriptor now holds the requested value
    NotApplicable // null, linear-strided, fewer than two mip levels, or not trilinear: the descriptor is untouched
};

// `gxmTexture` is a SceGxmTexture* (vitaGL's, from vglGetGxmTexture of the bound texture). Render thread; at load time or right after
// vitaGL rewrote the filter of that texture.
// `value` is 1 (kPlainMinFilter), 2 or 3 (anything else is NotApplicable).
AnisotropyResult ApplyAnisotropicMinFilter(void *gxmTexture, unsigned value);

} // namespace platform
