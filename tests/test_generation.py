"""M5 step 5.1: the proof of exact generation (plan 23, D-126).

The C++ generation of src/game/generation.cpp (CreateMap, the sign texts of CreateFloor, the Rand use of CreateGlimpses,
all on core::blitz::Random) is compiled for the host and compared, for hundreds of seeds and the three sections, with
tests/generation_twin.py, which does not port anything: it INTERPRETS the original game.bb text (tests/bb_interp.py, a
small Blitz3D BASIC interpreter written from the Blitz compiler sources) with the Blitz rules for integers, floats,
conversions and evaluation order. Compared per seed and section, bit for bit: every FloorActions / FloorTimer value, the
room of every floor (and whether it exists), every sign text, the glimpse positions and textures, MapString, the
AmbientTimer and MatchTimer draws, and the Rand state after CreateMap, after CreateGlimpses and at the end.

Nothing runs on a Vita here; the C++ is the file the game builds.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import generation_twin  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'
SECTIONS = ('upper', 'lower', 'second')

HARNESS = r'''
#include "game/generation.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// stdin: lines "<seed> <section>"; stdout: the dump of each, then a line "---".
int main() {
    long long seed;
    char section[16];
    static game::MapPlan plan;
    static char out[1 << 16];
    while (std::scanf("%lld %15s", &seed, section) == 2) {
        game::Section s = game::Section::Upper;
        if (std::strcmp(section, "lower") == 0) s = game::Section::Lower;
        if (std::strcmp(section, "second") == 0) s = game::Section::Second;
        core::blitz::Random rng;
        rng.Seed(static_cast<std::int32_t>(seed));                 // SeedRnd (game.bb:402)
        game::DumpHeader h;
        h.seed = static_cast<std::int32_t>(seed);
        h.ambientTimer = rng.Rand(500, 2000);                      // game.bb:707 Global AmbientTimer = Rand(500,2000)
        game::CreateMap(rng, s, plan);                             // 716
        h.rngAfterMap = rng.SeedValue();
        game::CreateGlimpses(rng, s, plan);                        // 719 (returns at once for the second area)
        h.rngAfterGlimpses = rng.SeedValue();
        h.matchTimer = rng.Rand(15600, 30000);                     // 847 Global MatchTimer = Rand(15600,30000)
        h.rngFinal = rng.SeedValue();
        const int n = game::GenerationDump(h, s, plan, out, sizeof out);
        if (n >= static_cast<int>(sizeof out)) { std::puts("DUMP TOO LONG"); return 2; }
        std::fputs(out, stdout);
        std::puts("---");
    }
    return 0;
}
'''


def seeds():
    """Hundreds of seeds: the edges of SeedRnd (seed & 0x7fffffff, 0 becomes 1) and a spread of ordinary ones."""
    edge = [0, 1, 2, 3, 7, 87, 12345, 2147483646, 2147483647, 2147483648 - 2 ** 32, -1, -2, 2 ** 31 - 2 ** 32,
            1234567890 - 2 ** 32 * 0]
    state = 87087
    spread = []
    for _ in range(240):
        state = (state * 1103515245 + 12345) & 0x7fffffff
        spread.append(state)
    return edge + spread


class GenerationProof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='gen_proof_')
        harness = Path(cls.tmp) / 'harness.cpp'
        harness.write_text(HARNESS)
        exe = Path(cls.tmp) / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-ffp-contract=off', f'-I{SRC}', str(harness),
               str(SRC / 'game' / 'generation.cpp'), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o', str(exe)]
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError('compiling the generation harness failed:\n' + result.stderr)
        cls.seeds = seeds()
        stdin = ''.join(f'{s} {sec}\n' for s in cls.seeds for sec in SECTIONS)
        run = subprocess.run([str(exe)], input=stdin, capture_output=True, text=True)
        if run.returncode != 0:
            raise RuntimeError('the generation harness failed:\n' + run.stdout[-400:] + run.stderr)
        cls.dumps = run.stdout.split('---\n')[:-1]
        cls.cases = [(s, sec) for s in cls.seeds for sec in SECTIONS]

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_every_seed_and_section_is_bit_identical(self):
        self.assertEqual(len(self.dumps), len(self.cases))
        self.assertGreaterEqual(len(self.seeds), 200)
        for (seed, section), cpp in zip(self.cases, self.dumps):
            twin = generation_twin.generate(seed, section)
            if twin != cpp:
                a, b = twin.splitlines(), cpp.splitlines()
                for k, (x, y) in enumerate(zip(a, b)):
                    if x != y:
                        self.fail(f'seed {seed} {section}: first difference at dump line {k + 1}\n'
                                  f'  twin (original text): {x}\n  C++ port            : {y}')
                self.fail(f'seed {seed} {section}: the dumps differ in length ({len(a)} lines against {len(b)})')

    def test_the_dump_has_the_expected_shape(self):
        by_case = dict(zip(self.cases, self.dumps))
        for sec in SECTIONS:
            lines = by_case[(1, sec)].splitlines()
            self.assertEqual(lines[0], f'seed=1 section={sec}')
            self.assertEqual(sum(1 for l in lines if l.startswith('act ')), 211)
        # the three starts: which floors exist
        upper = by_case[(1, 'upper')]
        lower = by_case[(1, 'lower')]
        second = by_case[(1, 'second')]
        self.assertIn('\nfloor 0 gfx/map0.x -\n', upper)
        self.assertNotIn('\nfloor 0 ', lower)
        self.assertIn('\nfloor 49 gfx/map_a1_transition.x ', lower)
        self.assertNotIn('\nfloor 135 ', second)
        self.assertIn('\nfloor 140 gfx/map0_a2.x -\n', second)
        self.assertIn('\nfloor 200 gfx/endingscene.b3d ', upper)
        for dump in (upper, lower, second):
            floors = [int(l.split()[1]) for l in dump.splitlines() if l.startswith('floor ')]
            self.assertEqual(floors.count(140), 1)
            self.assertEqual(floors.count(200), 1)
            self.assertEqual(floors, sorted(floors))                 # ascending: the first area, the second, then 200
            self.assertTrue(all(f <= 135 or 140 <= f <= 170 or f == 200 for f in floors))
        # glimpses: none in the second area
        self.assertNotIn('\nglimpse ', second)
        self.assertIn('\nglimpse ', upper)

    def test_the_proof_is_sensitive_to_the_compiler_facts_it_rests_on(self):
        # Two beliefs the docs had wrong and the compiler sources settle: the For bound is evaluated before EVERY pass
        # (stmtnode.cpp:350), and the call arguments of CreateGlimpse run z, texture, x (tile.cpp:92-135). The twin that
        # assumes the old beliefs must differ from the C++ port, so the comparison above would catch a regression.
        by_case = dict(zip(self.cases, self.dumps))
        differs_once = differs_ltr = 0
        for seed in self.seeds[:12]:
            for sec in ('upper', 'lower'):
                differs_once += generation_twin.generate(seed, sec, for_bound_once=True) != by_case[(seed, sec)]
                differs_ltr += generation_twin.generate(seed, sec, eval_order='ltr') != by_case[(seed, sec)]
        self.assertGreater(differs_once, 0)
        self.assertGreater(differs_ltr, 0)

    def test_fixed_floors(self):
        by_case = dict(zip(self.cases, self.dumps))
        for seed in self.seeds[:20]:
            lines = by_case[(seed, 'upper')].splitlines()
            acts = {}
            for l in lines:
                if l.startswith('act '):
                    _, i, a, t = l.split()
                    acts[int(i)] = (int(a), int(t))
            self.assertEqual(acts[1], (8, 1))          # PROCEED
            self.assertEqual(acts[7], (13, 1))         # LOCK
            self.assertEqual(acts[50], (43, 1))        # TRANSITION
            self.assertEqual(acts[92], (45, 1))        # ELEVATOR_START
            self.assertEqual(acts[126], (46, 1))       # ELEVATOR_END
            self.assertEqual(acts[127], (25, 1))       # ENDING
            self.assertEqual(acts[128], (33, 2))       # NOTHING
            self.assertEqual(acts[163], (42, 1))       # ENDING_2 (even(162) + 1)
            self.assertEqual(acts[199][1], 2)
            self.assertEqual(acts[200][1], 2)


if __name__ == '__main__':
    unittest.main()
