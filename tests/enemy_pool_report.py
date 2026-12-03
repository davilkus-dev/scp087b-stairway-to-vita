#!/usr/bin/env python3
"""Counts, from the ORIGINAL text, how many enemies the floor events can keep alive at once (M5 step 5.2, D-143).

    python3 tests/enemy_pool_report.py [maps per section, default 119]

For every `Case ACT_...` of UpdateFloors (game.bb:2905-4376 part A, 4395-5336 part B) it lists the CreateEnemy statements
and the Delete statements of enemies, then reads the generated maps (tests/generation_twin.py: the same Rand order as the
game) to see how many floors of each kind a map has. Three classes decide the bound:

  persistent   creates and nobody deletes it (CELL, CELL_2, TRICK1, TRICK2, BLUR): it stays until RestartGame, unless an
               ILLUSIONS / ILLUSIONS_2 / ENDING_2 event deletes every enemy (`For en = Each ENEMIES ... Delete en`)
  transient    the event deletes its own enemy when the player passes its floor or when its timer runs out
  per event    the most enemies one event makes at once (ENDING_2: 4 clothwanders, a mental and an unknown)

The bound printed is persistent (the worst map) + the largest event + 2 more events running at once (a timer-driven one
and a pass-driven one). It is an ESTIMATE from reading the source, not a measurement: a Delete that uses the global
CurrEnemy deletes whichever enemy was made last, so a precise lifetime needs the events ported (steps 5.3 and 5.4).
CreateEnemy answers Null and logs a GAME: FAIL line if the pool of 16 is ever full.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import generation_twin  # noqa: E402

BB = ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb'
ACT_H = ROOT / 'src/game/act.h'

# Enemies the event makes in one pass (if / else branches are exclusive, read from the source) and whether it frees them.
# (creates, persistent)
EVENT_ENEMIES = {
    'ATTENTION': (1, False), 'MENTAL_TRAP': (1, False), 'LIGHTS': (1, False), 'RUN': (1, False), 'RUN_4': (1, False),
    'RUN_2': (1, False), 'RUN_3': (1, False), 'BIGSTAIRSROOM': (1, False), 'SUDDEN_ATTACK': (1, False),
    'TRANSITION': (1, False), 'ILLUSIONS': (4, False), 'ILLUSIONS_2': (4, False), 'ENDING': (2, False),
    'ENDING_2': (6, False), 'FLASH': (1, False), 'UNKNOWN': (1, False), '173': (1, False), '173_2': (1, False),
    'GORIGHT': (2, False), 'CELL': (1, True), 'CELL_2': (1, True), 'TRICK1': (1, True), 'TRICK2': (1, True),
    'TRICK3': (2, False), 'TRAP': (1, False), 'WAIT': (1, False), 'BEHIND': (1, False), 'CHARGE173': (1, False),
    'CORNER_TRAP': (1, False), 'BLUR': (1, True), 'BROKENROOM': (1, False), 'MAZE': (2, False), 'ELEVATOR': (1, False),
    'HALLWAYTRAP': (2, False),
}


def act_names():
    names = {}
    for m in re.finditer(r'ACT_(\w+)\s*=\s*(\d+)', ACT_H.read_text()):
        names[int(m.group(2))] = m.group(1)
    return names


def source_table():
    lines = BB.read_bytes().decode('cp1252').replace('\r', '').split('\n')
    cases = []
    for n in range(2905, 4377):
        m = re.match(r'^\t{4}Case (ACT_\w+)', lines[n - 1])
        if m:
            cases.append(('A', m.group(1)[4:], n))
    for n in range(4395, 5337):
        m = re.match(r'^\t{3}Case (ACT_\w+)', lines[n - 1])
        if m:
            cases.append(('B', m.group(1)[4:], n))
    rows = []
    for k, (part, name, n) in enumerate(cases):
        nxt = cases[k + 1][2] if k + 1 < len(cases) and cases[k + 1][0] == part else (4376 if part == 'A' else 5336)
        body = range(n, nxt)
        creates = [x for x in body if re.search(r'=\s*CreateEnemy\(', lines[x - 1], re.I)]
        deletes = [x for x in body if re.match(r'\s*Delete (Curr|Enemy|en\b)', lines[x - 1], re.I)]
        if creates or deletes:
            rows.append((part, name, n, creates, deletes))
    return rows


def main():
    maps = int(sys.argv[1]) if len(sys.argv) > 1 else 119
    names = act_names()
    rows = source_table()
    print('CreateEnemy / Delete statements per event (game.bb line numbers):')
    for part, name, n, creates, deletes in rows:
        print(f'  part {part} ACT_{name:<14} case at {n}: creates {creates} deletes {deletes}')
    worst_persistent, worst_all, worst_event = 0, 0, 0
    for section in ('upper', 'lower', 'second'):
        for seed in range(1, maps + 1):
            persistent = total = 0
            for line in generation_twin.generate(seed, section).split('\n'):
                p = line.split()
                if p and p[0] == 'act' and int(p[2]) != 0:
                    name = names.get(int(p[2]))
                    n, keeps = EVENT_ENEMIES.get(name, (0, False))
                    total += n
                    persistent += n if keeps else 0
            worst_persistent = max(worst_persistent, persistent)
            worst_all = max(worst_all, total)
    worst_event = max(n for n, _ in EVENT_ENEMIES.values())
    bound = worst_persistent + worst_event + 2
    print(f'\nmaps read: {3 * maps} ({maps} seeds x upper, lower, second)')
    print(f'worst map: persistent enemies (never freed by their event) = {worst_persistent}')
    print(f'worst map: every enemy its events make in a whole run, if none were ever freed = {worst_all}')
    print(f'largest single event = {worst_event}')
    print(f'estimate of the most alive at once = {worst_persistent} + {worst_event} + 2 = {bound}; pool = 16')
    return bound


if __name__ == '__main__':
    main()
