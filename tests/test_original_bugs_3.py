"""The repairs of the original's bugs of enemies and events (D-182): one check per repair that FAILS on the old behaviour.

The port's real C++ is compiled for the host and run; where it matters it runs against the REAL rooms of reference/original
(converted with tools/assets, like tests/pick_cost_53.py). That the port equals the original-plus-repair command for
command is what test_events_53 / test_events_54 / test_hunt_loop / test_generation prove (tests/bb_fixes_3.py).

OB-012  EntityInView sees the 16:9 picture, at the camera's zoom.
OB-015  StartX / EndX are 7.5 and 0.5: no enemy, block or trick spot stands in a wall; a glimpse stands inside the room.
OB-017  the player's last seen position keeps its fraction.
OB-021  ACT_WAIT counts its own floor's timer and no other floor's.
OB-022  walking through the side passage fires the 173 of ACT_TRICK1 / TRICK2.
OB-042  ACT_ELEVATOR_START ends at 0.
"""
import math
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

import events_harness_53 as eh  # noqa: E402
import pick_cost_53 as rooms_tool  # noqa: E402
import test_events_54 as t54  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')


def hx(v):
    return '%08x' % struct.unpack('<I', struct.pack('<f', v))[0]


def unhx(s):
    return struct.unpack('<f', struct.pack('<I', int(s, 16)))[0]


def compile_cpp(tmp, name, source, sources):
    path = Path(tmp) / f'{name}.cpp'
    path.write_text(source)
    exe = Path(tmp) / name
    cmd = [CXX, '-std=c++17', '-O1', '-ffp-contract=off', f'-I{SRC}', f'-I{ROOT}/third_party/vitaGL/source',
           f'-I{ROOT}/reference/vita/vita-headers/include', f'-I{ROOT}/reference/vita/vitaShaRK/source', str(path)]
    cmd += [str(s) for s in sources] + ['-o', str(exe)]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f'compiling {name} failed:\n' + result.stderr[-5000:])
    return exe


# -- OB-012 --------------------------------------------------------------------------------------------------------------
IN_VIEW = r'''
#include "engine/collision/world.h"
#include "engine/scene/scene.h"
#include <cstdio>
#include <cstdlib>
int main(int argc, char **argv) {
    static scene::Scene s;
    static collision::World world(s);
    static char mesh[8];
    const scene::EntityId camera = s.CreateCamera();
    s.CameraRange(camera, 0.001f, 10.0f); // game.bb:474
    const scene::EntityId e = s.CreateModel(reinterpret_cast<const render::Mesh *>(mesh));
    scene::ModelGeometry g;
    g.restBox = core::b3d::Box(core::b3d::Vec3(-0.2f, -0.2f, -0.2f), core::b3d::Vec3(0.2f, 0.2f, 0.2f));
    g.hasRestBox = true;
    s.SetModelGeometry(e, g);
    for (int i = 1; i + 3 < argc; i += 4) {
        s.CameraZoom(camera, (float)std::atof(argv[i]));
        s.PositionEntity(e, (float)std::atof(argv[i + 1]), (float)std::atof(argv[i + 2]), (float)std::atof(argv[i + 3]));
        std::printf("%d\n", world.EntityInView(e, camera) ? 1 : 0);
    }
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class ViewIsThePicture(unittest.TestCase):
    """The camera at the origin looking along +z. Zoom 1: half angles tan = 1.32 across (the original's: 1), 0.75 up."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix='ob012_')
        sources = [SRC / 'engine/collision/world.cpp', SRC / 'engine/collision/collision.cpp',
                   SRC / 'engine/collision/mesh_collider.cpp', SRC / 'engine/anim/anim_instance.cpp',
                   SRC / 'engine/anim/skin_model.cpp', SRC / 'engine/assets/mesh_entry.cpp']
        sources += sorted((SRC / 'engine/scene').glob('*.cpp'))
        cls.exe = compile_cpp(cls.tmp, 'in_view', IN_VIEW, sources)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def in_view(self, *cases):
        args = [str(v) for case in cases for v in case]
        out = subprocess.run([str(self.exe)] + args, capture_output=True, text=True, check=True)
        return [line == '1' for line in out.stdout.split()]

    def test_the_sides_of_the_screen_count(self):
        #            zoom  x    y    z
        got = self.in_view((1, 4.0, 0, 5), (1, 6.0, 0, 5), (1, -6.0, 0, 5), (1, 7.3, 0, 5), (1, 0, 3.5, 5),
                           (1, 0, 4.2, 5), (1, 0, 0, -5), (1, 0, 0, 20))
        # 6 to the side at 5 deep is on the 16:9 screen (the original's 4:3 view ends at 5.2); up and down are unchanged
        self.assertEqual(got, [True, True, True, False, True, False, False, False])

    def test_it_follows_the_zoom(self):
        got = self.in_view((1, 6.0, 0, 5), (1.5, 6.0, 0, 5), (2, 4.0, 0, 5), (1, 12.0, 0, 5), (0.5, 12.0, 0, 5))
        self.assertEqual(got, [True, False, False, False, True])   # zoom 0.5: the second ending (game.bb:4223)


# -- OB-015: glimpses ----------------------------------------------------------------------------------------------------
GLIMPSES = r'''
#include "game/generation.h"
#include <cstdio>
int main() {
    for (int seed = 1; seed <= 200; ++seed) {
        core::blitz::Random rng;
        rng.Seed(seed);
        static game::MapPlan plan;
        plan = game::MapPlan();
        game::CreateGlimpses(rng, game::Section::Upper, plan);
        for (int k = 0; k < plan.glimpseCount; ++k) std::printf("%.9g\n", (double)plan.glimpses[k].x);
    }
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class GlimpsesInsideTheRoom(unittest.TestCase):
    def test_no_glimpse_stands_outside_the_room(self):
        with tempfile.TemporaryDirectory(prefix='ob015g_') as tmp:
            exe = compile_cpp(tmp, 'glimpses', GLIMPSES, [SRC / 'game/generation.cpp', SRC / 'core/blitz_primitives.cpp'])
            xs = [float(v) for v in subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.split()]
        self.assertGreater(len(xs), 1000)
        self.assertEqual(sorted(set(xs)), [k + 0.5 for k in range(8)])   # the original also has 8.5, in the wall


# -- the real rooms ------------------------------------------------------------------------------------------------------
_ROOMS = {}


def rooms():
    """{name: triangles} of every room mesh, room-local."""
    if not _ROOMS:
        with tempfile.TemporaryDirectory(prefix='ob3rooms_') as tmp:
            path = Path(tmp) / 'rooms.txt'
            rooms_tool.dump_rooms(path)
            words = iter(path.read_text().split())
        for tag in words:
            assert tag == 'ROOM'
            name, surfaces = next(words), int(next(words))
            tris = []
            for _ in range(surfaces):
                next(words)
                nv, nt = int(next(words)), int(next(words))
                pos = [tuple(float(next(words)) for _ in range(3)) for _ in range(nv)]
                tris += [tuple(pos[int(next(words))] for _ in range(3)) for _ in range(nt)]
            _ROOMS[name] = tris
    return _ROOMS


def world_triangles(name, floornum):
    """The room as CreateFloor places it on `floornum` (odd floors turned half a turn, game.bb:2049-2054)."""
    def place(p):
        x, y, z = p
        if floornum % 2:
            x, z = 8.0 - x, -7.0 - z
        return x, y - 2.0 * floornum, z
    return [tuple(place(p) for p in t) for t in rooms()[name]]


def wall_segments(tris, height):
    """The (x, z) segments where the near-vertical triangles cross the plane y = height."""
    out = []
    for a, b, c in tris:
        u = [b[i] - a[i] for i in range(3)]
        v = [c[i] - a[i] for i in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        length = math.sqrt(sum(k * k for k in n))
        if length == 0 or abs(n[1] / length) > 0.5:
            continue
        cut = []
        for p, q in ((a, b), (b, c), (c, a)):
            if (p[1] - height) * (q[1] - height) < 0:
                f = (height - p[1]) / (q[1] - p[1])
                cut.append((p[0] + f * (q[0] - p[0]), p[2] + f * (q[2] - p[2])))
        if len(cut) >= 2:
            out.append((cut[0], cut[1]))
    return out


def wall_distance(segments, x, z):
    best = 99.0
    for (px, pz), (qx, qz) in segments:
        dx, dz = qx - px, qz - pz
        length = dx * dx + dz * dz
        f = max(0.0, min(1.0, ((x - px) * dx + (z - pz) * dz) / length)) if length else 0.0
        best = min(best, math.hypot(x - px - f * dx, z - pz - f * dz))
    return best


def wall_along_x(segments, x, z, direction):
    """The distance to the first wall from (x, z) towards +x (direction 1) or -x (-1)."""
    best = 99.0
    for (px, pz), (qx, qz) in segments:
        if pz != qz and (pz - z) * (qz - z) <= 0:
            d = (px + (z - pz) / (qz - pz) * (qx - px) - x) * direction
            if d >= -1e-4:
                best = min(best, d)
    return best


# -- the events of step 5.3 ----------------------------------------------------------------------------------------------
ACT = {'LIGHTS': 2, 'FLASH': 3, 'TRAP': 9, '173': 11, 'CELL': 12, 'LOCK': 13, 'TRICK1': 18, 'TRICK2': 19, 'WAIT': 22,
       'BEHIND': 23, 'CHARGE173': 24, 'RUN': 34, 'RUN_2': 35, 'RUN_3': 36, 'RUN_4': 37, 'ATTENTION': 44, 'SPIDER': 53}


class Floor:
    """Floor f as UpdateFloors sees it (the events are dispatched there, the player walks in the room of floor f - 1)."""

    def __init__(self, f):
        self.f = f
        even = f % 2 == 0
        self.y = -1.0 - (f - 1) * 2
        self.z = -6.5 if even else -0.5            # part B's FloorZ
        self.start = 7.5 if even else 0.5          # StartX
        self.end = 0.5 if even else 7.5            # EndX
        self.stand = self.y - 0.276                # the collider of a standing player (surface FloorY-1 plus 0.724)

    def world(self, local_x, local_z):
        """A point given in the coordinates of the room floor f - 1 the player walks in."""
        return (local_x, local_z) if self.f % 2 else (8.0 - local_x, -7.0 - local_z)


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class Events(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix='ob3events_')
        cls.exe = eh.build(cls.tmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def run_script(self, lines):
        path = Path(self.tmp) / 'script.txt'
        path.write_text('\n'.join(lines) + '\n')
        out = subprocess.run([str(self.exe), str(path)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stderr[-500:])
        return out.stdout.splitlines()

    @staticmethod
    def setup(act, floor, timer=1, seed=7):
        return ['reset', f'rng {seed}', f'fl {floor.f} {ACT[act]} {timer}', f'floor {floor.f}']

    @staticmethod
    def at(x, y, z, ticks=1):
        out = [f'player {hx(x)} {hx(y)} {hx(z)}', f'camera {hx(x)} {hx(y + 0.58)} {hx(z)}']
        for t in range(ticks):
            out += [f'salt {t * 977 + 13}', 'tick']
        return out

    @staticmethod
    def placed(trace):
        """(enemies, cubes, others): the first position of every collider (it gets an EntityRadius), block and model."""
        first, radius, cube = {}, [], []
        for line in trace:
            w = line.split()
            if w[0] == 'PositionEntity':
                first.setdefault(w[1], tuple(unhx(v) for v in w[2:5]))
            elif w[0] == 'EntityRadius':
                radius.append(w[1])
            elif w[0] == 'CreateCube':
                cube.append(w[1])
        return [first[e] for e in radius], [first[e] for e in cube if e in first], first

    def assert_clear(self, name, floor, room, point, clearance=0.195, upper=None):
        """The point is at least `clearance` from every wall of the room (the enemy's radius is 0.2)."""
        tris = world_triangles(room, floor.f - 1)
        if upper:
            tris += world_triangles(upper, floor.f - 2)
        x, y, z = point
        d = wall_distance(wall_segments(tris, y), x, z)
        self.assertGreaterEqual(d, clearance, f'{name} on floor {floor.f}: ({x:.2f}, {y:.2f}, {z:.2f}) is {d:.2f} from a wall')

    # -- OB-015 -------------------------------------------------------------------------------------------------------
    def test_no_enemy_stands_in_a_wall(self):
        for f in (22, 23):
            fl = Floor(f)
            far = -5.0 if f % 2 == 0 else 5.0
            cases = (  # event, room, first FloorTimer, where the player stands, ticks
                ('RUN', 'gfx/map.x', 1, (3.0, fl.stand, fl.z), 110),
                ('RUN_2', 'gfx/map26.x', 1, (fl.start, fl.stand, fl.z + far), 110),
                ('RUN_3', 'gfx/map26.x', 1, (fl.start, fl.stand, fl.z + far), 110),
                ('RUN_4', 'gfx/map.x', 1, (3.0, fl.stand, fl.z), 110),
                ('FLASH', 'gfx/map.x', 1, (fl.end, fl.stand, fl.z), 2),
                ('FLASH', 'gfx/map.x', 3, (fl.start, fl.stand, fl.z), 2),
                ('ATTENTION', 'gfx/map12.x', 1, (4.0, fl.stand, fl.z), 1),
                ('LIGHTS', 'gfx/map.x', 1, (4.0, fl.stand, fl.z), 110),
                ('CHARGE173', 'gfx/map.x', 1, (4.0, fl.stand, fl.z), 1),
                ('173', 'gfx/map2.x', 1, (4.0, fl.stand, fl.z), 1),
                ('CELL', 'gfx/map1.x', 1, (2.0, fl.stand, fl.z), 1),
                ('WAIT', 'gfx/map11.x', 1, (4.0, fl.stand, fl.z), 1),
                ('BEHIND', 'gfx/map13.x', 1, (fl.start + (-6.0 if f % 2 == 0 else 6.0), fl.stand,
                                             fl.z + (-2.0 if f % 2 == 0 else 2.0)), 1),
                ('TRAP', 'gfx/map.x', 1, (4.0, fl.stand, fl.z), 2),
            )
            for name, room, timer, where, ticks in cases:
                with self.subTest(event=name, floor=f, timer=timer):
                    enemies, _, _ = self.placed(self.run_script(self.setup(name, fl, timer) + self.at(*where, ticks=ticks)))
                    self.assertEqual(len(enemies), 1, 'the event made no enemy')
                    self.assert_clear(name, fl, room, enemies[0], upper='gfx/map.x' if name == 'RUN_4' else None)

    def test_the_spider_starts_clear_of_the_walls(self):
        for f in (22, 23):
            fl = Floor(f)
            trace = self.run_script(self.setup('SPIDER', fl) + self.at(fl.end, fl.stand, fl.z))
            spider = next(line.split()[1] for line in trace if line.startswith('LoadAnimMesh'))
            x, _, z = self.placed(trace)[2][spider]
            self.assert_clear('SPIDER', fl, 'gfx/map.x', (x, fl.y - 0.5, z))

    def test_the_first_173_stands_where_the_original_has_it(self):
        # 0.5 further out it rushes everybody who passes: the way past is narrower than its 2.3 radius (3361)
        for f, want in ((32, 8 - 1.8), (33, 0 + 1.8)):
            fl = Floor(f)
            enemies, _, _ = self.placed(self.run_script(self.setup('173', fl) + self.at(4.0, fl.stand, fl.z)))
            self.assertAlmostEqual(enemies[0][0], want, delta=1e-3)

    def test_the_cell_173_stands_behind_the_middle_of_its_window(self):
        for f in (22, 23):
            fl = Floor(f)
            enemies, _, _ = self.placed(self.run_script(self.setup('CELL', fl) + self.at(2.0, fl.stand, fl.z)))
            x, _, z = enemies[0]
            want_x, _ = fl.world(4.5, -3.7)                       # the barred opening is x 4..5 in gfx/map1.x
            self.assertAlmostEqual(x, want_x, delta=1e-3)

    def test_the_wait_block_fills_its_passage(self):
        for f in (22, 23):
            fl = Floor(f)
            _, cubes, _ = self.placed(self.run_script(self.setup('WAIT', fl) + self.at(4.0, fl.stand, fl.z)))
            self.assertEqual(len(cubes), 1)
            x, y, z = cubes[0]                                      # 1 wide: walls 0.5 to either side
            walls = wall_segments(world_triangles('gfx/map11.x', f - 1), y)
            for side in (-1, 1):
                self.assertAlmostEqual(wall_along_x(walls, x, z, side), 0.5, delta=0.02, msg=f'floor {f}, block at x {x}')

    def test_the_lock_and_trap_blocks_leave_no_gap_at_the_end_wall(self):
        for name, f, room in (('LOCK', 7, 'gfx/map.x'), ('LOCK', 22, 'gfx/map.x'), ('TRAP', 22, 'gfx/map.x'),
                              ('TRAP', 23, 'gfx/map.x')):
            with self.subTest(event=name, floor=f):
                fl = Floor(f)
                trace = self.run_script(self.setup(name, fl) + self.at(4.0, fl.stand, fl.z))
                _, cubes, _ = self.placed(trace)
                x, y, z = cubes[-1]                                 # LOCK makes its door first
                walls = wall_segments(world_triangles(room, f - 1), y)
                gap = min(wall_along_x(walls, x, z, -1), wall_along_x(walls, x, z, 1)) - 0.5   # the block is 1 wide
                self.assertLess(gap, 0.05, f'the block at x {x:.2f} leaves {gap:.2f}: the player is 0.4 wide')

    # -- OB-022 -------------------------------------------------------------------------------------------------------
    def test_walking_through_the_side_passage_fires_the_trick(self):
        # the passage of the room the event gets (CreateMap: TRICK1 gfx/map5.x, TRICK2 gfx/map4.x), at local x, z
        for name, room, local_x in (('TRICK1', 'gfx/map5.x', 1.5), ('TRICK2', 'gfx/map4.x', -0.5)):
            for f in (22, 23):
                fl = Floor(f)
                spot_x, spot_z = fl.world(local_x, 4.5)
                walls = wall_segments(world_triangles(room, f - 1), fl.stand)
                for side in (-1, 1):
                    self.assertAlmostEqual(wall_along_x(walls, spot_x, spot_z, side), 0.5, delta=0.02,
                                           msg=f'{name} floor {f}: the spot is not the middle of a passage')
                for offset in (-0.3, -0.15, 0.0, 0.15, 0.3):        # everything the player's 0.2 radius leaves
                    with self.subTest(event=name, floor=f, offset=offset):
                        lines = self.setup(name, fl)
                        for k in range(101):                        # 2 units along the passage, 0.02 a tick
                            lines += self.at(spot_x + offset, fl.stand, spot_z - 1.0 + 0.02 * k)
                        enemies, _, _ = self.placed(self.run_script(lines))
                        self.assertEqual(len(enemies), 1, 'the 173 never appeared')
                        self.assert_clear(name, fl, room, enemies[0], clearance=0.495)

    # -- OB-017 -------------------------------------------------------------------------------------------------------
    def test_the_last_seen_position_keeps_its_fraction(self):
        fl = Floor(22)
        trace = self.run_script(self.setup('ATTENTION', fl) + self.at(2.25, fl.stand, -6.75) + ['state'])
        enemy = next(w for w in trace[-1].split() if w.startswith('E:')).split(',')
        self.assertEqual((unhx(enemy[7]), unhx(enemy[8])), (2.25, -6.75))        # the original: 2 and -7

    # -- OB-021 -------------------------------------------------------------------------------------------------------
    def test_the_wait_event_counts_its_own_timer_only(self):
        fl, above = Floor(22), Floor(21)
        lines = self.setup('WAIT', fl) + self.at(4.0, fl.stand, fl.z)               # the block and the mental
        lines += self.at(fl.start, fl.stand, -7.5, ticks=10) + ['show 22']          # near: the event runs
        lines += [f'fl {above.f} 0 5', f'floor {above.f}']
        lines += self.at(4.0, above.stand, above.z, ticks=200) + ['show 21', 'show 22']   # away, one floor up
        lines += [f'floor {fl.f}']
        lines += self.at(4.0, fl.stand, fl.z, ticks=80) + ['show 22', 'state']      # back
        trace = self.run_script(lines)
        shown = [line.split() for line in trace if line.startswith('FT ')]
        running = int(shown[0][3])
        self.assertTrue(3 < running < 70, shown[0])
        self.assertEqual(int(shown[1][3]), 5, "another floor's timer was changed")
        self.assertEqual(int(shown[2][3]), running, 'the event did not wait for the player')
        self.assertEqual(int(shown[3][3]), running + 80)
        enemy = next(w for w in trace[-1].split() if w.startswith('E:')).split(',')
        self.assertEqual(enemy[10], hx(0.022))                                      # part B set it off at 70


# -- OB-042 and the elevator of OB-015: the step 5.4 harness ---------------------------------------------------------------
@unittest.skipIf(CXX is None, 'no host C++ compiler')
class Elevator(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        t54.SetPiecesProof.setUpClass.__func__(cls)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    compare = t54.SetPiecesProof.compare

    def test_the_ride_ends_at_zero(self):
        d = t54.start('upper', 1)
        d.set_floor(92, 45, 1999)
        t54.stand(d, 92, 2.0, -3.0)
        d.ticks(4, state_every=1)
        timer = d.twin.it.get_array('FloorTimer')[92]
        self.compare('elevator_end', *d.finish())          # the port does what the repaired original does, state and all
        self.assertEqual(timer, 0)

    def test_the_mental_of_the_elevator_stands_in_the_alcove(self):
        d = t54.start('upper', 1)
        d.set_floor(61, 27, 1)                              # an odd floor: StartX is in the arithmetic
        t54.stand(d, 61, 4.0, -0.5)
        d.tick(state_every=1)                               # the wall is made
        d.emit('floor 61 27 199')
        d.tick(state_every=1)                               # the mental is made at StartX
        d.emit('floor 61 27 399')
        d.tick(state_every=1)
        lines, trace = d.finish()
        cpp = self.compare('elevator_alcove', lines, trace)
        collider = next(line.split()[1] for line in cpp if line.startswith('EntityRadius'))
        places = [line.split()[2:5] for line in cpp if line.startswith(f'PositionEntity {collider} ')]
        x, y, z = (unhx(v) for v in places[-1])             # 5280
        walls = wall_segments(world_triangles('gfx/elevator.x', 60), y)
        self.assertGreaterEqual(wall_distance(walls, x, z), 0.195, f'the mental is put at ({x:.2f}, {z:.2f})')


if __name__ == '__main__':
    unittest.main()
