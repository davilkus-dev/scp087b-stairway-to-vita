#include "platform/gxm_texture.h"

#include <psp2/gxm.h>

#include <cstdint>
#include <cstring>

namespace platform {
namespace {

// Control word 0 of SceGxmTexture, bit 14: SCE_GXM_TEXTURE_ANISO_ENABLED = 0x00004000 (PSP2SDK). In VitaSDK's bit-field view it is
// the lowest bit of `unk1`, after mag_filter (bits 12-13). The first four bytes of the struct are control word 0.
constexpr std::uint32_t kAnisoEnabled = 0x00004000u;
// PSP2SDK's name for the filter value 2 is SCE_GXM_TEXTURE_FILTER_ANISO_LINEAR; VitaSDK's is ..._MIPMAP_LINEAR (the same 0x2).
constexpr SceGxmTextureFilter kAnisoLinear = SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR;
static_assert(kAnisoLinear == 2, "the minification filter value that PSP2SDK calls ANISO_LINEAR");
static_assert(sizeof(SceGxmTexture) == 16, "four control words");

} // namespace

AnisotropyResult EnableTextureAnisotropy(void *gxmTexture, int &validateCode) {
    validateCode = 0;
    SceGxmTexture *texture = static_cast<SceGxmTexture *>(gxmTexture);
    if (texture == nullptr || sceGxmTextureGetType(texture) == SCE_GXM_TEXTURE_LINEAR_STRIDED ||
        sceGxmTextureGetMipmapCount(texture) < 2) {
        return AnisotropyResult::NotApplicable;
    }
    const SceGxmTexture before = *texture;
    sceGxmTextureSetMinFilter(texture, kAnisoLinear);
    std::uint32_t word0 = 0;
    std::memcpy(&word0, texture, sizeof word0);
    word0 |= kAnisoEnabled;
    std::memcpy(texture, &word0, sizeof word0);
    validateCode = sceGxmTextureValidate(texture);
    if (validateCode != 0) {
        *texture = before; // rejected: exactly as it was
        return AnisotropyResult::Rejected;
    }
    return AnisotropyResult::Enabled;
}

} // namespace platform
