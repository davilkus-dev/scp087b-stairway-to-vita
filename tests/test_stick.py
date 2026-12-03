"""M5 step 5.1: the fixed stick dead zone and the eight-sector digital directions (src/platform/stick.h).

The header is plain C++ (no <psp2>), compiled here for the host and compared with a Python transcription of the rule
(owner's rule of 2026-12-03, docs/TODO.md "Stick dead zone"; D-142 item 6): a radial inner dead zone of 0.12 and an outer
one of 0.05 (full deflection from 0.95), linear between, the same for both sticks; the left stick as W A S D by sectors of
45 degrees centred on the axes and the diagonals; and a hand-checked table of raw bytes.

Console finding of 2026-12-03 (D-142 item 5): a direction is a pressed key only from a dead-zoned magnitude of 0.40 (raw
travel 0.45), so a stick resting off the centre (0.15 to 0.25 of the travel) never walks the player; and the D-pad
directions held with Select (the debug chords) stay off after Select is let go (game/game_input.h ApplyChordMask).
"""
import math
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'

INNER = 0.12
OUTER = 0.05
PRESS = 0.40   # kMovePressThreshold: the dead-zoned magnitude from which a direction counts as a pressed key


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def dead_zone(rx, ry):
    x = f32((rx - 128.0) / 128.0)
    y = f32((ry - 128.0) / 128.0)
    r = f32(math.sqrt(f32(f32(x * x) + f32(y * y))))
    if r <= f32(INNER):
        return 0.0, 0.0
    full = f32(1.0 - f32(OUTER))
    scaled = f32(f32(r - f32(INNER)) / f32(full - f32(INNER)))
    if scaled > 1.0:
        scaled = 1.0
    k = f32(scaled / r)
    return f32(x * k), f32(y * k)


def directions(x, y):
    r = f32(math.sqrt(f32(f32(x * x) + f32(y * y))))
    if r == 0.0 or r < f32(PRESS):
        return (False, False, False, False)
    ux, uy = f32(x / r), f32(y / r)
    s = f32(0.38268343)
    return (uy < -s, uy > s, ux < -s, ux > s)  # forward, back, left, right


HARNESS = r'''
#include "platform/stick.h"
#include "game/game_input.h"
#include <cstdio>
#include <cstring>
static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
int main() {
    for (int rx = 0; rx < 256; rx += 5) {
        for (int ry = 0; ry < 256; ry += 5) {
            const platform::StickValue v = platform::ApplyStickDeadZone(static_cast<std::uint8_t>(rx), static_cast<std::uint8_t>(ry));
            const platform::Directions d = platform::DirectionsFromStick(v);
            std::printf("%d %d %08x %08x %d%d%d%d\n", rx, ry, Bits(v.x), Bits(v.y), d.forward, d.back, d.left, d.right);
        }
    }
    // ApplyChordMask: a scripted sequence "select, dpad, hold" -> the directions after each tick
    {
        std::uint8_t mask = 0;
        struct Step { bool select; std::uint8_t dpad, stick; };
        const Step steps[] = {
            {false, 0, 0}, {true, game::kDirForward, 0}, {true, game::kDirForward, 0}, {false, game::kDirForward, 0},
            {false, game::kDirForward, 0}, {false, 0, 0}, {false, game::kDirForward, 0}, {true, game::kDirLeft, 0},
            {false, game::kDirLeft, game::kDirForward}, {false, 0, game::kDirForward}, {false, game::kDirRight, 0},
        };
        for (const Step &st : steps) {
            game::GameInput g;
            g.dpadDirs = st.dpad;
            g.stickDirs = st.stick;
            g.sensitivityDown = (st.dpad & game::kDirLeft) != 0;
            g.sensitivityUp = (st.dpad & game::kDirRight) != 0;
            game::ApplyChordMask(g, mask, st.select);
            std::printf("CHORD %d%d%d%d sens %d%d\n", g.forward, g.back, g.left, g.right, g.sensitivityDown, g.sensitivityUp);
        }
    }
    return 0;
}
'''


class StickProof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='stick_')
        src = Path(cls.tmp) / 'h.cpp'
        src.write_text(HARNESS)
        exe = Path(cls.tmp) / 'h'
        r = subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-ffp-contract=off', f'-I{SRC}', str(src), '-o', str(exe)],
                           capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError(r.stderr)
        out = subprocess.run([str(exe)], capture_output=True, text=True).stdout.splitlines()
        cls.lines = [l for l in out if not l.startswith('CHORD')]
        cls.chord = [l for l in out if l.startswith('CHORD')]

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_matches_the_python_rule_for_every_raw_pair(self):
        self.assertEqual(len(self.lines), 52 * 52)
        for line in self.lines:
            rx, ry, xb, yb, dirs = line.split()
            x, y = dead_zone(int(rx), int(ry))
            self.assertEqual(int(xb, 16), struct.unpack('<I', struct.pack('<f', x))[0], line)
            self.assertEqual(int(yb, 16), struct.unpack('<I', struct.pack('<f', y))[0], line)
            self.assertEqual(dirs, ''.join('1' if v else '0' for v in directions(x, y)), line)

    def test_the_centre_and_the_drift_read_zero(self):
        for rx in range(128 - 15, 128 + 16):
            for ry in range(128 - 5, 128 + 6):
                if math.hypot((rx - 128) / 128.0, (ry - 128) / 128.0) <= INNER:
                    self.assertEqual(dead_zone(rx, ry), (0.0, 0.0))

    def test_the_rim_reads_full_and_keeps_the_direction(self):
        x, y = dead_zone(255, 128)              # straight right at the rim: 0.992 of the travel, past 0.95
        self.assertEqual((x, y), (1.0, 0.0))
        x, y = dead_zone(128, 0)                # straight up
        self.assertEqual((x, y), (0.0, -1.0))
        x, y = dead_zone(0, 255)                # the corner: magnitude clamps to 1
        self.assertAlmostEqual(math.hypot(x, y), 1.0, places=6)
        self.assertLess(x, 0)
        self.assertGreater(y, 0)

    def test_linear_between_the_zones(self):
        # raw 128 + 64 = half travel (0.5): (0.5 - 0.12) / (0.95 - 0.12) = 0.4578
        x, _ = dead_zone(192, 128)
        self.assertAlmostEqual(x, (0.5 - INNER) / (1.0 - OUTER - INNER), places=6)

    def test_eight_sectors(self):
        table = {  # angle from up, clockwise, in degrees -> (forward, back, left, right)
            0: (1, 0, 0, 0), 45: (1, 0, 0, 1), 90: (0, 0, 0, 1), 135: (0, 1, 0, 1),
            180: (0, 1, 0, 0), 225: (0, 1, 1, 0), 270: (0, 0, 1, 0), 315: (1, 0, 1, 0),
        }
        for angle, want in table.items():
            a = math.radians(angle)
            x, y = math.sin(a), -math.cos(a)
            self.assertEqual(tuple(int(v) for v in directions(f32(x), f32(y))), want, angle)
        # just inside a cardinal sector (22 degrees) is still one direction; 23 degrees adds the diagonal
        a = math.radians(22.0)
        self.assertEqual(tuple(int(v) for v in directions(f32(math.sin(a)), f32(-math.cos(a)))), (1, 0, 0, 0))
        a = math.radians(23.0)
        self.assertEqual(tuple(int(v) for v in directions(f32(math.sin(a)), f32(-math.cos(a)))), (1, 0, 0, 1))

    def test_a_resting_stick_gives_no_direction_and_a_push_does(self):
        # 0.15 .. 0.25 of the travel, in every direction (and the whole disc up to 0.45): never a key
        for deg in range(0, 360, 5):
            a = math.radians(deg)
            for r in (0.13, 0.15, 0.20, 0.25, 0.30, 0.40, 0.44):
                rx = int(round(128 + 128 * r * math.sin(a)))
                ry = int(round(128 - 128 * r * math.cos(a)))
                x, y = dead_zone(rx, ry)
                self.assertEqual(directions(x, y), (False, False, False, False), (deg, r, rx, ry))
        # half travel and full travel: pressed, in the right sector
        for r, name in ((0.5, 'half'), (0.75, 'three quarters'), (1.0, 'full')):
            rx, ry = 128, int(round(128 - 128 * min(r, 0.99)))
            x, y = dead_zone(rx, ry)
            self.assertEqual(directions(x, y), (True, False, False, False), name)
        # the threshold itself: raw travel 0.452 is the edge (dead-zoned 0.40)
        self.assertEqual(directions(*dead_zone(128, 128 - 57)), (False, False, False, False))   # 0.445
        self.assertEqual(directions(*dead_zone(128, 128 - 59)), (True, False, False, False))    # 0.461

    def test_the_harness_agrees_for_the_whole_grid_with_the_threshold(self):
        pressed = [l for l in self.lines if l.split()[4] != '0000']
        self.assertGreater(len(pressed), 1000)
        for line in pressed:
            rx, ry = int(line.split()[0]), int(line.split()[1])
            self.assertGreaterEqual(math.hypot((rx - 128) / 128.0, (ry - 128) / 128.0), 0.45, line)

    def test_dpad_held_with_select_stays_off_after_select_is_let_go(self):
        self.assertEqual(self.chord, [
            'CHORD 0000 sens 00',   # nothing
            'CHORD 0000 sens 00',   # Select + Up: the player stands still
            'CHORD 0000 sens 00',
            'CHORD 0000 sens 00',   # Select let go first, Up still down: suppressed
            'CHORD 0000 sens 00',
            'CHORD 0000 sens 00',   # Up released
            'CHORD 1000 sens 00',   # Up again, alone: walks
            'CHORD 0000 sens 00',   # Select + Left
            'CHORD 1000 sens 00',   # Select let go, Left still down: Left off, the stick's forward on, no sensitivity step
            'CHORD 1000 sens 00',
            'CHORD 0001 sens 01',   # Right alone: right, and the pause screen's sensitivity key
        ])


if __name__ == '__main__':
    unittest.main()
