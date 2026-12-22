"""M5 step 5.1: the UpdateFloors dispatcher and the event files (docs/ARCHITECTURE.md "UpdateFloors and the event files").

Read from the ORIGINAL source: the `Case ACT_*` lines of UpdateFloors part A (game.bb:2905-4376) and part B (4395-5336)
with their line numbers. Checked against what the port has: src/game/update_floors.cpp calls one handler per case, in the
original's order, with the same line numbers in its comments; each event has a header + source pair in src/game/events,
named in CMakeLists.txt, with the line range its comments claim; events/event_state.h includes every header. Nothing
else in the dispatcher: the event steps (5.3, 5.4) must be able to fill their files without touching a shared one.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BB = ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb'
EVENTS = ROOT / 'src/game/events'


def original_cases():
    lines = BB.read_bytes().decode('cp1252').replace('\r', '').split('\n')
    a, b = [], []
    for n in range(2905, 4377):
        m = re.match(r'^\t{4}Case (ACT_\w+)\s*(;.*)?$', lines[n - 1])
        if m:
            a.append((m.group(1), n))
    for n in range(4395, 5337):
        m = re.match(r'^\t{3}Case (ACT_\w+)\s*(;.*)?$', lines[n - 1])
        if m:
            b.append((m.group(1), n))
    return a, b


class Dispatcher(unittest.TestCase):
    def test_the_cases_are_the_originals_in_the_originals_order(self):
        a, b = original_cases()
        self.assertEqual(len(a), 21)
        self.assertEqual(len(b), 37)  # 36 handlers + ACT_DARKNESS (multiplayer only)
        text = (ROOT / 'src/game/update_floors.cpp').read_text()
        part_a, part_b = text.split('Part B, game.bb', 1)
        got_a = re.findall(r'case (ACT_\w+):\s+// (\d+)-\d+', part_a)
        got_b = re.findall(r'case (ACT_\w+):\s+// (\d+)-\d+', part_b)
        self.assertEqual([(c, int(n)) for c, n in got_a], a)
        # part B: everything but the multiplayer-only DARKNESS, which the dispatcher names in a comment
        b_solo = [(c, n) for c, n in b if c != 'ACT_DARKNESS']
        self.assertEqual([(c, int(n)) for c, n in got_b], b_solo)
        self.assertIn('ACT_DARKNESS (5111-5153)', part_b)
        self.assertEqual(dict(b)['ACT_DARKNESS'], 5111)

    def test_loop_and_conditions(self):
        text = (ROOT / 'src/game/update_floors.cpp').read_text()
        self.assertIn('for (int i = 0; i <= kFloorAmount - 1; ++i)', text)       # For i = 0 To flooramount-1
        self.assertIn('if (s.FloorTimer(i) > 0)', text)                           # If FloorTimer(i)>0
        self.assertIn('switch (s.FloorActions(i))', text)
        self.assertIn('switch (s.FloorActions(s.PlayerFloor))', text)
        self.assertIn('s.FloorTimer(s.PlayerFloor) > 0', text)                    # If FloorTimer(PlayerFloor)>0
        # part A runs before part B
        self.assertLess(text.index('Part A'), text.index('Part B'))

    def test_every_event_has_its_pair_of_files(self):
        a, b = original_cases()
        names = {c for c, _ in a} | {c for c, _ in b if c != 'ACT_DARKNESS'}
        headers = sorted(p.name for p in EVENTS.glob('act_*.h'))
        sources = sorted(p.name for p in EVENTS.glob('act_*.cpp'))
        self.assertEqual([h[:-2] for h in headers], [s[:-4] for s in sources])
        self.assertEqual(len(headers), len(names))
        state = (EVENTS / 'event_state.h').read_text()
        cmake = (ROOT / 'CMakeLists.txt').read_text()
        for h in headers:
            self.assertIn(f'#include "game/events/{h}"', state)
        for s in sources:
            self.assertIn(f'src/game/events/{s}', cmake)
        self.assertIn('src/game/events/floor_env.cpp', cmake)

    def test_the_line_ranges_in_the_headers_are_the_cases(self):
        a, b = original_cases()
        for kind, cases in (('A', a), ('B', b)):
            ends = [n - 1 for _, n in cases[1:]] + [4375 if kind == 'A' else 5335]  # End Select is 4376 / 5336
            for (const, start), end in zip(cases, ends):
                if const == 'ACT_DARKNESS':
                    continue
                texts = [p for p in EVENTS.glob('act_*.h') if re.search(rf'\b{const}\b', p.read_text())]
                # the header that names this constant and the range
                ok = any(f'game.bb:{start}-{end}' in p.read_text() for p in texts)
                self.assertTrue(ok, f'{const} part {kind}: game.bb:{start}-{end} is not in its header')

    def test_stubs_are_empty_and_touch_nothing_shared(self):
        for p in EVENTS.glob('act_*.cpp'):
            text = p.read_text()
            if re.search(r'\bAct\w+(All|Player)T\(g\.s, h, g\.snd, env\);', text):
                # an event that step 5.3 / 5.4 filled: one line per handler instantiating its template (tests/test_events_53.py)
                self.assertEqual(len(re.findall(r'\bAct\w+(All|Player)T\(g\.s, h, g\.snd, env\);', text)),
                                 len(re.findall(r'^void Act', text, re.M)), p.name)
                continue
            self.assertIn('stub', text.lower(), p.name)
            self.assertEqual(len(re.findall(r'\{\n    //', text)), len(re.findall(r'^void Act', text, re.M)), p.name)

    def test_floor_env_values(self):
        text = (ROOT / 'src/game/events/floor_env.cpp').read_text()
        # StartX / EndX: the written floats (D-182, OB-015), not the original's Ints 8 and 0
        for needle in ('-6.75f, -0.25f', '-6.5f, -0.5f', 'env.startX = 7.5f;', 'env.endX = 0.5f;', 'env.startX = 0.5f;',
                       'env.endX = 7.5f;'):
            self.assertIn(needle, text)


if __name__ == '__main__':
    unittest.main()
