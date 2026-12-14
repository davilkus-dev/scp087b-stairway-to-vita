#pragma once

// Anisotropic filtering of one GXM texture (post-port batch 2, owner request 2026-12-12, TODO C6, D-172). The only place that
// includes <psp2/gxm.h> for it (hard rule 8); the renderer hands over the texture as an opaque pointer.
//
// WHAT IS REAL. vitaGL (pinned a226645) accepts GL_TEXTURE_MAX_ANISOTROPY_EXT only with the value 1 and does nothing with it, so
// the GXM texture is set up here. libSceGxm exports sceGxmTextureSetAnisoMode (NID 0xE719CBD4; name and NID from psdevwiki's export
// list of libSceGxm, as given by the maintainer; VitaSDK's libSceGxm_stub.a and vita-headers' database do not have it), imported by a
// project-local stub (cmake/GxmAnisoImport.cmake, cmake/gxm_aniso_imports.yml). Its arguments are ASSUMED to be (texture, mode) and its
// result an SceGxm error code. What is NOT real: PSP2SDK is a community (reverse-engineered) SDK, not Sony's header, so its names
// SCE_GXM_TEXTURE_FILTER_ANISO_LINEAR = 2 and SCE_GXM_TEXTURE_ANISO_ENABLED = 0x4000 are guesses. The first Vita run with those
// guesses (control word 0 bit 14 and min filter 2 written by hand, 2026-12-14) proved it: sceGxmTextureValidate refuses any min filter
// 2 and any bit 14, on vitaGL's descriptor, on a one-mip copy and on a descriptor made by Sony's own initialiser (0x805B0003,
// SCE_GXM_ERROR_INVALID_VALUE). So the bits are no longer written by hand: Sony's own function sets them.
//
// WHAT HAPPENS TO ONE TEXTURE (a deterministic procedure, no runtime switching):
//   1. Sony's function is called on a COPY of the descriptor with the mode 0x4000, then (only if that returned an error or changed
//      nothing) with the mode 1. The first call that returns 0 and changes the descriptor gives "Sony's descriptor".
//   2. sceGxmTextureValidate judges Sony's descriptor as it is, then with min filter LINEAR (1), then with min filter 2, each on a copy.
//      The first that validates is written into the texture: Enabled.
//   3. If NONE validates, Sony's own descriptor (the min filter as vitaGL set it) is written WITHOUT validation:
//      EnabledUnvalidated. THIS IS FOR THE TEST BUILD ONLY (maintainer, 2026-12-14): the owner looks on the Vita whether the hardware
//      shows sharper floors or misbehaves, and the final decision follows his look. It is logged once as such.
//   4. If Sony's function returns an error or changes nothing for both modes the texture stays as it was: Rejected.
// There is NO degree setting known: the mode is on or off (SGX543's maximum is 2x in Apple's driver per Unreal Engine 4 logs of iOS
// devices, D-172 item 1; nothing was measured on the Vita). Only the descriptor in our own memory changes, never the image data.

namespace platform {

enum class AnisotropyResult {
    Enabled,            // Sony's descriptor (possibly with min filter 1 or 2) validates and is written
    EnabledUnvalidated, // nothing validated; Sony's own descriptor is written as it is (test build only)
    NotApplicable,      // null, linear-strided (no mip fields) or fewer than two mip levels: left as it was
    Rejected            // Sony's function failed or changed nothing for both modes: left as it was
};

struct AnisotropyReport {
    int code = 0;                  // Enabled: 0. EnabledUnvalidated: sceGxmTextureValidate's result for Sony's descriptor as it is.
                                   // Rejected: what sceGxmTextureSetAnisoMode returned for the first mode.
    unsigned mode = 0;             // the mode value that made Sony's descriptor (0 when none)
    unsigned minFilterWritten = 0; // the min filter field (bits 10-11) of the written descriptor
    unsigned word0Before = 0;      // control word 0 of the texture before and after
    unsigned word0After = 0;
};

// `gxmTexture` is a SceGxmTexture* (vitaGL's, from vglGetGxmTexture) of a texture with a mip chain. Render thread, at load time.
AnisotropyResult EnableTextureAnisotropy(void *gxmTexture, AnisotropyReport &report);

// Logging only; changes nothing. Writes into `out` (NUL-terminated, at most `capacity` bytes) lines starting `ANISO-DIAG:` for ONE
// texture: its type, format, size, mip count, data pointer and the four control words; the result of sceGxmTextureValidate for
// vitaGL's descriptor as it is, with min filter 1 and with min filter 2; then, for each of the modes 0x4000 and 1, what
// sceGxmTextureSetAnisoMode returns on a copy, control words 0..3 before and after (which bits Sony's own function sets) and the same
// three validate results for that descriptor. Call it BEFORE EnableTextureAnisotropy touches the texture.
void DescribeAnisotropyValidation(void *gxmTexture, char *out, unsigned capacity);

} // namespace platform
