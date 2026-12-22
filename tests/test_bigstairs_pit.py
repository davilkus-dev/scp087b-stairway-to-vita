"""OB-044 (D-195, both balances): no map has the pit of map12 in the way of the big stairs, and nothing else changes.

src/game/generation.cpp is compiled twice for the host: as it is, and with the block between `// OB-044 begin` and
`// OB-044 end` taken out (the generation as it was before the repair). Both make the maps of the same 4,500 seeds in
every section, with the Rand draws of game.bb:707, 716, 719 and 847 around them; the dumps hold every FloorActions /
FloorTimer value, the room and sign text of every floor, the glimpses, MapString and the generator's state.

Checked: a map that had the problem differs ONLY in the room of the floor two above the big stairs' room (map12 ->
map, "99" in MapString), and in the FloorTimer of that floor's event if it was ACT_ATTENTION (0: it never starts), and has it no longer; every other map is byte for byte the same. The repaired maps are also
compared with the original's text by tests/test_generation.py (tests/bb_fixes_6.py). Host only, nothing runs on a Vita.
"""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import generation_twin  # noqa: E402
import test_generation  # noqa: E402

SRC = ROOT / 'src'
CXX = test_generation.CXX
SEEDS = range(1, 4501)
SECTIONS = test_generation.SECTIONS


def dumps(workdir, name, generation_cpp):
    work = workdir / name
    work.mkdir()
    (work / 'generation.cpp').write_text(generation_cpp)
    (work / 'main.cpp').write_text(test_generation.HARNESS)
    exe = work / 'gen'
    subprocess.run([CXX, '-std=c++17', '-O2', '-ffp-contract=off', f'-I{SRC}', str(work / 'main.cpp'),
                    str(work / 'generation.cpp'), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o', str(exe)], check=True)
    stdin = ''.join(f'{seed} {section}\n' for seed in SEEDS for section in SECTIONS)
    out = subprocess.run([str(exe)], input=stdin, capture_output=True, text=True, check=True).stdout
    return out.split('---\n')[:-1]


def parse(dump):
    acts, floors, mapstring = {}, {}, ''
    for line in dump.splitlines():
        word = line.split(' ')
        if word[0] == 'act':
            acts[int(word[1])] = (int(word[2]), int(word[3]))
        elif word[0] == 'floor':
            floors[int(word[1])] = (word[2], word[3])
        elif word[0] == 'mapstring':
            mapstring = word[1]
    return acts, floors, mapstring


@unittest.skipIf(CXX is None, 'no C++ compiler')
class BigStairsPit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = (SRC / 'game' / 'generation.cpp').read_text()
        begin = source.index('        // OB-044 begin')
        end = source.index('// OB-044 end\n') + len('// OB-044 end\n')
        with tempfile.TemporaryDirectory() as tmp:
            cls.now = dumps(Path(tmp), 'now', source)
            cls.before = dumps(Path(tmp), 'before', source[:begin] + source[end:])
        act = (SRC / 'game' / 'act.h').read_text()
        cls.big_stairs = int(act.split('ACT_BIGSTAIRSROOM = ')[1].split(',')[0].split()[0])
        cls.attention = int(act.split('ACT_ATTENTION = ')[1].split(',')[0].split(';')[0].split()[0])
        cls.cases = [(seed, section) for seed in SEEDS for section in SECTIONS]

    def sealed(self, dump):
        """The floors of map12 two floors above the room of the big stairs."""
        acts, floors, _ = parse(dump)
        return [f - 3 for f, (action, timer) in acts.items()
                if action == self.big_stairs and timer > 0 and floors.get(f - 3, ('',))[0] == 'gfx/map12.x']

    def test_only_the_maps_that_had_the_problem_change_and_they_lose_it(self):
        self.assertEqual(len(self.now), len(self.cases))
        self.assertEqual(len(self.before), len(self.cases))
        found = {section: 0 for section in SECTIONS}
        by_attention = 0
        for (seed, section), now, before in zip(self.cases, self.now, self.before):
            where = self.sealed(before)
            self.assertEqual(self.sealed(now), [], f'seed {seed} {section}')
            if not where:
                self.assertEqual(now, before, f'seed {seed} {section}: a map without the problem changed')
                continue
            self.assertEqual(len(where), 1)
            floor = where[0]
            found[section] += 1
            acts, floors_before, text_before = parse(before)
            by_attention += acts[floor + 1][0] == self.attention
            expected = before.replace(f'\nfloor {floor} gfx/map12.x ', f'\nfloor {floor} gfx/map.x ')
            if acts[floor + 1][0] == self.attention:  # its monster would close the plain hall: the event never starts
                action, timer = acts[floor + 1]
                old_line = f'act {floor + 1} {action} {timer}\n'
                self.assertEqual(expected.count(old_line), 1)
                expected = expected.replace(old_line, f'act {floor + 1} {action} 0\n')
            _, floors_now, text_now = parse(now)
            at = 2 * floor  # two characters per floor of the first area
            if section == 'lower':
                at = 2 * (floor - 49)
            self.assertEqual(text_before[at:at + 2], '12', f'seed {seed} {section}')
            expected = expected.replace(f'mapstring {text_before}', f'mapstring {text_before[:at]}99{text_before[at + 2:]}')
            self.assertEqual(now, expected, f'seed {seed} {section}: something else changed')
            self.assertEqual(floors_now[floor][1], floors_before[floor][1])  # the same sign
        # about 3 maps in 100 of the two sections that have the big stairs (BALANCE.md section B); none in the second area
        for section in ('upper', 'lower'):
            self.assertGreater(found[section], 80, found)
        self.assertEqual(found['second'], 0)
        self.assertGreater(by_attention, 0, 'ACT_ATTENTION\'s own map12 is covered too')
        print(f'\nOB-044 over {len(SEEDS)} seeds per section: {found} maps repaired, {by_attention} of them where the '
              'room was ACT_ATTENTION\'s')

    def test_the_repaired_maps_are_the_originals_with_the_one_edit(self):
        repaired = [(case, now) for case, now, before in zip(self.cases, self.now, self.before) if now != before]
        for (seed, section), now in repaired[:40]:
            self.assertEqual(now, generation_twin.generate(seed, section), f'seed {seed} {section}')


if __name__ == '__main__':
    unittest.main()
