"""Original-bugs pass, group 5 (D-127, D-184): the repairs with no visible effect on the Vita, and multiplayer.

The REAL src/engine/draw2d/layout.h and src/game/intro_loop.h are built for the host and compared with the ORIGINAL .bb
lines, repaired in memory (tests/bb_fixes_5.py) and run by tests/bb_interp.py. Where the Vita's values cannot show a
difference (one screen size, five intro pictures of one size), the test uses other sizes. Nothing here ran on a Vita.
"""
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_fixes_5  # noqa: E402
from bb_interp import Interp  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
SOURCE_DIR = ROOT / 'reference/original/scp087b-ee-v4.1/source'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
NEEDS = 'no host C++ compiler or no reference/original'
CAN = CXX is not None and (SOURCE_DIR / 'game.bb').is_file()


def bb(name, repaired=True):
    lines = (SOURCE_DIR / name).read_bytes().decode('cp1252').replace('\r', '').split('\n')
    return bb_fixes_5.repair(name, lines) if repaired else lines


def take(lines, *ranges, name='game.bb'):
    return [(name, n, lines[n - 1]) for first, last in ranges for n in range(first, last + 1)]


def bits(value):
    return struct.pack('<f', value).hex()


def build_and_run(tmp, source, include_dirs, *args):
    path = Path(tmp) / 'h.cpp'
    path.write_text(source)
    exe = Path(tmp) / 'h'
    subprocess.run([CXX, '-std=c++17', '-O1', *[f'-I{d}' for d in include_dirs], str(path), '-o', str(exe)], check=True)
    return subprocess.run([str(exe), *args], capture_output=True, text=True, check=True).stdout.split('\n')


# --- OB-003 ---------------------------------------------------------------------------------------------------------

SIZES = ((960, 544), (800, 600), (1280, 720), (1920, 1080), (2560, 1440))

VIGNETTE_HARNESS = r'''
#include "engine/draw2d/layout.h"
#include <cstdio>
#include <cstring>
static void Print(float x, float y) {
    unsigned a, b;
    std::memcpy(&a, &x, 4);
    std::memcpy(&b, &y, 4);
    const unsigned char *p = reinterpret_cast<const unsigned char *>(&a), *q = reinterpret_cast<const unsigned char *>(&b);
    std::printf("%02x%02x%02x%02x %02x%02x%02x%02x\n", p[0], p[1], p[2], p[3], q[0], q[1], q[2], q[3]);
}
int main() {
    Print(draw2d::kVignetteBaseX, draw2d::kVignetteBaseY);
    Print(draw2d::kVignetteScaleX, draw2d::kVignetteScaleY);
    @CALLS@
}
'''


def original_vignette_scale(width, height, repaired):
    """game.bb:664 with its Max (1874-1877) under the interpreter."""
    lines = bb('game.bb', repaired)
    got = []
    it = Interp(take(lines, (1874, 1877), (664, 664)), extra_builtins=[
        ('%GraphicsWidth', lambda: width), ('%GraphicsHeight', lambda: height),
        ('ScaleSprite%sprite#x_scale#y_scale', lambda sprite, x, y: got.append((bits(x), bits(y))))])
    it.run_main()
    return got[0]


@unittest.skipUnless(CAN, NEEDS)
class VignetteUsesTheScreenSize(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        calls = '\n    '.join(f'Print(draw2d::VignetteBaseX({w}), draw2d::VignetteBaseY({h}));' for w, h in SIZES)
        with tempfile.TemporaryDirectory() as tmp:
            out = build_and_run(tmp, VIGNETTE_HARNESS.replace('@CALLS@', calls), [SRC])
        rows = [tuple(line.split()) for line in out if line]
        cls.base, cls.scale, cls.by_size = rows[0], rows[1], dict(zip(SIZES, rows[2:]))

    def test_the_port_is_the_repaired_line(self):
        for size in SIZES:
            self.assertEqual(self.by_size[size], original_vignette_scale(*size, repaired=True), size)

    def test_the_old_line_ignored_the_screen(self):
        for size in SIZES:
            self.assertEqual(original_vignette_scale(*size, repaired=False), (bits(1.0), bits(0.8)), size)
        self.assertNotEqual(self.by_size[(1920, 1080)], (bits(1.0), bits(0.8)))

    def test_nothing_changes_at_960x544(self):
        self.assertEqual(self.base, (bits(1.0), bits(0.8)))
        self.assertEqual(self.by_size[(960, 544)], self.base)
        widen = (struct.unpack('<f', struct.pack('<f', 960.0 / 544.0))[0]
                 / struct.unpack('<f', struct.pack('<f', 800.0 / 600.0))[0])
        self.assertEqual(self.scale, (bits(widen), bits(0.8)))          # D-137, the values of D-177's zoom rule

    def test_the_constants_follow_the_screen_size(self):
        """A copy of layout.h with a 1920 x 1080 screen: the vignette's constants must move with it."""
        header = (SRC / 'engine/draw2d/layout.h').read_text()
        for old, new in (('kGraphicsWidth = 960;', 'kGraphicsWidth = 1920;'),
                         ('kGraphicsHeight = 544;', 'kGraphicsHeight = 1080;')):
            self.assertEqual(header.count(old), 1)
            header = header.replace(old, new)
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / 'engine/draw2d').mkdir(parents=True)
            (Path(tmp) / 'engine/draw2d/layout.h').write_text(header)
            out = build_and_run(tmp, VIGNETTE_HARNESS.replace('@CALLS@', ''), [tmp])
        self.assertEqual(tuple(out[0].split()), original_vignette_scale(1920, 1080, repaired=True))


# --- OB-013 ---------------------------------------------------------------------------------------------------------

def intro_size(i):
    """Five different sizes (the shipped pictures are all 960 x 540, which hides the bug)."""
    return 101 + 20 * i, 51 + 10 * i


INTRO_HARNESS = r'''
#include "game/intro_loop.h"
#include <cstdio>
struct Host {
    void Cls() {}
    void Flip() {}
    void Delay(int) {}
    void DrawDone(int, int) {}
    void DrawIntroImage(int i, int x, int y) { std::printf("%d %d %d\n", i, x, y); }
    int DoneWidth() const { return 640; }
    int DoneHeight() const { return 480; }
    int IntroWidth(int i) const { return 101 + 20 * i; }
    int IntroHeight(int i) const { return 51 + 10 * i; }
    int GraphicsWidth() const { return 960; }
    int GraphicsHeight() const { return 544; }
    bool KeyHit57() { return true; }
    audio::ChannelId PlaySound(audio::SoundId) { return 1; }
    bool ChannelPlaying(audio::ChannelId) { return false; }
};
int main() {
    game::IntroState st;
    st.playIntro = true;
    game::GameState state;
    game::Sounds sounds;
    Host host;
    for (int call = 0; call < 100 && !game::IntroStep(st, state, host, sounds); ++call) {
    }
    return st.done ? 0 : 1;
}
'''


def original_intro_draws(repaired):
    """The two `For` loops of the intro (game.bb:767-772 and 779-784) under the interpreter."""
    lines = bb('game.bb', repaired)
    draws = []
    source = (take(lines, (735, 735))
              + [('<harness>', 1, 'For k = 0 To 4 : introimg(k) = k : Next')]
              + take(lines, (767, 772), (779, 784)))
    it = Interp(source, extra_builtins=[
        ('%GraphicsWidth', lambda: 960), ('%GraphicsHeight', lambda: 544), ('Flip%vwait=1', lambda *a: None),
        ('Delay%millisecs', lambda ms: None), ('%ImageWidth%image', lambda h: intro_size(h)[0]),
        ('%ImageHeight%image', lambda h: intro_size(h)[1]),
        ('DrawImage%image%x%y%frame=0', lambda h, x, y, *a: draws.append((h, x, y)))])
    it.run_main()
    return draws


@unittest.skipUnless(CAN, NEEDS)
class IntroCentresThePictureItDraws(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as tmp:
            out = build_and_run(tmp, INTRO_HARNESS, [SRC])
        cls.draws = [tuple(int(v) for v in line.split()) for line in out if line]

    def test_the_port_is_the_repaired_lines(self):
        self.assertEqual(len(self.draws), 10)
        self.assertEqual(self.draws, original_intro_draws(repaired=True))

    def test_each_picture_is_centred_by_its_own_size(self):
        for i, x, y in self.draws:
            width, height = intro_size(i)
            self.assertEqual((x, y), (480 - width // 2, 272 - height // 2), i)

    def test_the_old_line_used_another_picture(self):
        old = original_intro_draws(repaired=False)
        self.assertEqual(old[:5], self.draws[:5])
        differs = [new[0] for new, was in zip(self.draws[5:], old[5:]) if new != was]
        self.assertEqual(differs, [0, 1, 3, 4])              # picture 2 is its own mirror (4 - 2)


# --- OB-008, OB-009, OB-010: documented only (multiplayer is not ported, D-104) -------------------------------------

# (first line, last line, the angle's variable) of the wrapping loops of UpdateServer that the repairs change
WRAPS = ((1075, 1080, 'vYawa'), (1094, 1099, 'vYawb'), (1850, 1855, 'vYawa'), (1876, 1881, 'vYawa'),
         (1914, 1919, 'vYawa'))
ANGLES = (-359.0, -270.0, -181.0, -180.0, -45.0, 0.0, 44.0, 179.0, 180.0, 270.0, 359.0)


def wrapped(lines, first, last, variable, angle):
    source = ([('<harness>', 1, f'Global r#'), ('<harness>', 2, f'Local {variable}# = {angle}')]
              + take(lines, (first, last), name='server.bb')
              + [('<harness>', 3, f'r = {variable}')])
    it = Interp(source)
    it.run_main()
    return it.get_global('r')


@unittest.skipUnless((SOURCE_DIR / 'server.bb').is_file(), 'reference/original not present')
class MultiplayerRepairs(unittest.TestCase):
    def test_every_repaired_wrap_ends_in_range(self):
        lines = bb('server.bb')
        for first, last, variable in WRAPS:
            for angle in ANGLES:                        # VectorYaw - EntityYaw: -360 .. 360
                out = wrapped(lines, first, last, variable, angle)
                self.assertTrue(-180.0 <= out < 180.0, (first, angle, out))
                self.assertEqual((out - angle) % 360.0, 0.0, (first, angle, out))

    def test_ob009_the_old_loop_never_wrapped_from_above(self):
        lines = bb('server.bb', repaired=False)
        for first, last, variable in WRAPS[1:]:
            self.assertEqual(wrapped(lines, first, last, variable, 270.0), 270.0, first)

    def test_the_porting_guide_shows_the_repaired_lines(self):
        guide = (ROOT / 'docs/PORTING_GUIDE.md').read_text()
        section = guide[guide.index('## 11. Repairs for a later multiplayer port'):]
        shown = [line.strip() for line in section.split('\n')]
        lines = bb('server.bb')
        for file, number, _old, _new in bb_fixes_5.PATCHES:
            repaired = lines[number - 1].strip() if file == 'server.bb' else ''
            if repaired:
                self.assertIn(repaired, shown, number)
        self.assertNotIn('KeyHit1 = True', shown)


if __name__ == '__main__':
    unittest.main()
