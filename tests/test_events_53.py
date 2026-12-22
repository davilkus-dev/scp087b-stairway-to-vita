"""M5 step 5.3: the proof of the small floor events (D-126: logic exact; D-144).

The C++ templates of src/game/events/act_*.h (38 events, part A and part B) are compiled for the host with a RECORDING host
(tests/events_harness_53.py). The same scripts are run by tests/events_twin_53.py, which does not port anything: it
INTERPRETS the original text of UpdateFloors (game.bb:2885-5339, with the Cases of step 5.4 emptied), CreateEnemy,
CreateObject, Distance2, min / max with tests/bb_interp.py (Blitz3D rules: x86 order of sibling operands, the For bound before
every pass, non-short-circuit And / Or, Each and Delete, a deleted object equal to Null, Int and Float variables by their
declarations). Both print a trace: every Blitz command that changes something with its arguments as IEEE bit patterns, every
Rand / Rnd call, every sound command, a FT line (FloorActions / FloorTimer of the event's floor) and a STATE line every few
ticks (the Globals the events touch, every enemy's fields, the objects, a digest of all floors, the RNG state). The two traces
must be equal line for line.

The scenarios: for each event, both parities of the floor, several behaviours of the player (stays and is left alone, stays
and is hunted: he is put on the enemies' positions, walks away downstairs or upstairs, wanders between floors), positions
drawn from the points the original's own Distance2 calls name (found in its text) and from the floor, a different salt every
tick for EntityVisible / EntityInView / ChannelPlaying, and mixed maps with six events at once (where the global CurrEnemy is
overwritten by another event: the original stops with "Object does not exist", the harness stops on the same statement).

NOT proven here (and why): collisions, picks, visibility, the animation sampling and the audio themselves are the engine's
(M4, tested on the Vita); here they are inputs (the oracle and the model world, the same function in both languages). The
three loads (the spider, the radio, the brick texture) and the objects are one trace line each. What the game host does with
them (small_events_host.cpp, resources.cpp) is not run. Nothing here ran on a Vita.
"""
import random
import re
import shutil
import sys
import tempfile
import unittest
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import bb_fixes_2  # noqa: E402
import bb_fixes_3  # noqa: E402
import events_harness_53 as eh  # noqa: E402
import events_twin_53 as et  # noqa: E402
import hunt_twin as ht  # noqa: E402
from bb_interp import f32  # noqa: E402

hx = ht.hx
SRC = ROOT / 'src'
# original-plus-repair (D-181, D-182), as the twin runs it
SOURCE = bb_fixes_2.apply(bb_fixes_3.apply('game.bb', (
    ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb').read_bytes().decode('cp1252').replace('\r', '').split('\n')))

# The 38 events of this step. `floors` are the floors the scenarios put the event on (the opening radio call counts down on
# floor 1 whatever PlayerFloor is only while the player is there, so PROCEED lives on floor 1).
MY_EVENTS = ['PROCEED', 'RADIO2', 'RADIO3', 'RADIO4', 'SPIDER', 'RANDOM_SOUND', 'FLASH', 'TURNAROUND', 'UNKNOWN', 'LIGHTS',
             'LIGHT', 'STEPS', 'BREATH', 'RUN', 'RUN_2', 'RUN_3', 'RUN_4', '173', 'GORIGHT', 'CELL', 'CELL_2', 'LOCK',
             'TRICK1', 'TRICK2', 'TRICK3', 'TRAP', 'ROAR', 'WAIT', 'BEHIND', 'CHARGE173', 'CORNER_TRAP', 'BLUR',
             'BROKENROOM', 'MAZE', 'HALLWAYTRAP', 'ATTENTION', 'MENTAL_TRAP', 'SUDDEN_ATTACK']
FLOORS = {'PROCEED': [1]}
TICKS = {'CELL': 3300, 'CELL_2': 3300, 'STEPS': 1200, 'BREATH': 1200, 'GORIGHT': 2600, 'LOCK': 1100, 'RANDOM_SOUND': 1200,
         'TRAP': 1100, 'HALLWAYTRAP': 300, 'UNKNOWN': 150, 'TRICK3': 300, 'FLASH': 120, 'TURNAROUND': 80, 'SPIDER': 120,
         'ROAR': 450, 'WAIT': 600, 'BEHIND': 750, 'SUDDEN_ATTACK': 450, 'PROCEED': 300, 'RADIO2': 200, 'RADIO3': 200,
         'RADIO4': 200, 'LIGHT': 400, 'LIGHTS': 650, 'BROKENROOM': 400, 'MAZE': 300, 'CHARGE173': 200,
         'CORNER_TRAP': 200, 'BLUR': 200, 'TRICK1': 500, 'TRICK2': 500}
DEFAULT_TICKS = 700
# How far the FloorTimer of an event must get in at least one scenario (its last stage in the original).
MIN_TIMER = {'BROKENROOM': 3, 'CELL': 3001, 'CELL_2': 3001, 'GORIGHT': 2400, 'LOCK': 990, 'RUN': 450, 'RUN_2': 449,
             'RUN_3': 449, 'RUN_4': 450, 'TRAP': 990, 'WAIT': 399, 'BEHIND': 599, 'ROAR': 369, 'HALLWAYTRAP': 199,
             'UNKNOWN': 60, 'LIGHTS': 499, 'LIGHT': 339, 'MAZE': 3, 'MENTAL_TRAP': 3, 'SUDDEN_ATTACK': 349,
             'PROCEED': 199, 'FLASH': 40, '173': 10001}
VARIANTS = ['peaceful', 'hunted', 'down', 'up', 'wander']


def act_ids():
    text = (SRC / 'game' / 'act.h').read_text()
    return {m.group(1): int(m.group(2)) for m in re.finditer(r'ACT_(\w+) = (\d+)', text)}


ACT = act_ids()


# -- the points the original's own Distance2 calls name -----------------------------------------------------------------
def case_text(name):
    """The lines of every `Case ACT_<name>` of UpdateFloors (part A and part B), as one string."""
    marks = []
    for n in range(et.UF_FIRST, et.UF_LAST + 1):
        m = re.match(r'\s*Case ACT_(\w+)', SOURCE[n - 1])
        if m:
            marks.append((n, m.group(1).upper()))
        elif re.match(r'\s*End Select', SOURCE[n - 1]):
            marks.append((n, None))
    out = []
    for k, (n, nm) in enumerate(marks):
        if nm == name and k + 1 < len(marks):
            out.extend(SOURCE[n:marks[k + 1][0] - 1])
    return '\n'.join(out)


def split_args(text, start):
    """The three top-level arguments of the call whose '(' is at text[start - 1], or None."""
    depth, cur, args = 0, '', []
    for ch in text[start:]:
        if ch == '(':
            depth += 1
        elif ch == ')':
            if depth == 0:
                args.append(cur)
                return args
            depth -= 1
        if ch == ',' and depth == 0:
            args.append(cur)
            cur = ''
        else:
            cur += ch
    return None


def hot_points(name, floor):
    """Positions that the original's `Distance2(a, b, c)` tests of this event name, for `floor`."""
    text = case_text(name).lower().replace('#', '')
    text = re.sub(r'entityx\(collider\)', 'cx', text)
    text = re.sub(r'entityy\(collider\)', 'cy', text)
    text = re.sub(r'entityz\(collider\)', 'cz', text)
    even = floor % 2 == 0
    floory = float(-1 - (floor - 1) * 2)
    points = set()
    for floorz in ((-6.5, -6.75) if even else (-0.5, -0.25)):
        for offset in (1, -1):
            env = dict(floorx=4.0, floory=floory, floorz=floorz, startx=7.5 if even else 0.5, endx=0.5 if even else 7.5,
                       offset=offset, cx=4.0, cy=floory, cz=floorz)
            for m in re.finditer(r'distance2\(', text):
                args = split_args(text, m.end())
                if args is None or len(args) != 3:
                    continue
                try:
                    p = tuple(float(eval(a, {'__builtins__': {}}, env)) for a in args)  # noqa: S307 (own arithmetic)
                except Exception:  # an argument that names an enemy: not a fixed point
                    continue
                points.add(tuple(f32(v) for v in p))
            points.add((f32(env['floorx']), f32(floory), f32(floorz)))
            points.add((f32(float(env['startx'])), f32(floory), f32(floorz)))
            points.add((f32(float(env['endx'])), f32(floory), f32(floorz)))
    # The two tests of ACT_CORNER_TRAP are a box on the collider's X and Z, not a Distance2.
    points.add((f32(5.35), f32(floory - 0.5), f32(-9.9)))
    points.add((f32(2.5), f32(floory - 0.5), f32(2.75)))
    # ACT_BROKENROOM tests Distance2 to the radio entity it made, not to a fixed point (5174-5177)
    points.add((f32(-1.15), f32(floory - 0.5), f32(-18.8)))
    return sorted(points)


# -- scripts -------------------------------------------------------------------------------------------------------------
def v3(p):
    return ' '.join(hx(f32(c)) for c in p)


def player_tick(rng, points, floory, last, near_chance, same_x=False):
    """One tick's lines for the player's position, the camera and the hunt."""
    out = []
    roll = rng.random()
    if roll < 0.35 and points:
        x, y, z = rng.choice(points)
        radius = rng.choice([0.0, 0.0, 0.15, 0.5, 1.2])
        a = rng.random() * 6.2831853
        pos = (x + radius * 0.7 * rng.uniform(-1, 1), y + rng.uniform(-0.1, 0.1) * (radius > 0), z + radius * 0.7 * rng.uniform(-1, 1))
    elif roll < 0.55:
        pos = (rng.uniform(-1.0, 9.0), floory + rng.uniform(-0.6, 0.6), rng.uniform(-16.0, 6.0))
    else:
        pos = last
    out.append('player ' + v3(pos))
    out.append('camera ' + v3((pos[0], pos[1] + 0.58, pos[2])))
    if rng.random() < near_chance * 0.5 + 0.01:
        # the enemies walk in the real game (UpdateEnemies, step 5.2); here they are put somewhere else now and then
        out.append(f'enemy {rng.randint(1, 3)} {v3((rng.uniform(-1.0, 9.0), floory - 0.5 + rng.uniform(-0.5, 0.5), rng.uniform(-16.0, 6.0)))}')
    if rng.random() < near_chance:
        k = rng.randint(1, 3)
        dx = rng.choice([0.0, 0.02] if same_x else [0.0, 0.02, 0.3, 0.6, 1.0, 2.0]) * rng.choice([-1, 1])
        dz = rng.choice([0.0, 0.3, 0.6, 1.0]) * rng.choice([-1, 1])
        out.append(f'near {k} {hx(f32(dx))} {hx(f32(rng.uniform(-0.3, 0.3)))} {hx(f32(dz))}')
    return out, pos


def single_script(name, floor, variant, seed, ticks=None):
    """One event on one floor, the player behaving as `variant`. Returns the script lines."""
    rng = random.Random(f'{name}/{floor}/{variant}/{seed}')
    act = ACT[name]
    floory = float(-1 - (floor - 1) * 2)
    points = hot_points(name, floor)
    if name == 'MAZE' and variant != 'peaceful':
        # standing near the enemy's start cancels the event (5209-5223) before the kill rule is reached: keep away
        points = [p for p in points if not (abs(p[0] - 10.5) < 1.2 and abs(p[2] + 17.5) < 1.2)
                  and not (abs(p[0] + 2.5) < 1.2 and abs(p[2] - 11.5) < 1.2)]
    n = ticks if ticks is not None else TICKS.get(name, DEFAULT_TICKS)
    near_chance = {'peaceful': 0.0, 'hunted': 0.12}.get(variant, 0.05)
    # CELL and CELL_2 fire when the camera is within 0.05 of the enemy's X and Rand(300) = 1 (about once in 300 ticks)
    same_x = name in ('CELL', 'CELL_2') and variant == 'hunted'
    if same_x:
        near_chance = 0.95
    t0 = 1
    if name in ('RADIO2', 'RADIO3', 'RADIO4'):
        t0 = rng.randint(1, 150)  # FloorTimer(temp) = Rand(150)
    elif name == 'FLASH':
        t0 = rng.randint(1, 3)  # FloorTimer(temp) = Rand(1,3)
    lines = ['reset', f'rng {rng.randint(1, 2 ** 30)}', f'fl {floor} {act} {t0}']
    pf = floor
    lines.append(f'floor {pf}')
    last = (4.0, floory, -3.0)
    switch = rng.randint(n // 6, n // 2)
    # 'peaceful': the player only goes to the trigger points for a while, then stays far above the enemies (no kill), so
    # that the sequences that end on their own end
    phase = rng.randint(30, 150) if variant == 'peaceful' else n
    if name == 'GORIGHT' and variant == 'peaceful':
        phase = 0  # the sequence ends (timer 2400) only if the player never goes near (6.4, -11.5) before 2000
    for t in range(n):
        if variant == 'down' and t == switch:
            pf = floor + 1
            lines.append(f'floor {pf}')
        elif variant == 'up' and t == switch:
            pf = floor - 1
            lines.append(f'floor {pf}')
        elif variant == 'up' and t == switch + n // 6:
            pf = floor
            lines.append(f'floor {pf}')
        elif variant == 'wander' and t % 40 == 39:
            pf = floor + rng.choice([-1, 0, 0, 0, 1])
            lines.append(f'floor {pf}')
        lines.append(f'salt {rng.randint(0, 2 ** 31)}')
        if t < phase:
            extra, last = player_tick(rng, points, floory, last, near_chance, same_x)
        else:
            last = (4.0, floory + 6.0, -3.0)
            extra = ['player ' + v3(last), 'camera ' + v3((last[0], last[1] + 0.58, last[2]))]
        lines += extra
        lines.append('tick')
        lines.append(f'show {floor}')
        if t % 25 == 24:
            lines.append('state')
    lines.append('state')
    return lines


def mixed_script(seed, ticks=900):
    """Six events at once on neighbouring floors; the player walks between them."""
    rng = random.Random(f'mixed/{seed}')
    names = rng.sample(MY_EVENTS, 6)
    lines = ['reset', f'rng {rng.randint(1, 2 ** 30)}']
    floors = {}
    base = rng.randint(3, 40)
    for k, name in enumerate(names):
        f = base + k
        if name == 'PROCEED':
            f = 1
        floors[f] = name
        lines.append(f'fl {f} {ACT[name]} {rng.choice([1, 1, 1, 2])}')
    pf = base
    lines.append(f'floor {pf}')
    last = (4.0, float(-1 - (pf - 1) * 2), -3.0)
    for t in range(ticks):
        if t % 30 == 29:
            pf = max(0, pf + rng.choice([-1, -1, 0, 1, 1, 1]))
            lines.append(f'floor {pf}')
        lines.append(f'salt {rng.randint(0, 2 ** 31)}')
        floory = float(-1 - (pf - 1) * 2)
        pts = hot_points(floors[pf], pf) if pf in floors else []
        extra, last = player_tick(rng, pts, floory, last, 0.1)
        lines += extra
        lines.append('tick')
        if t % 30 == 0:
            lines.append('state')
    lines.append('state')
    return lines


# -- injected states: the timers the Case compares against, with and without enemies in the variables -------------------
def timer_constants(name):
    text = case_text(name).lower()
    values = {1, 2, 3}
    for m in re.finditer(r'floortimer\([^)]*\)\s*(?:=|<>|<=|>=|<|>)\s*(-?\d+)', text):
        k = int(m.group(1))
        values.update(v for v in (k - 1, k, k + 1) if 1 <= v < 11000)
    return sorted(values)


def inject_script(name, floor, timer, with_enemies, seed):
    """Reset, put the event into FloorTimer = `timer` at once (as if it had run up to there), optionally give the enemy
    variables live enemies near the floor's points, and run a few ticks with the player near them."""
    rng = random.Random(f'inject/{name}/{floor}/{timer}/{with_enemies}/{seed}')
    floory = float(-1 - (floor - 1) * 2)
    points = hot_points(name, floor)
    lines = ['reset', f'rng {rng.randint(1, 2 ** 30)}', f'fl {floor} {ACT[name]} {timer}', f'floor {floor}']
    if with_enemies:
        for var in ('CurrEnemy', 'EnemyRedmist', 'EnemyClothwander', 'EnemyClothwander2'):
            x, y, z = rng.choice(points)
            lines.append(f'spawn {var} {v3((x + rng.uniform(-0.5, 0.5), y, z + rng.uniform(-0.5, 0.5)))} 502')
    last = (4.0, floory, -3.0)
    for t in range(4):
        lines.append(f'salt {rng.randint(0, 2 ** 31)}')
        extra, last = player_tick(rng, points, floory, last, 0.4 if with_enemies else 0.0)
        lines += extra
        lines.append('tick')
        lines.append(f'show {floor}')
    lines.append('state')
    return lines


# -- running both sides ---------------------------------------------------------------------------------------------------
def stop_line(trace):
    return trace[-1].split()[1] if trace and trace[-1].startswith('STOP') else None


class Base(unittest.TestCase):
    exe = None
    tmp = None
    twin = None
    src = SRC

    @classmethod
    def setUpClass(cls):
        if eh.CXX is None:
            raise unittest.SkipTest('no C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='events53_')
        try:
            cls.exe = eh.build(cls.tmp, cls.src)
        except RuntimeError as exc:
            raise AssertionError('the harness does not compile:\n' + str(exc))
        cls.twin = et.EventsTwin()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def run_cpp(self, lines):
        path = Path(self.tmp) / 'script.txt'
        path.write_text('\n'.join(lines) + '\n')
        out = subprocess.run([str(self.exe), str(path)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stderr[-2000:])
        return out.stdout.splitlines()

    def run_twin(self, lines):
        self.twin.reset53()
        return self.twin.run(lines)

    @staticmethod
    def erase_line(line):
        return 'STOP' if line.startswith('STOP') else line

    @staticmethod
    def first_difference(a, b):
        for k in range(max(len(a), len(b))):
            x = a[k] if k < len(a) else '<end>'
            y = b[k] if k < len(b) else '<end>'
            if x != y:
                return k
        return None

    def compare(self, lines, label, same_stop_line=True):
        a = self.run_twin(lines)
        b = self.run_cpp(lines)
        raw = a
        if not same_stop_line:  # the statements are compared by position in the trace, not by their line
            a, b = [self.erase_line(x) for x in a], [self.erase_line(x) for x in b]
        k = self.first_difference(a, b)
        if k is not None:
            lo = max(0, k - 6)
            self.fail(f'{label}: traces differ at line {k}\n  original: ' + '\n            '.join(a[lo:k + 2])
                      + '\n  C++      : ' + '\n            '.join(b[lo:k + 2]))
        if same_stop_line:
            self.assertEqual(stop_line(a), stop_line(b), label)
        return raw


class Events53(Base):
    cache = {}

    def scenario(self, name, floor, variant):
        key = (name, floor, variant)
        if key not in Events53.cache:
            Events53.cache[key] = self.compare(single_script(name, floor, variant, 1), f'{name} floor {floor} {variant}')
        return Events53.cache[key]

    def all_scenarios(self):
        for name in MY_EVENTS:
            for floor in FLOORS.get(name, [12, 13]):
                for variant in VARIANTS:
                    yield name, floor, variant, self.scenario(name, floor, variant)

    # -- the events ------------------------------------------------------------------------------------------------------
    def test_a_every_event_one_floor(self):
        """Each event, both parities, five behaviours of the player: the traces are equal line for line."""
        count = ticks = lines = 0
        for _name, _floor, _variant, trace in self.all_scenarios():
            count += 1
            ticks += sum(1 for l in trace if l.startswith('TICK'))
            lines += len(trace)
        self.assertGreater(count, 150)
        print(f'\nevents_53 one-floor scenarios: {count}, {ticks} ticks, {lines} trace lines, equal line for line')

    def test_b_sequences_run_through(self):
        """Not vacuous: over its scenarios each event reaches the end of its sequence, and each one that can kill does."""
        report = []
        for name in MY_EVENTS:
            text = case_text(name).lower()
            ends = False
            kills = False
            maxtimer = 0
            commands = 0
            for n, floor, variant, trace in self.all_scenarios():
                if n != name:
                    continue
                timers = [int(l.split()[3]) for l in trace if l.startswith('FT ')]
                maxtimer = max([maxtimer] + timers)
                if any(a >= 1 and b == 0 for a, b in zip(timers, timers[1:])):
                    ends = True
                if any(l.startswith('STATE') and int(l.split()[2]) >= 1 for l in trace):
                    kills = True
                commands += sum(1 for l in trace if not l.startswith(('TICK', 'FT ', 'STATE')))
            self.assertGreaterEqual(maxtimer, MIN_TIMER.get(name, 1), f'{name}: the sequence did not get far enough')
            has_kill = 'killtimer' in text
            has_end = re.search(r'floortimer\([^)]*\)\s*=\s*(0|-1)\b', text) is not None
            report.append(f'{name:14s} timer max {maxtimer:5d}  ends {"yes" if ends else "no ":3s} kills '
                          f'{"yes" if kills else "no "}  commands {commands}')
            self.assertGreater(commands, 0, f'{name}: nothing was traced')
            if has_kill:
                self.assertTrue(kills, f'{name}: no scenario reached the kill rule')
            if has_end:
                self.assertTrue(ends, f'{name}: no scenario reached the end of the sequence')
        print('\nevents_53 coverage over the one-floor scenarios (timer max, end reached, kill reached, traced commands):')
        print('\n'.join('  ' + r for r in report))

    def test_c_injected_timers(self):
        """The original's own timer constants, entered at once, with and without live enemies in the variables: the two
        sides stop (or do not) on the same statement and agree on everything else."""
        stops = runs = 0
        for name in MY_EVENTS:
            for floor in FLOORS.get(name, [12, 13]):
                values = timer_constants(name)
                if len(values) > 40:
                    values = values[:3] + values[3:][::max(1, len(values) // 37)]
                for timer in values:
                    for with_enemies in (False, True):
                        trace = self.compare(inject_script(name, floor, timer, with_enemies, 1),
                                             f'inject {name} floor {floor} timer {timer} enemies {with_enemies}')
                        runs += 1
                        stops += stop_line(trace) is not None
        self.assertGreater(runs, 1500)
        print(f'\nevents_53 injected timers: {runs} scenarios, {stops} of them end in the original\'s "Object does not '
              f'exist" on the same statement in both')

    def test_d_mixed_maps(self):
        stops = 0
        for seed in range(1, 25):
            trace = self.compare(mixed_script(seed), f'mixed {seed}', same_stop_line=False)
            stops += stop_line(trace) is not None
        print(f'\nevents_53 mixed maps: 24 scenarios with six events at once, {stops} ended in "Object does not exist"')

    def test_e_whole_run_is_deterministic(self):
        lines = single_script('WAIT', 12, 'hunted', 7)
        self.assertEqual(self.run_cpp(lines), self.run_cpp(lines))


# -- the comparison is not vacuous: a changed handler must be caught --------------------------------------------------------
class Mutations53(unittest.TestCase):
    """Copies src/, changes one line of one event the way a porting slip would, rebuilds the harness and requires the
    comparison with the original text to fail on a scenario that reaches the line."""

    MUTATIONS = [
        # (event header, old text, new text, scenario)
        ('act_cell.h', 'const bool lucky = h.Rand(300, 1) == 1;\n            if (sameX && lucky) {',
         'if (sameX && h.Rand(300, 1) == 1) {', ('CELL', 12, 'hunted')),                      # And short-circuited
        ('act_run.h', 'e->speed = s.balance.runSpeed;', 'e->speed = 0.036f;', ('RUN', 12, 'peaceful')),    # a constant
        ('act_steps.h', '% 150 < h.Rand(50, 1)', '% 150 < 25', ('STEPS', 12, 'peaceful')),    # a draw dropped
        ('act_random_sound.h', 'h.TranslateEntity(s.collider, tx, ty, tz);', 'h.TranslateEntity(s.collider, ty, tz, tx);',
         ('RANDOM_SOUND', 12, 'peaceful')),                                                    # arguments of the draws mixed
        ('act_trick1.h', 'if (DistanceTo(s, h, *e) < 0.8f) {', 'if (DistanceTo(s, h, *e) < 0.7f) {',
         ('TRICK1', 12, 'hunted')),                                                            # a kill distance
        ('act_mental_trap.h', 's.FloorTimer(i) = 3 + h.Rand(0, 2);', 's.FloorTimer(i) = 3 + h.Rand(0, 1);',
         ('MENTAL_TRAP', 12, 'peaceful')),                                                     # a Rand range
    ]

    def test_mutations_are_caught(self):
        if eh.CXX is None:
            self.skipTest('no C++ compiler')
        twin = et.EventsTwin()
        for header, old, new, (name, floor, variant) in self.MUTATIONS:
            with tempfile.TemporaryDirectory(prefix='events53mut_') as tmp:
                copy = Path(tmp) / 'src'
                shutil.copytree(SRC, copy)
                path = copy / 'game' / 'events' / header
                text = path.read_text()
                self.assertIn(old, text, f'{header}: the mutation site moved')
                path.write_text(text.replace(old, new, 1))
                exe = eh.build(tmp, copy)
                script = Path(tmp) / 's.txt'
                caught = False
                for variant_try in [variant] + [v for v in VARIANTS if v != variant]:
                    for seed in (1, 2, 3):
                        lines = single_script(name, floor, variant_try, seed)
                        twin.reset53()
                        a = twin.run(lines)
                        script.write_text('\n'.join(lines) + '\n')
                        b = subprocess.run([str(exe), str(script)], capture_output=True, text=True).stdout.splitlines()
                        if a != b:
                            caught = True
                            break
                    if caught:
                        break
                self.assertTrue(caught, f'{header}: the mutation `{new}` was not caught by any scenario of {name}')



# -- the debug tool of step 5.3 (game/events/event_debug.cpp): its table against what CreateMap makes ----------------------
PROBE = r"""
#include "core/blitz_primitives.h"
#include "game/act.h"
#include "game/events/event_debug.h"
#include "game/generation.h"
#include <cstdio>
using namespace game;
static MapPlan plan, copy_;
static const char *R(Room r) { const char *n = RoomName(r); return n[0] ? n : "-"; }
int main() {
    for (int k = 0; k < kDebugEventCount; ++k) {
        const DebugEvent &e = DebugEventAt(k);
        std::printf("T %s %d %d %s\n", e.name, e.act, e.timer, R(e.room));
        std::printf("R %d %d %d\n", e.act, static_cast<int>(RuleOf(e.act).parity), RuleOf(e.act).secondArea ? 1 : 0);
    }
    for (int sec = 0; sec < 3; ++sec) {
        for (int seed = 1; seed <= 80; ++seed) {
            core::blitz::Random rng;
            rng.Seed(seed * 7919);
            CreateMap(rng, static_cast<Section>(sec), plan);
            for (int i = 1; i <= kFloorAmount; ++i) {
                if (plan.floorActions[i] != 0 && plan.floors[i - 1].room != Room::None) {
                    std::printf("M %d %d %d %s\n", plan.floorActions[i], i, plan.floorTimer[i], R(plan.floors[i - 1].room));
                }
            }
        }
    }
    CreateMap(*new core::blitz::Random(), Section::Upper, plan);
    for (int k = 0; k < kDebugEventCount; ++k) {
        copy_ = plan;
        const int player = RuleOf(DebugEventAt(k).act).secondArea ? 150 : 20;
        const ForcedEvent f = ForceEventOnPlan(copy_, player, k);
        std::printf("F %d ok=%d f=%d landing=%d changed=%d act=%d timer=%d landact=%d landtimer=%d room=%s old=%s\n", k, f.ok,
                    f.eventFloor, f.landingFloor, f.roomChanged, copy_.floorActions[f.eventFloor],
                    copy_.floorTimer[f.eventFloor], copy_.floorActions[f.landingFloor], copy_.floorTimer[f.landingFloor],
                    R(copy_.floors[f.landingFloor].room), R(f.oldRoom));
    }
    // the edges: no floor below the player
    copy_ = plan;
    const ForcedEvent edge = ForceEventOnPlan(copy_, kFloorAmount, 13);
    std::printf("E %d\n", edge.ok);
    return 0;
}
"""


class DebugTable53(unittest.TestCase):
    def test_table_matches_createmap_and_force_edits_the_plan(self):
        if eh.CXX is None:
            self.skipTest('no C++ compiler')
        with tempfile.TemporaryDirectory(prefix='events53dbg_') as tmp:
            src = Path(tmp) / 'probe.cpp'
            src.write_text(PROBE)
            exe = Path(tmp) / 'probe'
            cmd = [eh.CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-ffp-contract=off', f'-I{SRC}', str(src),
                   str(SRC / 'game' / 'events' / 'event_debug.cpp'), str(SRC / 'game' / 'generation.cpp'),
                   str(SRC / 'game' / 'act.cpp'), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o', str(exe)]
            r = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr[-3000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True).stdout.splitlines()
        table = [l.split() for l in out if l.startswith('T ')]
        self.assertEqual([row[1] for row in table], MY_EVENTS, 'the table lists the 38 events in the owner\'s order')
        by_act = {}
        for _, name, act, timer, room in table:
            self.assertEqual(int(act), ACT[name], name)
            by_act[int(act)] = (name, int(timer), room)
        rules = {int(l.split()[1]): (int(l.split()[2]), int(l.split()[3])) for l in out if l.startswith('R ')}
        seen = {}
        for l in out:
            if not l.startswith('M '):
                continue
            _, act, floor, timer, room = l.split()
            if int(act) not in by_act:
                continue
            name, t0, expect_room = by_act[int(act)]
            seen[name] = seen.get(name, 0) + 1
            parity, second = rules[int(act)]
            self.assertTrue(parity == 0 or (int(floor) % 2 == (0 if parity == 1 else 1)), f'{name} on floor {floor}: parity rule')
            self.assertEqual(int(floor) >= 139, second == 1, f'{name} on floor {floor}: area rule')
            if name in ('RADIO2', 'RADIO3', 'RADIO4'):
                self.assertTrue(1 <= int(timer) <= 150, f'{name} timer {timer}')
            elif name == 'FLASH':
                self.assertTrue(1 <= int(timer) <= 3, f'{name} timer {timer}')
            elif name == 'ATTENTION' and room == 'gfx/map.x':
                self.assertEqual(int(timer), 0, f'{name} on floor {floor}: it never starts in a plain room (OB-044)')
            else:
                self.assertEqual(int(timer), t0, f'{name} timer on floor {floor}')
            if expect_room != '-':
                if name == 'LIGHT':
                    self.assertIn(room, ('gfx/map2.x', 'gfx/map4.x', 'gfx/map13.x'), name)
                elif name == 'ATTENTION':
                    # OB-044: a plain room where map12 would close the big stairs (tests/test_bigstairs_pit.py)
                    self.assertIn(room, (expect_room, 'gfx/map.x'), name)
                else:
                    self.assertEqual(room, expect_room, f'{name}: the room of the floor above floor {floor}')
        # CreateMap makes nearly all of them (TRAP is never assigned in solo, the second-area ones need that section)
        for name in MY_EVENTS:
            if name not in ('TRAP',):
                self.assertIn(name, seen, f'{name} never appeared in 240 generated maps')
        forced = {int(l.split()[1]): dict(kv.split('=') for kv in l.split()[2:]) for l in out if l.startswith('F ')}
        self.assertEqual(len(forced), 38)
        for k, name in enumerate(MY_EVENTS):
            d = forced[k]
            self.assertEqual(d['ok'], '1', name)
            self.assertEqual(int(d['act']), ACT[name], name)
            parity, second = rules[ACT[name]]
            if name == 'PROCEED':
                self.assertEqual((d['f'], d['landing']), ('1', '1'))
            else:
                f = int(d['f'])
                self.assertEqual(int(d['landing']), f - 1, name)
                self.assertIn(f, (152, 153) if second else (22, 23), name)
                if parity:
                    self.assertEqual(f % 2, 0 if parity == 1 else 1, f'{name}: parity of the forced floor')
                self.assertEqual((d['landact'], d['landtimer']), ('0', '0'), name)
            if by_act[ACT[name]][2] != '-' and name != 'PROCEED':
                self.assertEqual(d['room'], by_act[ACT[name]][2], name)
        self.assertEqual(out[-1], 'E 0')


if __name__ == '__main__':
    unittest.main()
