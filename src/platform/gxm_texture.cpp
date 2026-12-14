#include "platform/gxm_texture.h"

#include <psp2/gxm.h>

#include <cstdint>
#include <cstring>

namespace platform {
namespace {

// Control word 0 of SceGxmTexture, the fields vitaGL's own setters write (third_party/vitaGL/source/utils/gxm_utils.h):
// mip filter bit 9, min filter bits 10-11, mag filter bits 12-13. The first four bytes of the struct are control word 0.
constexpr std::uint32_t kMipFilterBit = 0x00000200u;
constexpr unsigned kMinFilterShift = 10;
constexpr std::uint32_t kMinFilterMask = 0x00000C00u;

static_assert(kMipFilterBit == SCE_GXM_TEXTURE_MIP_FILTER_ENABLED, "the mip filter bit");
static_assert(kAnisotropicMinFilter == SCE_GXM_TEXTURE_FILTER_MIPMAP_POINT, "the value 3 in VitaSDK's names");
static_assert(kPlainMinFilter == SCE_GXM_TEXTURE_FILTER_LINEAR, "trilinear = min filter LINEAR with the mip filter on");
static_assert(sizeof(SceGxmTexture) >= sizeof(std::uint32_t), "control word 0");

} // namespace

AnisotropyResult ApplyAnisotropicMinFilter(void *gxmTexture, unsigned value) {
    SceGxmTexture *texture = static_cast<SceGxmTexture *>(gxmTexture);
    if (texture == nullptr || value < kPlainMinFilter || value > 3 || sceGxmTextureGetType(texture) == SCE_GXM_TEXTURE_LINEAR_STRIDED ||
        sceGxmTextureGetMipmapCount(texture) < 2) {
        return AnisotropyResult::NotApplicable;
    }
    std::uint32_t word0;
    std::memcpy(&word0, texture, sizeof word0);
    // Trilinear: the mip filter on and the min filter LINEAR, or one of the values that this function writes (applying twice, or
    // changing the value of a treated texture, is harmless). A POINT field (0) is not a trilinear texture.
    const unsigned minFilter = (word0 & kMinFilterMask) >> kMinFilterShift;
    if ((word0 & kMipFilterBit) == 0 || minFilter < kPlainMinFilter || minFilter > 3) {
        return AnisotropyResult::NotApplicable;
    }
    word0 = (word0 & ~kMinFilterMask) | ((value << kMinFilterShift) & kMinFilterMask);
    std::memcpy(texture, &word0, sizeof word0);
    return AnisotropyResult::Applied;
}

} // namespace platform
