"""Post-port fix C3 / A5 (D-163): the distance limit of the enemies' line-of-sight checks.

* src/game/los_limit.h is compiled for the host: the rule answers on the right side of the limit, in 32-bit floats.
* The three calls of game.bb:1975, 1981, 1985 (enemy_loop.h) go through SceneHost::EnemyVisible and the other callers of
  EntityVisible do not (the limit is argued for enemies of the building only, D-163 item 4).
* The wrapper tests the limit BEFORE the geometry and draws no random number (EntityVisible has none).
* The limit is above the longest unobstructed line that tests/los_limit_63.py measured in the real rooms (the report tool
  takes minutes, so it is not run here: MEASURED_LONGEST below is the number it printed, D-163 has the runs).

Nothing here ran on a Vita.
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

# The longest visible line between a camera point and an enemy point that tests/los_limit_63.py found in the real rooms
# (D-163 has the command lines and the table); the grid margin of the finest run was 0.43.
MEASURED_LONGEST = 32.82
LIMIT = 40.0

HARNESS = r'''
#include "game/los_limit.h"
#include <cstdio>
using namespace game;
int main() {
    std::printf("%g\n", (double)kEnemyLosLimit);
    // exactly at the limit along each axis: not beyond; a hair past it: beyond
    const float L = kEnemyLosLimit;
    std::printf("%d %d\n", BeyondEnemyLosLimit(0, 0, 0, L, 0, 0), BeyondEnemyLosLimit(0, 0, 0, L * 1.001f, 0, 0));
    std::printf("%d %d\n", BeyondEnemyLosLimit(0, 0, 0, 0, -L, 0), BeyondEnemyLosLimit(0, 0, 0, 0, -L * 1.001f, 0));
    std::printf("%d %d\n", BeyondEnemyLosLimit(1, 2, 3, 1, 2, 3 + L), BeyondEnemyLosLimit(1, 2, 3, 1, 2, 3 + L * 1.001f));
    // the diagonal: the Euclidean distance counts, not the largest axis
    const float a = L * 0.6f;
    std::printf("%d %d\n", BeyondEnemyLosLimit(0, 0, 0, a, a, a), BeyondEnemyLosLimit(0, 0, 0, a * 0.9f, a * 0.9f, a * 0.9f));
    // far below the stack, as an enemy that fell out of the building (game.bb:1995): beyond
    std::printf("%d\n", BeyondEnemyLosLimit(1.55f, -4000.0f, -15.45f, 3.5f, -60.0f, -9.0f));
    // the whole building: the first floor and the last of the second area are never "near"; two points on one floor are
    std::printf("%d\n", BeyondEnemyLosLimit(0.5f, -2.0f, -0.5f, 7.5f, -4.0f, -13.0f));
    return 0;
}
'''


@unittest.skipUnless(CXX, 'no host C++ compiler')
class TestLimitRule(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        d = Path(cls.tmp.name)
        (d / 'h.cpp').write_text(HARNESS)
        subprocess.run([CXX, '-std=c++17', f'-I{SRC}', str(d / 'h.cpp'), '-o', str(d / 'h')], check=True,
                       capture_output=True, text=True)
        cls.out = subprocess.run([str(d / 'h')], check=True, capture_output=True, text=True).stdout.split('\n')

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_the_constant(self):
        self.assertEqual(float(self.out[0]), LIMIT)

    def test_sides_of_the_limit(self):
        self.assertEqual(self.out[1], '0 1')
        self.assertEqual(self.out[2], '0 1')
        self.assertEqual(self.out[3], '0 1')
        self.assertEqual(self.out[4], '1 0')
        self.assertEqual(self.out[5], '1')
        self.assertEqual(self.out[6], '0')

    def test_limit_is_above_the_longest_line_with_a_margin(self):
        self.assertGreaterEqual(LIMIT, MEASURED_LONGEST + 5.0)  # a margin of at least five units over the measurement


class TestWhereItIsApplied(unittest.TestCase):
    def test_the_enemy_loop_uses_the_limited_test_at_its_three_calls_only(self):
        loop = (SRC / 'game/enemy_loop.h').read_text()
        self.assertEqual(len(re.findall(r'h\.EnemyVisible\(enemy\.collider, s\.camera\)', loop)), 3)
        # the glimpses (2146-2147) and every event keep the plain test
        self.assertEqual(len(re.findall(r'h\.EnemyVisible\(', loop)), 3)
        self.assertGreaterEqual(len(re.findall(r'h\.EntityVisible\(', loop)), 2)
        for path in (SRC / 'game/events').glob('*.h'):
            self.assertNotIn('EnemyVisible', path.read_text(), path.name)

    def test_the_wrapper_cuts_before_the_geometry_and_draws_nothing(self):
        host = (SRC / 'game/scene_host.h').read_text()
        body = host[host.index('bool EnemyVisible'):]
        body = body[:body.index('\n    }\n') + 7]
        self.assertLess(body.index('BeyondEnemyLosLimit'), body.index('g_.world.EntityVisible'))
        self.assertNotIn('rng', body)
        self.assertNotIn('Rand', body)
        world = (SRC / 'engine/collision/world.cpp').read_text()
        visible = world[world.index('bool World::EntityVisible'):]
        visible = visible[:visible.index('\n}\n')]
        self.assertNotIn('Rand', visible)  # EntityVisible draws no random number: the RNG order cannot change

    def test_the_header_names_its_number(self):
        text = (SRC / 'game/los_limit.h').read_text()
        self.assertIn(f'constexpr float kEnemyLosLimit = {LIMIT:.1f}f;', text)


if __name__ == '__main__':
    unittest.main()
