#include "platform/gxm_texture.h"

#include <psp2/gxm.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace platform {
namespace {

// Control word 0 of SceGxmTexture, bit 14: SCE_GXM_TEXTURE_ANISO_ENABLED = 0x00004000 (PSP2SDK). In VitaSDK's bit-field view it is
// the lowest bit of `unk1`, after mag_filter (bits 12-13). The first four bytes of the struct are control word 0.
constexpr std::uint32_t kAnisoEnabled = 0x00004000u;
// PSP2SDK's name for the filter value 2 is SCE_GXM_TEXTURE_FILTER_ANISO_LINEAR; VitaSDK's is ..._MIPMAP_LINEAR (the same 0x2).
constexpr unsigned kAnisoLinear = SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR;
static_assert(kAnisoLinear == 2, "the minification filter value that PSP2SDK calls ANISO_LINEAR");
static_assert(sizeof(SceGxmTexture) == 16, "four control words");

// The four control words, for editing a copy. The fields are the ones vitaGL's own setters write (utils/gxm_utils.h):
// min filter bits 10-11, mip filter bit 9, mip count - 1 in bits 17-20.
struct Words {
    std::uint32_t w[4];
};
Words Read(const SceGxmTexture &texture) {
    Words words;
    std::memcpy(words.w, &texture, sizeof words.w);
    return words;
}
void Write(SceGxmTexture &texture, const Words &words) {
    std::memcpy(&texture, words.w, sizeof words.w);
}
// The one combination that is applied (D-172, 2026-12-14): min filter 2 written straight into bits 10-11, as vitaGL's own
// vglSetTexMinFilter does (the SDK setter's own argument checking is out of the picture), and the anisotropic mode bit. The mip
// filter bit and the mag filter stay as vitaGL set them.
Words WithMinFilter(Words words, unsigned filter) {
    words.w[0] = (words.w[0] & ~0x00000C00u) | ((filter << 10) & 0x00000C00u);
    return words;
}
Words WithAnisoBit(Words words) {
    words.w[0] |= kAnisoEnabled;
    return words;
}
Words WithAniso(Words words) {
    return WithAnisoBit(WithMinFilter(words, kAnisoLinear));
}
// One mip level and no mip filtering: what a texture without a chain looks like to validate.
Words WithOneMip(Words words) {
    words.w[0] = (words.w[0] & ~(0xFu << 17) & ~0x00000200u) | (((1u - 1u) & 0xFu) << 17);
    return words;
}
int Validate(const Words &words) {
    SceGxmTexture texture;
    Write(texture, words);
    return sceGxmTextureValidate(&texture);
}

} // namespace

AnisotropyResult EnableTextureAnisotropy(void *gxmTexture, int &validateCode) {
    validateCode = 0;
    SceGxmTexture *texture = static_cast<SceGxmTexture *>(gxmTexture);
    if (texture == nullptr || sceGxmTextureGetType(texture) == SCE_GXM_TEXTURE_LINEAR_STRIDED ||
        sceGxmTextureGetMipmapCount(texture) < 2) {
        return AnisotropyResult::NotApplicable;
    }
    const Words before = Read(*texture);
    const Words candidate = WithAniso(before);
    validateCode = Validate(candidate); // the candidate is judged on a copy: the texture itself is touched only when it passes
    if (validateCode != 0) {
        return AnisotropyResult::Rejected;
    }
    Write(*texture, candidate);
    return AnisotropyResult::Enabled;
}

void DescribeAnisotropyValidation(void *gxmTexture, char *out, unsigned capacity) {
    if (out == nullptr || capacity == 0) {
        return;
    }
    out[0] = '\0';
    const SceGxmTexture *texture = static_cast<const SceGxmTexture *>(gxmTexture);
    if (texture == nullptr) {
        return;
    }
    const Words base = Read(*texture);
    const unsigned mips = sceGxmTextureGetMipmapCount(texture);
    const unsigned width = sceGxmTextureGetWidth(texture), height = sceGxmTextureGetHeight(texture);
    unsigned used = 0;
    const auto line = [&](const char *format, auto... args) {
        if (used + 1 < capacity) {
            const int n = std::snprintf(out + used, capacity - used, format, args...);
            if (n > 0) {
                used += static_cast<unsigned>(n) < capacity - used ? static_cast<unsigned>(n) : capacity - used - 1;
            }
        }
    };
    line("ANISO-DIAG: texture type=0x%08x format=0x%08x %ux%u mips=%u data=%p word0=0x%08x word1=0x%08x word2=0x%08x word3=0x%08x\n",
         static_cast<unsigned>(sceGxmTextureGetType(texture)), static_cast<unsigned>(sceGxmTextureGetFormat(texture)), width, height,
         mips, sceGxmTextureGetData(texture), base.w[0], base.w[1], base.w[2], base.w[3]);
    // Each row: validate of the descriptor as it is, with min filter 2 only, with bit 14 only, with both (the applied one).
    const auto row = [&](const char *what, const Words &words) {
        line("ANISO-DIAG: %s: validate none=0x%08x min2=0x%08x bit14=0x%08x both=0x%08x\n", what, static_cast<unsigned>(Validate(words)),
             static_cast<unsigned>(Validate(WithMinFilter(words, kAnisoLinear))), static_cast<unsigned>(Validate(WithAnisoBit(words))),
             static_cast<unsigned>(Validate(WithAniso(words))));
    };
    row("vitaGL's descriptor, all mips", base);
    row("vitaGL's descriptor, mip count 1 and the mip filter bit cleared", WithOneMip(base));
    // A descriptor that Sony's own initialiser makes for the same data, format, size and mips (the filters and address modes copied
    // from vitaGL's): does validate accept THAT? If it does and vitaGL's is refused, the refusal is vitaGL's descriptor, not the mode.
    {
        SceGxmTexture twin;
        const int init = sceGxmTextureInitSwizzledArbitrary(&twin, sceGxmTextureGetData(texture), sceGxmTextureGetFormat(texture), width,
                                                            height, mips);
        Words twinWords = Read(twin);
        twinWords.w[0] = (twinWords.w[0] & ~0x00003FFFu) | (base.w[0] & 0x00003FFFu);
        line("ANISO-DIAG: Sony-initialised twin (sceGxmTextureInitSwizzledArbitrary returned 0x%08x, word0=0x%08x word1=0x%08x word2=0x%08x "
             "word3=0x%08x):",
             static_cast<unsigned>(init), twinWords.w[0], twinWords.w[1], twinWords.w[2], twinWords.w[3]);
        line(" validate none=0x%08x min2=0x%08x bit14=0x%08x both=0x%08x\n", static_cast<unsigned>(Validate(twinWords)),
             static_cast<unsigned>(Validate(WithMinFilter(twinWords, kAnisoLinear))), static_cast<unsigned>(Validate(WithAnisoBit(twinWords))),
             static_cast<unsigned>(Validate(WithAniso(twinWords))));
    }
    // What the SDK's own setter does with the value 2 (on a copy), and the word that is applied.
    {
        SceGxmTexture copy = *texture;
        const int set = sceGxmTextureSetMinFilter(&copy, SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR);
        const Words after = Read(copy);
        line("ANISO-DIAG: sceGxmTextureSetMinFilter(2) on a copy returned 0x%08x: word0 0x%08x -> 0x%08x (min filter field now %u); "
             "applied candidate word0 0x%08x -> 0x%08x\n",
             static_cast<unsigned>(set), base.w[0], after.w[0], static_cast<unsigned>((after.w[0] >> 10) & 3u), base.w[0],
             WithAniso(base).w[0]);
    }
}

} // namespace platform
