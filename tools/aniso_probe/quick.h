#pragma once

// Round 2 of the anisotropy probe, plain C++ like analysis.h: one texture that answers both questions in one draw (red:
// the level code, green: the row impulse of level 0), in every memory layout and format of the texture unit, with
// control words the probe writes itself. One draw per setting makes a sweep over unknown bits affordable.

#include "analysis.h"

#include <cstdint>
#include <vector>

namespace aniso_probe {

enum class Layout : std::uint32_t {
    Swizzled = 0,
    Linear = 3,
    Tiled = 4,
    SwizzledAny = 5
}; // control word 1, bits 29-31
enum class Format { Dxt1, Dxt5, Rgba8, Pvrtc4, Pvrtc4Two, Etc1 };

struct Kind {
    const char *label;
    Layout layout;
    Format format;
};

// Type 0 is the only layout Apple's SGX543 driver uses for power-of-two textures. vitaGL gives every DXT texture type
// 5, and that is all run 1 measured.
constexpr Kind kKinds[] = {
    {"DXT1, TYPE 5 (GAME)", Layout::SwizzledAny, Format::Dxt1},
    {"DXT1, TYPE 0", Layout::Swizzled, Format::Dxt1},
    {"RGBA8, TYPE 0", Layout::Swizzled, Format::Rgba8},
    {"DXT5, TYPE 0", Layout::Swizzled, Format::Dxt5},
    {"RGBA8, TYPE 5", Layout::SwizzledAny, Format::Rgba8},
    {"RGBA8, TYPE 4 TILED", Layout::Tiled, Format::Rgba8},
    {"RGBA8, TYPE 3 LINEAR", Layout::Linear, Format::Rgba8},
    // The GPU maker's own formats, and ETC1 (the owner's idea).
    {"PVRTC 4BPP, TYPE 0", Layout::Swizzled, Format::Pvrtc4},
    {"PVRTC 4BPP, TYPE 5", Layout::SwizzledAny, Format::Pvrtc4},
    {"PVRTC-II 4BPP, TYPE 0", Layout::Swizzled, Format::Pvrtc4Two},
    {"ETC1, TYPE 0", Layout::Swizzled, Format::Etc1},
};
constexpr int kKindCount = static_cast<int>(sizeof(kKinds) / sizeof(kKinds[0]));

// Tiles are 32 texels wide, linear rows at least 8, PVRTC levels at least 2 x 2 blocks, so those chains stop earlier.
inline int LevelsOf(const Kind &kind) {
    const bool pvrtc = kind.format == Format::Pvrtc4 || kind.format == Format::Pvrtc4Two;
    return kind.layout == Layout::Tiled ? 4 : kind.layout == Layout::Linear || pvrtc ? 6 : kLevelCount;
}

inline std::uint32_t FormatCode(Format format) { // control word 1, bits 24-28; block formats also set word 0, bit 31
    switch (format) {
    case Format::Pvrtc4:
        return 0x01;
    case Format::Pvrtc4Two:
        return 0x03;
    case Format::Etc1:
        return 0x04;
    case Format::Dxt1:
        return 0x05;
    case Format::Dxt5:
        return 0x07;
    case Format::Rgba8:
        break;
    }
    return 0x0c;
}

inline void PutWord(std::uint8_t *out, std::uint32_t word) {
    for (int i = 0; i < 4; ++i) {
        out[i] = static_cast<std::uint8_t>(word >> (8 * i));
    }
}

// One 4 x 4 block with a 5-bit red, green in its first row if line is set. PVRTC blends the two colours of
// neighbouring blocks; here all blocks of a level have the same two, so its pattern is exact too. ETC1 cannot give one
// row another colour: it has the level code only, and the filter shape stays unknown.
inline void PutQuickBlock(std::uint8_t *block, Format format, std::uint32_t red, bool line) {
    if (format == Format::Pvrtc4 || format == Format::Pvrtc4Two) {
        const std::uint32_t opaqueA =
            format == Format::Pvrtc4 ? 1u << 15 : 0u; // PVRTC-II: bit 15 is the hard transition flag
        PutWord(block, line ? 0x000000ffu : 0u);      // two bits per texel: 0 is colour A, 3 is colour B
        PutWord(block + 4, 1u << 31 | red << 26 | 31u << 21 | opaqueA | red << 10);
        return;
    }
    if (format == Format::Etc1) {
        const std::uint8_t bytes[8] = {
            static_cast<std::uint8_t>(red << 3), 0, 0, 0x02, 0, 0, 0, 0}; // differential, no deltas
        for (int i = 0; i < 8; ++i) {
            block[i] = bytes[i];
        }
        return;
    }
    if (format == Format::Dxt5) {
        block[0] = block[1] = 255; // opaque, all alpha indices 0
        block += 8;
    }
    const std::uint32_t high = red << 11 | 63u << 5, low = red << 11; // index 0: with green, index 1: without
    PutWord(block, low << 16 | high);
    PutWord(block + 4, line ? 0x55555500u : 0x55555555u);
}

// Morton order with y in the even bits.
inline std::uint32_t Morton(std::uint32_t x, std::uint32_t y) {
    std::uint32_t index = 0;
    for (std::uint32_t bit = 0; bit < 12; ++bit) {
        index |= (y >> bit & 1u) << (2 * bit) | (x >> bit & 1u) << (2 * bit + 1);
    }
    return index;
}

inline std::uint32_t TexelIndex(Layout layout, std::uint32_t x, std::uint32_t y, std::uint32_t width) {
    if (layout == Layout::Linear) {
        return y * width + x;
    }
    if (layout == Layout::Tiled) {
        return (y / 32 * (width / 32) + x / 32) * 1024 + y % 32 * 32 + x % 32;
    }
    return Morton(x, y);
}

// The whole mip chain as the texture unit reads it.
inline std::vector<std::uint8_t> MakeQuickTexture(const Kind &kind) {
    std::vector<std::uint8_t> out;
    for (int level = 0; level < LevelsOf(kind); ++level) {
        const auto side = static_cast<std::uint32_t>(kTextureSize >> level);
        const auto red = static_cast<std::uint32_t>(level) * 5u; // 5 bits
        const std::size_t base = out.size();
        if (kind.format == Format::Rgba8) {
            out.resize(base + side * side * 4u);
            for (std::uint32_t y = 0; y < side; ++y) {
                for (std::uint32_t x = 0; x < side; ++x) {
                    std::uint8_t *texel = &out[base + TexelIndex(kind.layout, x, y, side) * 4u];
                    texel[0] = static_cast<std::uint8_t>(red << 3 | red >> 2);
                    texel[1] = level == 0 && y % kImpulsePeriod == 0 ? 255 : 0;
                    texel[2] = 0;
                    texel[3] = 255;
                }
            }
            continue;
        }
        const std::uint32_t blocks = side / 4, bytes = kind.format == Format::Dxt5 ? 16 : 8;
        out.resize(base + blocks * blocks * bytes);
        for (std::uint32_t by = 0; by < blocks; ++by) {
            for (std::uint32_t bx = 0; bx < blocks; ++bx) {
                PutQuickBlock(&out[base + Morton(bx, by) * bytes], kind.format, red,
                              level == 0 && by % (kImpulsePeriod / 4) == 0);
            }
        }
    }
    return out;
}

struct Words {
    std::uint32_t w[4];
};

// Repeat, trilinear, no bias, GXM's own values for the rest (compare the "words" lines of run 1).
inline Words MakeWords(const Kind &kind, std::uint32_t address) {
    const auto levels = static_cast<std::uint32_t>(LevelsOf(kind));
    const bool block = kind.format != Format::Rgba8;
    const std::uint32_t log2Side = 8, side = kTextureSize - 1;
    const std::uint32_t size = kind.layout == Layout::Swizzled ? log2Side << 16 | log2Side : side << 12 | side;
    return {{(block ? 0x80000000u : 0u) | 31u << 21 | (levels - 1) << 17 | 1u << 12 | 1u << 10 | 1u << 9,
             static_cast<std::uint32_t>(kind.layout) << 29 | FormatCode(kind.format) << 24 | size, address,
             0x80000000u}};
}

inline void SetFilter(std::uint32_t &word0, std::uint32_t minFilter, std::uint32_t magFilter, std::uint32_t ratio,
                      int bias) {
    word0 = (word0 & ~(0x00000c00u | 0x00003000u | 0x0001c000u | 0x07e00000u)) | minFilter << 10 | magFilter << 12 |
            ratio << 14 | static_cast<std::uint32_t>(31 + bias) << 21;
}

// Type 5 to type 0 for a power-of-two texture: the same bytes, the size as two logarithms.
inline bool ToTypeZero(std::uint32_t &word1) {
    const std::uint32_t width = (word1 >> 12 & 0xfffu) + 1, height = (word1 & 0xfffu) + 1;
    if (word1 >> 29 != 5u || (width & (width - 1)) != 0 || (height & (height - 1)) != 0) {
        return false;
    }
    std::uint32_t log2Width = 0, log2Height = 0;
    while (1u << log2Width < width) {
        ++log2Width;
    }
    while (1u << log2Height < height) {
        ++log2Height;
    }
    word1 = (word1 & 0x1f000000u) | log2Width << 16 | log2Height;
    return true;
}

constexpr int kQuickRatioCount = 3; // kRatios[1..3]: 1.3, 2, 4

inline std::vector<Cell> QuickCells() {
    std::vector<Cell> cells = LodCells();
    for (int r = 1; r <= kQuickRatioCount; ++r) {
        for (int phase = 0; phase < kPhases; ++phase) {
            cells.push_back({kRatios[r], 1.f, 0.f, 130.5f, 128.5f + PhaseOffset(phase)});
        }
    }
    return cells;
}

// From the picture of QuickCells(): channel(cell, 0) is its red, channel(cell, 1) its green, both 0 to 255.
template <typename Channel> Measurement ReadQuick(Channel channel) {
    constexpr int kSquares = kAngleCount * kRatioCount, kKernels = kSquares + 2;
    Measurement m;
    for (int i = 0; i < kSquares; ++i) {
        m.level[i / kRatioCount][i % kRatioCount] = static_cast<float>(channel(i, 0)) / kLevelStep;
    }
    for (int i = 0; i < 2; ++i) {
        m.squareLevel[i] = static_cast<float>(channel(kSquares + i, 0)) / kLevelStep;
    }
    for (int r = 0; r < kQuickRatioCount; ++r) {
        float samples[kPhases];
        for (int i = 0; i < kPhases; ++i) {
            const int green = channel(kKernels + r * kPhases + i, 1);
            samples[i] = green < 4 ? 0.f : static_cast<float>(green) / 255.f; // ETC1 lifts black to 2
        }
        m.majorV[r + 1] = MeasureKernel(samples);
    }
    return m;
}

// The largest difference in chosen level or filter shape, up or down: did a setting do anything at all?
inline float LargestChange(const Measurement &a, const Measurement &b) {
    float change = 0.f;
    for (int i = 0; i < kAngleCount * kRatioCount; ++i) {
        change = std::fmax(
            change, std::fabs(a.level[i / kRatioCount][i % kRatioCount] - b.level[i / kRatioCount][i % kRatioCount]));
    }
    for (int i = 0; i < 2; ++i) {
        change = std::fmax(change, std::fabs(a.squareLevel[i] - b.squareLevel[i]));
    }
    for (int r = 1; r <= kQuickRatioCount; ++r) {
        change = std::fmax(change, std::fabs(a.majorV[r].peak - b.majorV[r].peak));
    }
    return change;
}

struct SweepBit {
    int word, bit;
};

// The bits whose meaning is unknown or unused for a plain power-of-two 2D texture. Left out: sizes, format, type, the
// data address, address modes, filters, level count. Of the palette address (word 3) only bits 0-13, which stay inside
// the probe's own block of memory.
inline std::vector<SweepBit> SweepBits(Layout layout) {
    std::vector<SweepBit> bits;
    for (int bit : {0, 1, 2, 27, 28, 29, 30}) {
        bits.push_back({0, bit});
    }
    if (layout == Layout::Swizzled) {
        for (int bit : {4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 21, 22, 23}) {
            bits.push_back({1, bit});
        }
    }
    bits.push_back({2, 0});
    bits.push_back({2, 1});
    for (int bit = 0; bit < 14; ++bit) {
        bits.push_back({3, bit});
    }
    for (int bit : {26, 27, 31}) {
        bits.push_back({3, bit});
    }
    return bits;
}

} // namespace aniso_probe
