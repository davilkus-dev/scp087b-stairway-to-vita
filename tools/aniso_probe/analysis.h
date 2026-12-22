#pragma once

// The measuring part of the anisotropy probe, plain C++ (no Vita headers), so that tests/test_aniso_probe.py can run it
// on the host against simulated texture units.
//
// Idea: small cells of 8 x 8 pixels, each with an exact, constant texture footprint (no perspective). One pixel of each
// cell is read back. Two kinds of DXT1 textures answer the two questions that a picture cannot answer:
//   * level code: every mip level has its own flat red, so the pixel says which level of detail the unit chose;
//   * impulse: level 0 is black but for one white row (or column) in 32, all other levels are black. Moving the sample
//   point
//     over it in quarter texels draws the filter kernel of the unit itself. One bilinear tap is one triangle. N taps
//     along the long axis are N triangles, so (area / peak) counts them.
// Real anisotropic filtering picks a finer level only for stretched footprints AND takes several taps. A finer level
// with one tap is only a LOD change (it shimmers), a finer level for square footprints too is only a bias.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace aniso_probe {

constexpr int kTextureSize = 256;
constexpr int kLevelCount = 7; // 256 .. 4 texels (vitaGL cannot upload smaller DXT levels safely, D-175)
constexpr int kCell = 8;
constexpr int kGrid = 32;
constexpr int kTarget = kCell * kGrid;
constexpr int kSamplePixel = 3; // the pixel of a cell that is read
constexpr int kImpulsePeriod = 32;
constexpr int kPhases = 128;         // quarter texels over one period
constexpr float kLevelStep = 41.17f; // 8-bit red per level: 5-bit code 5 * level

struct Cell {
    float major; // texels per pixel along the long axis (screen y)
    float minor; // texels per pixel along the short axis (screen x)
    float angle; // degrees; 0: the long axis is the texture's v, 90: its u
    float u, v;  // texel position of the sampled pixel's centre
};

struct Vertex {
    float x, y, z, u, v; // pixels (y down) and texture coordinates
};

// ---- textures
// -----------------------------------------------------------------------------------------------------------

enum class Pattern { LevelCode, ImpulseRow, ImpulseColumn };

inline void PutBlock(std::vector<std::uint8_t> &out, std::uint16_t c0, std::uint16_t c1,
                     const std::uint8_t (&rows)[4]) {
    out.push_back(static_cast<std::uint8_t>(c0 & 0xff));
    out.push_back(static_cast<std::uint8_t>(c0 >> 8));
    out.push_back(static_cast<std::uint8_t>(c1 & 0xff));
    out.push_back(static_cast<std::uint8_t>(c1 >> 8));
    out.insert(out.end(), rows, rows + 4);
}

// One DXT1 level, blocks in reading order.
inline std::vector<std::uint8_t> MakeLevel(Pattern pattern, int level) {
    const int blocks = (kTextureSize >> level) / 4;
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(blocks * blocks * 8));
    for (int by = 0; by < blocks; ++by) {
        for (int bx = 0; bx < blocks; ++bx) {
            if (pattern == Pattern::LevelCode) {
                const std::uint8_t rows[4] = {0, 0, 0, 0};
                PutBlock(out, static_cast<std::uint16_t>((level * 5) << 11), 0, rows);
                continue;
            }
            // Index 0 is white, index 1 is black.
            std::uint8_t rows[4] = {0x55, 0x55, 0x55, 0x55};
            if (level == 0 && pattern == Pattern::ImpulseRow && by % (kImpulsePeriod / 4) == 0) {
                rows[0] = 0x00;
            } else if (level == 0 && pattern == Pattern::ImpulseColumn && bx % (kImpulsePeriod / 4) == 0) {
                rows[0] = rows[1] = rows[2] = rows[3] = 0x54;
            }
            PutBlock(out, 0xffff, 0x0000, rows);
        }
    }
    return out;
}

// ---- cells
// --------------------------------------------------------------------------------------------------------------

// 1.3:1 is there for the min filter: at 1:1 and below a texture unit uses the mag filter.
constexpr float kRatios[] = {1.f, 1.3f, 2.f, 4.f, 8.f, 16.f};
constexpr int kRatioCount = 6;
constexpr int kMinified = 1, kFirstStretched = 2;
constexpr float kAngles[] = {0.f, 90.f, 45.f};
constexpr int kAngleCount = 3;

// 18 stretched cells (angle, ratio), then the square footprints 2 x 2 and 4 x 4.
inline std::vector<Cell> LodCells() {
    std::vector<Cell> cells;
    for (float angle : kAngles) {
        for (float ratio : kRatios) {
            cells.push_back({ratio, 1.f, angle, 128.5f, 128.5f});
        }
    }
    cells.push_back({2.f, 2.f, 0.f, 128.5f, 128.5f});
    cells.push_back({4.f, 4.f, 0.f, 128.5f, 128.5f});
    return cells;
}

inline float PhaseOffset(int phase) {
    return static_cast<float>(phase - kPhases / 2) * 0.25f;
}

// The kernel along the long axis, one run of kPhases cells per ratio.
inline std::vector<Cell> MajorKernelCells(bool alongU) {
    std::vector<Cell> cells;
    for (float ratio : kRatios) {
        for (int phase = 0; phase < kPhases; ++phase) {
            const float across = 128.5f + PhaseOffset(phase);
            cells.push_back({ratio, 1.f, alongU ? 90.f : 0.f, alongU ? across : 130.5f, alongU ? 130.5f : across});
        }
    }
    return cells;
}

// The kernel along the short axis (column impulse, long axis along v).
inline std::vector<Cell> MinorKernelCells() {
    std::vector<Cell> cells;
    for (float ratio : kRatios) {
        for (int phase = 0; phase < kPhases; ++phase) {
            cells.push_back({ratio, 1.f, 0.f, 128.5f + PhaseOffset(phase), 130.5f});
        }
    }
    return cells;
}

struct Axes {
    float dxU, dxV, dyU, dyV; // texels per pixel
};

inline Axes AxesOf(const Cell &cell) {
    const float radians = cell.angle * 3.14159265f / 180.f;
    const float s = cell.angle == 90.f ? 1.f : std::sin(radians);
    const float c = cell.angle == 90.f ? 0.f : std::cos(radians);
    return {cell.minor * c, -cell.minor * s, cell.major * s, cell.major * c};
}

inline void AppendCell(std::vector<Vertex> &out, int index, const Cell &cell) {
    const float left = static_cast<float>(index % kGrid * kCell);
    const float top = static_cast<float>(index / kGrid * kCell);
    const Axes a = AxesOf(cell);
    const auto corner = [&](int cx, int cy) {
        const float dx = static_cast<float>(cx * kCell) - (kSamplePixel + 0.5f);
        const float dy = static_cast<float>(cy * kCell) - (kSamplePixel + 0.5f);
        return Vertex{left + static_cast<float>(cx * kCell), top + static_cast<float>(cy * kCell), 0.f,
                      (cell.u + dx * a.dxU + dy * a.dyU) / kTextureSize,
                      (cell.v + dx * a.dxV + dy * a.dyV) / kTextureSize};
    };
    const Vertex v00 = corner(0, 0), v10 = corner(1, 0), v01 = corner(0, 1), v11 = corner(1, 1);
    out.insert(out.end(), {v00, v10, v01, v01, v10, v11});
}

// The red value of a cell in a kTarget x kTarget RGBA picture. flipped: row 0 of the picture is the bottom of the
// screen.
inline int ReadCell(const std::uint8_t *rgba, int index, bool flipped) {
    const int x = index % kGrid * kCell + kSamplePixel;
    const int y = index / kGrid * kCell + kSamplePixel;
    return rgba[((flipped ? kTarget - 1 - y : y) * kTarget + x) * 4];
}

// ---- results
// ------------------------------------------------------------------------------------------------------------

struct Kernel {
    float weight = 0.f; // area: how much of the pixel comes from level 0 (1: all)
    float peak = 0.f;
    float taps = 0.f; // area / peak, 0 if level 0 was hardly read
    float span = 0.f; // texels between the first and the last phase above 10 % of the peak
    int ramp = 0;     // phases between 15 % and 85 % of the peak: 0 for point sampling
};

inline Kernel MeasureKernel(const float *samples) {
    Kernel k;
    int first = -1, last = -1;
    for (int i = 0; i < kPhases; ++i) {
        k.weight += samples[i] * 0.25f;
        k.peak = std::fmax(k.peak, samples[i]);
    }
    if (k.weight < 0.15f || k.peak <= 0.f) {
        return k;
    }
    for (int i = 0; i < kPhases; ++i) {
        const float share = samples[i] / k.peak;
        if (share > 0.1f) {
            first = first < 0 ? i : first;
            last = i;
        }
        k.ramp += share > 0.15f && share < 0.85f ? 1 : 0;
    }
    k.taps = k.weight / k.peak;
    k.span = static_cast<float>(last - first + 1) * 0.25f;
    return k;
}

struct Measurement {
    float level[kAngleCount][kRatioCount]{};
    float squareLevel[2]{};
    Kernel majorV[kRatioCount], majorU[kRatioCount], minor[kRatioCount];
};

enum class Verdict { Same, Point, Bias, LodOnly, Anisotropic, Unclear };

inline const char *Name(Verdict verdict) {
    switch (verdict) {
    case Verdict::Same:
        return "SAME AS TRILINEAR";
    case Verdict::Point:
        return "POINT SAMPLING";
    case Verdict::Bias:
        return "ONLY A LOD BIAS";
    case Verdict::LodOnly:
        return "FINER LEVEL, ONE TAP";
    case Verdict::Anisotropic:
        return "REAL ANISOTROPIC";
    case Verdict::Unclear:
        break;
    }
    return "UNCLEAR";
}

struct Summary {
    Verdict verdict = Verdict::Unclear;
    float shift[kAngleCount][kRatioCount]{}; // levels finer than the trilinear reference
    float squareShift = 0.f;                 // the same for the square 2 x 2 footprint
    float gain = 0.f;                        // the largest shift of the axis-aligned cells
    float taps = 0.f;                        // taps found where the unit still reads level 0
    float tapRatio = 0.f;                    // at which footprint
};

inline Summary Judge(const Measurement &m, const Measurement &reference) {
    Summary s;
    for (int a = 0; a < kAngleCount; ++a) {
        for (int r = 0; r < kRatioCount; ++r) {
            s.shift[a][r] = reference.level[a][r] - m.level[a][r];
            if (a < 2) {
                s.gain = std::fmax(s.gain, s.shift[a][r]);
            }
        }
    }
    s.squareShift = reference.squareLevel[0] - m.squareLevel[0];
    // The widest footprint that still reads level 0 shows the taps best.
    for (int r = kFirstStretched; r < kRatioCount; ++r) {
        if (m.majorV[r].weight > 0.3f) {
            s.taps = m.majorV[r].taps;
            s.tapRatio = kRatios[r];
        }
    }
    if (m.majorV[kMinified].weight > 0.3f && m.majorV[kMinified].ramp == 0) {
        s.verdict = Verdict::Point;
    } else if (s.squareShift > 0.2f) {
        s.verdict = Verdict::Bias;
    } else if (s.gain < 0.2f) {
        s.verdict = Verdict::Same;
    } else if (s.taps >= 1.3f) {
        s.verdict = Verdict::Anisotropic;
    } else if (s.tapRatio > 0.f && s.taps < 1.15f) {
        s.verdict = Verdict::LodOnly;
    }
    return s;
}

} // namespace aniso_probe
