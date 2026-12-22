"""The anisotropy probe (tools/aniso_probe, research after D-172): its measuring code, run on the host against simulated texture units.

The probe must tell apart five things that look alike in a screenshot: plain trilinear, point sampling, a LOD bias, a finer level with one
tap, and real anisotropic filtering. The harness below is a small software sampler (DXT1 decode, bilinear, trilinear, a row of taps along the
long axis) with one switch per case; analysis.h is the file the console runs. Nothing here says what the console's GPU does.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROBE = ROOT / 'tools/aniso_probe'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "analysis.h"
#include <algorithm>
#include <cstring>
#include <string>
using namespace aniso_probe;

struct Unit { int ratio; float bias; bool point; bool oneTap; int tapLimit; bool smoothMag = false; };

struct Image {
    std::vector<std::vector<float>> levels; // red, 0..1
    explicit Image(Pattern p) {
        for (int l = 0; l < kLevelCount; ++l) {
            const int size = kTextureSize >> l;
            const auto blocks = MakeLevel(p, l);
            std::vector<float> texels(static_cast<std::size_t>(size * size));
            for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
                const std::uint8_t *b = &blocks[static_cast<std::size_t>((y / 4 * (size / 4) + x / 4) * 8)];
                const int code = b[4 + y % 4] >> (x % 4 * 2) & 3;
                const int c = code == 0 ? (b[1] << 8 | b[0]) : (b[3] << 8 | b[2]);
                const int r = c >> 11;
                texels[static_cast<std::size_t>(y * size + x)] = static_cast<float>(r << 3 | r >> 2) / 255.f;
            }
            levels.push_back(texels);
        }
    }
    float At(int l, int x, int y) const {
        const int size = kTextureSize >> l;
        x = ((x % size) + size) % size; y = ((y % size) + size) % size;
        return levels[static_cast<std::size_t>(l)][static_cast<std::size_t>(y * size + x)];
    }
    float Bilinear(int l, float u, float v, bool point) const { // u, v in level 0 texels
        const float s = 1.f / static_cast<float>(1 << l);
        if (point) return At(l, static_cast<int>(std::floor(u * s)), static_cast<int>(std::floor(v * s)));
        const float x = u * s - 0.5f, y = v * s - 0.5f;
        const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
        const float fx = x - std::floor(x), fy = y - std::floor(y);
        return (At(l, ix, iy) * (1 - fx) + At(l, ix + 1, iy) * fx) * (1 - fy) + (At(l, ix, iy + 1) * (1 - fx) + At(l, ix + 1, iy + 1) * fx) * fy;
    }
    float Trilinear(float lod, float u, float v, bool point) const {
        lod = std::min(std::max(lod, 0.f), static_cast<float>(kLevelCount - 1));
        const int l = std::min(static_cast<int>(lod), kLevelCount - 2);
        const float f = lod - static_cast<float>(l);
        return Bilinear(l, u, v, point) * (1 - f) + Bilinear(l + 1, u, v, point) * f;
    }
};

float Sample(const Image &image, const Cell &cell, const Unit &unit) {
    const Axes a = AxesOf(cell);
    const float dx = std::hypot(a.dxU, a.dxV), dy = std::hypot(a.dyU, a.dyV);
    const float longer = std::max(dx, dy), shorter = std::max(std::min(dx, dy), 1e-6f);
    const int taps = std::min({static_cast<int>(std::ceil(longer / shorter - 1e-4f)), unit.ratio, unit.tapLimit});
    const float squeeze = std::min(longer / shorter, static_cast<float>(unit.ratio));
    const float lod = std::log2(longer / squeeze) + unit.bias;
    const float mu = dx > dy ? a.dxU : a.dyU, mv = dx > dy ? a.dxV : a.dyV;
    const int count = unit.oneTap ? 1 : std::max(taps, 1);
    float sum = 0;
    for (int i = 0; i < count; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count) - 0.5f;
        // At level 0 and below the unit magnifies: the mag filter, which may differ from the min filter.
        sum += image.Trilinear(lod, cell.u + mu * t, cell.v + mv * t, unit.point && !(unit.smoothMag && lod <= 0));
    }
    return std::round(sum / static_cast<float>(count) * 255.f) / 255.f; // the 8-bit render target
}

Measurement Measure(const Unit &unit) {
    static const Image code(Pattern::LevelCode), row(Pattern::ImpulseRow), column(Pattern::ImpulseColumn);
    Measurement m;
    const auto lod = LodCells();
    for (std::size_t i = 0; i < lod.size(); ++i) {
        const float level = Sample(code, lod[i], unit) * 255.f / kLevelStep;
        if (i < static_cast<std::size_t>(kAngleCount * kRatioCount)) m.level[i / kRatioCount][i % kRatioCount] = level;
        else m.squareLevel[i - kAngleCount * kRatioCount] = level;
    }
    const auto run = [&](const Image &image, const std::vector<Cell> &cells, Kernel *out) {
        for (int r = 0; r < kRatioCount; ++r) {
            float s[kPhases];
            for (int p = 0; p < kPhases; ++p) s[p] = Sample(image, cells[static_cast<std::size_t>(r * kPhases + p)], unit);
            out[r] = MeasureKernel(s);
        }
    };
    run(row, MajorKernelCells(false), m.majorV);
    run(column, MajorKernelCells(true), m.majorU);
    run(column, MinorKernelCells(), m.minor);
    return m;
}

int main() {
    const Unit plain{1, 0, false, false, 99};
    const Measurement reference = Measure(plain);
    struct Case { const char *name; Unit unit; };
    const Case cases[] = {
        {"trilinear", plain}, {"point", {1, 0, true, false, 99}}, {"point-min-only", {1, 0, true, false, 99, true}}, {"bias-half", {1, -0.5f, false, false, 99}},
        {"bias-one", {1, -1, false, false, 99}}, {"lod-only-2", {2, 0, false, true, 99}}, {"lod-only-4", {4, 0, false, true, 99}},
        {"aniso-2", {2, 0, false, false, 99}}, {"aniso-4", {4, 0, false, false, 99}}, {"aniso-8", {8, 0, false, false, 99}},
        {"aniso-16", {16, 0, false, false, 99}}, {"aniso-4-two-taps", {4, 0, false, false, 2}},
        {"aniso-2-point", {2, 0, true, false, 99}},
    };
    for (const Case &c : cases) {
        const Summary s = Judge(Measure(c.unit), reference);
        std::printf("%s|%s|%.2f|%.2f|%.2f|%.0f\n", c.name, Name(s.verdict), s.gain, s.squareShift, s.taps, s.tapRatio);
    }
    // The vertices of a cell must give the sampled pixel's centre the cell's own coordinates, for every angle.
    float worst = 0;
    const auto cells = LodCells();
    for (std::size_t i = 0; i < cells.size(); ++i) {
        std::vector<Vertex> v;
        AppendCell(v, static_cast<int>(i) + 40, cells[i]);
        const float t = (kSamplePixel + 0.5f) / kCell;
        const float u = v[0].u + (v[1].u - v[0].u) * t + (v[2].u - v[0].u) * t, w = v[0].v + (v[1].v - v[0].v) * t + (v[2].v - v[0].v) * t;
        worst = std::max({worst, std::fabs(u * kTextureSize - cells[i].u), std::fabs(w * kTextureSize - cells[i].v)});
    }
    std::vector<std::uint8_t> picture(static_cast<std::size_t>(kTarget * kTarget * 4));
    picture[static_cast<std::size_t>(((8 + 3) * kTarget + 16 + 3) * 4)] = 77;
    picture[static_cast<std::size_t>(((kTarget - 1 - 11) * kTarget + 24 + 3) * 4)] = 88;
    std::printf("cells|%.4f|%d|%d\n", worst, ReadCell(picture.data(), kGrid + 2, false), ReadCell(picture.data(), kGrid + 3, true));
    std::printf("fit|%zu|%zu|%zu\n", LodCells().size(), MajorKernelCells(false).size(), MinorKernelCells().size());
}
'''


@unittest.skipUnless(CXX, 'no C++ compiler on this host')
class TheProbeTellsTheCasesApart(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as temp:
            source, exe = Path(temp) / 't.cpp', Path(temp) / 't'
            source.write_text(HARNESS)
            subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Werror', '-I', str(PROBE), '-o', str(exe), str(source)], check=True)
            text = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout
        cls.rows = {line.split('|')[0]: line.split('|')[1:] for line in text.splitlines()}

    def verdict(self, name, expected):
        self.assertEqual(self.rows[name][0], expected, f'{name}: {self.rows[name]}')

    def test_the_look_alikes_are_not_called_anisotropic(self):
        self.verdict('trilinear', 'SAME AS TRILINEAR')
        self.verdict('point', 'POINT SAMPLING')
        self.verdict('point-min-only', 'POINT SAMPLING')  # D-172's mode 3: only the min filter was changed
        self.verdict('bias-half', 'ONLY A LOD BIAS')
        self.verdict('bias-one', 'ONLY A LOD BIAS')
        self.verdict('lod-only-2', 'FINER LEVEL, ONE TAP')
        self.verdict('lod-only-4', 'FINER LEVEL, ONE TAP')

    def test_real_anisotropy_is_found_with_its_ratio_and_taps(self):
        for ratio in (2, 4, 8, 16):
            row = self.rows[f'aniso-{ratio}']
            self.verdict(f'aniso-{ratio}', 'REAL ANISOTROPIC')
            self.assertAlmostEqual(2 ** float(row[1]), ratio, delta=0.15 * ratio)
            self.assertAlmostEqual(float(row[3]), ratio, delta=0.1 * ratio)
            self.assertEqual(int(row[4]), ratio)
            self.assertLess(abs(float(row[2])), 0.05)

    def test_too_few_taps_show(self):
        self.verdict('aniso-2-point', 'REAL ANISOTROPIC')  # two nearest-neighbour taps: coarse, but really anisotropic
        self.assertAlmostEqual(float(self.rows['aniso-2-point'][3]), 2, delta=0.1)
        self.verdict('aniso-4-two-taps', 'REAL ANISOTROPIC')
        self.assertAlmostEqual(float(self.rows['aniso-4-two-taps'][3]), 2, delta=0.1)

    def test_the_cells_hit_the_right_texel_and_pixel(self):
        self.assertLess(float(self.rows['cells'][0]), 0.01)
        self.assertEqual(self.rows['cells'][1:], ['77', '88'])
        for count in self.rows['fit']:
            self.assertLessEqual(int(count), 32 * 32)


if __name__ == '__main__':
    unittest.main()
