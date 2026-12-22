"""A18 (D-186): the bright frames at the start of a run.

The renderer's blur history lives as long as the app, the original's as long as one run. The first frames of a new run
drew the LAST run's picture over the black start with the alpha of that run's last frame (0.97 after "Quit to main menu"
on the pause screen). The real `scene::BlurHistory` (src/engine/scene/blur_history.h, plain C++) is compiled for the host
and driven through the start of a second run, on a one-pixel model of the renderer's frame: the history is blended over
the world, then copied back when UpdateBlur was seen (SceneRenderer::Impl::DrawBlurAndCopy). Nothing here runs a GPU.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "engine/scene/blur_history.h"
#include <algorithm>
#include <cstdio>
struct Renderer {
    scene::BlurHistory blur;
    float history = 0.0f;
    float Frame(float world, unsigned drops, unsigned updates, float nextPower) {
        blur.TakeDrop(drops);
        const float p = std::min(blur.Power(), 1.0f);
        const float shown = world * (1.0f - p) + history * p;
        if (blur.TakeUpdate(updates, nextPower)) history = shown;
        return shown;
    }
};
static void Case(const char *name, bool drop) {
    Renderer r;
    unsigned updates = 0, drops = 0;
    // run 1: a lit corridor, then the pause screen's passes (0.97), then quit to the menu (no more scene frames)
    for (int i = 0; i < 20; ++i) r.Frame(200.0f, drops, ++updates, 0.4f);
    for (int i = 0; i < 100; ++i) r.Frame(200.0f, drops, ++updates, 0.97f);
    // run 2: StartRun's snapshot (black: ambient 0, fog 0.1; no new UpdateBlur), drawn for a few frames
    if (drop) ++drops;
    std::printf("%s", name);
    for (int i = 0; i < 3; ++i) std::printf(" %.0f", r.Frame(0.0f, drops, updates, 0.97f));
    // the first ticks: UpdateBlur(0.4) on black frames
    for (int i = 0; i < 4; ++i) std::printf(" %.0f", r.Frame(0.0f, drops, ++updates, 0.4f));
    std::printf("\n");
}
int main() {
    Case("kept", false);
    Case("dropped", true);
    Renderer fresh; // the first run after a launch: nothing was copied yet, the history is black
    const float atLaunch = fresh.blur.Power();
    const unsigned copies = fresh.blur.Copies();
    const float shownAtLaunch = fresh.Frame(0.0f, 1, 0, 1.0f); // StartRun's snapshot of the first run
    std::printf("launch power=%.2f copies=%u shown=%.0f\n", atLaunch, copies, shownAtLaunch);
    Renderer again; // a drop is taken once; later frames of the same run keep their blur
    again.Frame(100.0f, 1, 1, 0.4f);
    const bool first = again.blur.TakeDrop(2), second = again.blur.TakeDrop(2);
    again.Frame(100.0f, 2, 2, 0.4f);
    std::printf("once=%d%d power=%.1f\n", first, second, again.blur.Power());
    return 0;
}
'''


class TestTheStartOfARun(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / 'h.cpp'
            src.write_text(HARNESS)
            exe = Path(tmp) / 'h'
            r = subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', f'-I{SRC}', str(src), '-o', str(exe)],
                               capture_output=True, text=True)
            if r.returncode != 0:
                raise RuntimeError(r.stderr)
            cls.out = dict(line.split(' ', 1) for line in
                           subprocess.run([str(exe)], capture_output=True, text=True).stdout.splitlines()
                           if not line.startswith('once='))
            cls.once = subprocess.run([str(exe)], capture_output=True, text=True).stdout.splitlines()[-1]

    def test_the_old_picture_was_the_flash(self):
        # what the port did: bright frames, then dark within a few ticks
        shown = [int(v) for v in self.out['kept'].split()]
        self.assertGreater(shown[0], 150)
        self.assertLess(shown[-1], 20)

    def test_a_new_run_starts_black(self):
        self.assertEqual(self.out['dropped'].split(), ['0'] * 7)

    def test_the_first_run_after_a_launch_was_already_black(self):
        self.assertEqual(self.out['launch'], 'power=1.00 copies=0 shown=0')

    def test_a_drop_is_taken_once(self):
        self.assertEqual(self.once, 'once=10 power=0.4')

    def test_the_run_drops_the_history_and_the_scene_carries_it(self):
        read = lambda rel: (SRC / rel).read_text(encoding='utf-8')  # noqa: E731
        run = read('game/run.cpp')
        start = run[run.index('void Run::Impl::StartRun('):run.index('void Run::Impl::PauseStep(')]
        self.assertIn('scene->DropBlurHistory();', start)
        self.assertLess(start.index('scene->DropBlurHistory();'), start.index('PublishFrame();'))
        self.assertEqual(run.count('DropBlurHistory();'), 2)  # a new run, and a pause the debug menu ends; a death's restart keeps it
        self.assertIn('out.blurDrops = blurDrops_;', read('engine/scene/scene.cpp'))
        renderer = read('engine/render/scene_renderer.cpp')
        self.assertLess(renderer.index('blurState.TakeDrop(snap.blurDrops)'), renderer.index('draw2d::BlurShaderPower(blurState.Power())'))


if __name__ == '__main__':
    unittest.main()
