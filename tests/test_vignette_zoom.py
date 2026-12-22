"""A15 (OB-043, D-177): the vignette covers the view at every CameraZoom.

The REAL src/engine/draw2d/layout.h and src/engine/scene/camera.cpp are built for the host: the vignette sprite's half
extents (at z = 1 in front of the camera, as game.bb:659-668 puts it) against the half extents of the render frustum at
the same distance. The wiring in run.cpp is pinned by text. Nothing here ran on a Vita.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
GAME_BB = ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb'

# the zooms of the game: ACT_ENDING_2's 0.5 (game.bb:4223), play, the ZoomTimer pulse's maximum 1 + 400/3000 (1203-1205)
# and the last value of the fade 1 + 1019/700 (4368)
ZOOMS = (0.5, 1.0, 1.0 + 400.0 / 3000.0, 1.0 + 1019.0 / 700.0)

HARNESS = r'''
#include "engine/draw2d/layout.h"
#include "engine/scene/camera.h"
#include <cstdio>
#include <initializer_list>
int main() {
    for (const float zoom : {%s}) {
        scene::CameraSettings c;
        c.zoom = zoom;
        c.nearRange = 0.001f;                        // ACT_ENDING_2's CameraRange (game.bb:4210)
        const scene::FrustumSize s = scene::RenderFrustumSize(c);
        const float halfW = s.w / 2 / c.nearRange;   // at distance 1
        const float halfH = s.h / 2 / c.nearRange;
        const float fit = draw2d::VignetteZoomScale(zoom);
        std::printf("%%.6f %%.6f %%.6f %%.6f %%.6f\n", zoom, draw2d::kVignetteScaleX * fit / halfW,
                    draw2d::kVignetteScaleY * fit / halfH, draw2d::kVignetteScaleX / halfW,
                    draw2d::kVignetteScaleY / halfH);
    }
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class TestCoverage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / 'h.cpp'
            source.write_text(HARNESS % ', '.join(f'{z:.9f}f' for z in ZOOMS))
            exe = Path(tmp) / 'h'
            subprocess.run([CXX, '-std=c++17', '-O1', f'-I{SRC}', str(source), str(SRC / 'engine/scene/camera.cpp'),
                            str(SRC / 'engine/scene/frustum.cpp'), '-o', str(exe)], check=True)
            out = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout
        # zoom -> (covered x, covered y, covered x as the original, covered y as the original), as fractions of the view
        cls.cover = [tuple(float(v) for v in line.split()[1:]) for line in out.splitlines()]

    def test_zoom_1_is_unchanged(self):
        x, y, ox, oy = self.cover[1]
        self.assertAlmostEqual(x, 1.0, places=5)          # exactly the width
        self.assertAlmostEqual(y, 0.8 / 0.75, places=5)   # a little more than the height
        self.assertEqual((x, y), (ox, oy))

    def test_the_bug_and_its_fix_at_zoom_half(self):
        x, y, ox, oy = self.cover[0]
        self.assertAlmostEqual(ox, 0.5, places=5)         # the rectangle the owner saw: 50 % x 53 %
        self.assertAlmostEqual(oy, 0.8 / 1.5, places=5)
        self.assertAlmostEqual(x, self.cover[1][0], places=5)
        self.assertAlmostEqual(y, self.cover[1][1], places=5)

    def test_above_1_the_original_crop_is_kept(self):
        for zoom, (x, y, ox, oy) in zip(ZOOMS[2:], self.cover[2:]):
            self.assertEqual((x, y), (ox, oy), zoom)
            self.assertAlmostEqual(x, zoom, places=4)     # cropped: wider than the view
            self.assertGreater(y, 1.0)


class TestWiring(unittest.TestCase):
    def test_every_published_frame_fits_the_vignette(self):
        run = (SRC / 'game/run.cpp').read_text()
        frame = run[run.index('void Run::Impl::PublishFrame()'):run.index('void Run::Impl::LogActs()')]
        self.assertLess(frame.index('scene::FitVignette(*scene, state.vignette'), frame.index('scene->Publish('))

    @unittest.skipUnless(GAME_BB.is_file(), 'reference/original not present')
    def test_game_bb_lines(self):
        lines = GAME_BB.read_bytes().decode('cp1252').replace('\r', '').split('\n')
        self.assertIn('Vignette = CreateSprite(Camera)', lines[662])
        self.assertIn('CameraZoom camera,0.5', lines[4222])
        self.assertIn('CameraZoom camera,1+(Abs(ZoomTimer/3000.0))', lines[1204])
        self.assertIn('CameraZoom camera,max(0.5,1.0+(FloorTimer(i)-1000)/700.0)', lines[4367])
        # the vignette is the only child of the game camera with a picture (the other one is the listener, line 478)
        self.assertEqual(sum('CreateSprite(Camera)' in line or 'CreateSprite(camera)' in line for line in lines), 1)


if __name__ == '__main__':
    unittest.main()
