#pragma once

// Anisotropic filtering of one GXM texture (post-port batch 2, owner request 2026-12-12, TODO C6, D-172). The only place that
// includes <psp2/gxm.h> for it (hard rule 8); the renderer hands over the texture as an opaque pointer.
//
// WHAT IS REAL. vitaGL (pinned a226645) accepts GL_TEXTURE_MAX_ANISOTROPY_EXT only with the value 1 and does nothing with it, so
// the GXM texture is set up here. Sony's own header (PSP2SDK psp2/gxm.h, quoted by the maintainer) names two things that
// VitaSDK's gxm.h leaves nameless: the minification filter value 2 / 3 are ANISO_LINEAR / ANISO_POINT (VitaSDK calls the same
// values MIPMAP_LINEAR / MIPMAP_POINT), and `enum SceGxmTextureAnisoMode { SCE_GXM_TEXTURE_ANISO_DISABLED = 0,
// SCE_GXM_TEXTURE_ANISO_ENABLED = 0x4000 }` is a bit of control word 0 (bit 14, the lowest of VitaSDK's `unk1`). Sony's call is
// sceGxmTextureSetAnisoMode (NID 0xE719CBD4), which VitaSDK's libSceGxm_stub does not export (checked: no such symbol, and the
// NID is not in vita-headers' database), so the bit is set directly. There is NO degree setting: the mode is on or off. The SGX543
// family reports a maximum of 2x anisotropy in Apple's driver (Unreal Engine 4 logs of iOS devices, D-172 item 1), so ENABLED is
// inferred to be 2x on the Vita; its own register is not publicly documented and nothing was measured on it.
//
// SAFETY. Only the texture descriptor in our own memory is touched, never the image data. The candidate (min filter 2 written
// straight into bits 10-11, as vitaGL's own setter does, plus bit 14) is built on a COPY and judged by sceGxmTextureValidate: the
// texture itself is changed only when that passes, so a texture that the GPU interface rejects stays exactly as it was (no fallback
// beyond "unchanged"). On the first Vita run (2026-12-12) validate refused all 29 textures with 0x805B0003 (SCE_GXM_ERROR_INVALID_VALUE);
// DescribeAnisotropyValidation is the logging-only block that finds out which part it objects to.

namespace platform {

enum class AnisotropyResult {
    Enabled,       // min filter ANISO_LINEAR and the anisotropic mode bit are set and the texture validates
    NotApplicable, // null, linear-strided (no mip fields) or fewer than two mip levels: left as it was
    Rejected       // sceGxmTextureValidate refused it: left as it was; `validateCode` is its result
};

// `gxmTexture` is a SceGxmTexture* (vitaGL's, from vglGetGxmTexture) of a texture with a mip chain. Render thread, at load time.
AnisotropyResult EnableTextureAnisotropy(void *gxmTexture, int &validateCode);

// Logging only; changes nothing. Writes into `out` (NUL-terminated, at most `capacity` bytes) lines starting `ANISO-DIAG:` for ONE
// texture: its type, format, size, mip count, data pointer and the four control words; then the result of sceGxmTextureValidate for
// (a) the descriptor as it is, (b) min filter 2 only, (c) bit 14 only, (d) both, each on a copy, for vitaGL's descriptor with all
// its mips, with one mip, and for a descriptor that Sony's own sceGxmTextureInitSwizzledArbitrary makes for the same data; then what
// the SDK's sceGxmTextureSetMinFilter(2) does to a copy, and control word 0 before / after for the combination that is applied.
void DescribeAnisotropyValidation(void *gxmTexture, char *out, unsigned capacity);

} // namespace platform
