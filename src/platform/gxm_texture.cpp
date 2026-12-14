#include "platform/gxm_texture.h"

#include <psp2/gxm.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

// sceGxmTextureSetAnisoMode, NID 0xE719CBD4, imported by the project-local stub (cmake/GxmAnisoImport.cmake). Not declared in
// VitaSDK's gxm.h. Assumed signature: (texture, mode) -> SceGxm error code (0 = success). D-172.
extern "C" int sceGxmTextureSetAnisoMode(SceGxmTexture *texture, unsigned int mode);

namespace platform {
namespace {

// The two mode values that are tried, in this order (maintainer, 2026-12-14): 0x4000 (PSP2SDK's guess for ENABLED, control word 0
// bit 14) and 1. Which of them the function understands, and which bits it sets, is what the Vita log shows.
constexpr unsigned kModes[2] = {0x4000u, 1u};
// Min filter values: 1 is LINEAR; 2 is what VitaSDK calls MIPMAP_LINEAR and PSP2SDK's guess called ANISO_LINEAR.
constexpr unsigned kMinFilterLinear = 1;
constexpr unsigned kMinFilterTwo = 2;
static_assert(kMinFilterLinear == SCE_GXM_TEXTURE_FILTER_LINEAR, "min filter LINEAR is the field value 1");
static_assert(kMinFilterTwo == SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR, "the field value 2");
static_assert(sizeof(SceGxmTexture) == 16, "four control words");

// The four control words, for editing a copy. The min filter field (bits 10-11) is the one vitaGL's own setters write
// (utils/gxm_utils.h).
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
bool Same(const Words &a, const Words &b) {
    return std::memcmp(a.w, b.w, sizeof a.w) == 0;
}
Words WithMinFilter(Words words, unsigned filter) {
    words.w[0] = (words.w[0] & ~0x00000C00u) | ((filter << 10) & 0x00000C00u);
    return words;
}
int Validate(const Words &words) {
    SceGxmTexture texture;
    Write(texture, words);
    return sceGxmTextureValidate(&texture);
}

// What Sony's function does to a copy of the descriptor for one mode value.
struct SonyTry {
    unsigned mode = 0;
    int code = 0;
    Words words{};
    bool changed = false;
};
SonyTry TrySonyMode(const Words &base, unsigned mode) {
    SceGxmTexture copy;
    Write(copy, base);
    SonyTry result;
    result.mode = mode;
    result.code = sceGxmTextureSetAnisoMode(&copy, mode);
    result.words = Read(copy);
    result.changed = !Same(result.words, base);
    return result;
}

} // namespace

AnisotropyResult EnableTextureAnisotropy(void *gxmTexture, AnisotropyReport &report) {
    report = AnisotropyReport{};
    SceGxmTexture *texture = static_cast<SceGxmTexture *>(gxmTexture);
    if (texture == nullptr || sceGxmTextureGetType(texture) == SCE_GXM_TEXTURE_LINEAR_STRIDED ||
        sceGxmTextureGetMipmapCount(texture) < 2) {
        return AnisotropyResult::NotApplicable;
    }
    const Words before = Read(*texture);
    report.word0Before = before.w[0];
    report.word0After = before.w[0];

    // 1. Sony's descriptor: the first mode whose call returns 0 and changes something (on a copy).
    SonyTry sony;
    bool found = false;
    for (unsigned i = 0; i < 2 && !found; ++i) {
        const SonyTry attempt = TrySonyMode(before, kModes[i]);
        if (i == 0) {
            report.code = attempt.code; // reported when nothing is found
        }
        if (attempt.code == 0 && attempt.changed) {
            sony = attempt;
            found = true;
        }
    }
    if (!found) {
        return AnisotropyResult::Rejected;
    }
    report.mode = sony.mode;

    // 2. sceGxmTextureValidate on copies: as Sony made it, then min filter 1, then min filter 2. The first that validates is applied.
    const Words variants[3] = {sony.words, WithMinFilter(sony.words, kMinFilterLinear), WithMinFilter(sony.words, kMinFilterTwo)};
    for (const Words &candidate : variants) {
        if (Validate(candidate) == 0) {
            Write(*texture, candidate);
            report.code = 0;
            report.minFilterWritten = (candidate.w[0] >> 10) & 3u;
            report.word0After = candidate.w[0];
            return AnisotropyResult::Enabled;
        }
    }

    // 3. Nothing validated: Sony's own descriptor is written as it is, WITHOUT validation (test build only; D-172 item 6).
    report.code = Validate(sony.words);
    report.minFilterWritten = (sony.words.w[0] >> 10) & 3u;
    report.word0After = sony.words.w[0];
    Write(*texture, sony.words);
    return AnisotropyResult::EnabledUnvalidated;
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
         static_cast<unsigned>(sceGxmTextureGetType(texture)), static_cast<unsigned>(sceGxmTextureGetFormat(texture)),
         static_cast<unsigned>(sceGxmTextureGetWidth(texture)), static_cast<unsigned>(sceGxmTextureGetHeight(texture)),
         static_cast<unsigned>(sceGxmTextureGetMipmapCount(texture)), sceGxmTextureGetData(texture), base.w[0], base.w[1], base.w[2],
         base.w[3]);
    const auto validateRow = [&](const Words &words) {
        line("validate as-is=0x%08x min1=0x%08x min2=0x%08x\n", static_cast<unsigned>(Validate(words)),
             static_cast<unsigned>(Validate(WithMinFilter(words, kMinFilterLinear))),
             static_cast<unsigned>(Validate(WithMinFilter(words, kMinFilterTwo))));
    };
    line("ANISO-DIAG: vitaGL's descriptor: ");
    validateRow(base);
    for (const unsigned mode : kModes) {
        const SonyTry attempt = TrySonyMode(base, mode);
        line("ANISO-DIAG: sceGxmTextureSetAnisoMode(copy, 0x%x) returned 0x%08x, changed=%d: word0 0x%08x -> 0x%08x word1 0x%08x -> 0x%08x "
             "word2 0x%08x -> 0x%08x word3 0x%08x -> 0x%08x (min filter field %u -> %u): ",
             mode, static_cast<unsigned>(attempt.code), attempt.changed ? 1 : 0, base.w[0], attempt.words.w[0], base.w[1],
             attempt.words.w[1], base.w[2], attempt.words.w[2], base.w[3], attempt.words.w[3], (base.w[0] >> 10) & 3u,
             (attempt.words.w[0] >> 10) & 3u);
        validateRow(attempt.words);
    }
}

} // namespace platform
