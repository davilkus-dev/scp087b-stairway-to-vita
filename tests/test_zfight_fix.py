"""The depth layers (D-191) against every place tests/zfight_scan.py finds: which surface wins, by how many depth steps.

The rules are the port's own: src/core/depth_layers.h and src/core/mat4.h are compiled for the host, and that program
puts both triangles of a place through the float32 vertex arithmetic (projection x view x model, the bias, the shader's
mul, the perspective divide) and interpolates the stored depth at one pixel, from many eye positions. What each entity
is given is read off the sources as text (they call vitaGL or need the scene, so they are not run here).

Two claims: every visible place has one winner, the right one (Winners); and no surface that was hidden behind another
comes out in front of it inside the fog (Danger). Needs reference/original (the asset tools convert every mesh, about
30 s). Not a PC build of the game (D-110); nothing here ran on a Vita, whose GPU may round differently by an ulp or two
(the margins are 8 steps and more). `python3 tests/test_zfight_fix.py --report` prints the table of places.
"""
import collections
import contextlib
import io
import math
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import types
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import generation_twin  # noqa: E402
import zfight_scan as z  # noqa: E402

SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "core/depth_layers.h"
#include "core/mat4.h"
#include <cstdio>
#include <cstring>
using core::Mat4;

struct Surface { int floor, units, patched, surface, triangle, odd; float t[3], v[9]; };

static bool Read(Surface &s) {
    if (std::scanf("%d %d %d %d %d %d", &s.floor, &s.units, &s.patched, &s.surface, &s.triangle, &s.odd) != 6) return false;
    for (float &f : s.t) if (std::scanf("%f", &f) != 1) return false;
    for (float &f : s.v) if (std::scanf("%f", &f) != 1) return false;
    return true;
}

static int Units(const Surface &s, float cameraY) {
    core::DepthLayer layer;
    layer.floor = static_cast<short>(s.floor);
    layer.units = static_cast<short>(s.units);
    int units = core::DepthUnits(layer, core::CameraDepthFloor(cameraY));
    const core::DepthPatch &p = core::kMap7CapDepthPatch;
    if (s.patched && s.surface == p.surface && s.triangle >= p.firstTriangle &&
        s.triangle < p.firstTriangle + p.triangleCount) {
        units += p.units;
    }
    return units;
}

// The stored depth of the surface at the pixel (X, Y): clip vertices in float as the GPU computes them, the pixel's
// barycentrics solved homogeneously (vertices behind the eye are allowed), the result rounded to float. `fixed`: the
// port's matrices of `mode`: 0 as before D-191 (world space, no bias), 1 relative to the eye and no bias (the rounding
// left), 2 the port now (relative, with the depth layers).
static float Depth(const Surface &s, const Mat4 &pv, const float *eye, double X, double Y, int mode) {
    Mat4 model = core::Translation(s.t[0], s.t[1], s.t[2]);
    if (s.odd) model = core::Multiply(model, core::RotationY(3.14159265358979f));
    if (mode > 0) model = core::RelativeToEye(model, eye[0], eye[1], eye[2]);
    Mat4 mvp = core::Multiply(pv, model);
    if (mode == 2) mvp = core::DepthPull(mvp, core::DepthUnitsPull(Units(s, eye[1]), 0.001f));
    double m[3][4];
    for (int i = 0; i < 3; ++i) {
        const float in[4] = {s.v[3 * i], s.v[3 * i + 1], s.v[3 * i + 2], 1.0f};
        float clip[4];
        for (int r = 0; r < 4; ++r) {
            clip[r] = mvp.m[r] * in[0] + mvp.m[4 + r] * in[1] + mvp.m[8 + r] * in[2] + mvp.m[12 + r] * in[3];
        }
        for (int r = 0; r < 4; ++r) m[i][r] = clip[r];
    }
    double a[3][4] = {{m[0][0] - X * m[0][3], m[1][0] - X * m[1][3], m[2][0] - X * m[2][3], 0},
                      {m[0][1] - Y * m[0][3], m[1][1] - Y * m[1][3], m[2][1] - Y * m[2][3], 0},
                      {1, 1, 1, 1}};
    for (int c = 0; c < 3; ++c) {
        int best = c;
        for (int r = c + 1; r < 3; ++r) if (std::fabs(a[r][c]) > std::fabs(a[best][c])) best = r;
        for (int k = 0; k < 4; ++k) { double t = a[c][k]; a[c][k] = a[best][k]; a[best][k] = t; }
        for (int r = 0; r < 3; ++r) {
            if (r == c) continue;
            const double f = a[r][c] / a[c][c];
            for (int k = 0; k < 4; ++k) a[r][k] -= f * a[c][k];
        }
    }
    double zc = 0, w = 0;
    for (int i = 0; i < 3; ++i) {
        const double b = a[i][3] / a[i][i];
        zc += b * m[i][2];
        w += b * m[i][3];
    }
    return static_cast<float>(0.5 * zc / w + 0.5);
}

int main() {
    char cmd[4];
    while (std::scanf("%3s", cmd) == 1) {
        if (cmd[0] == 'C') {
            const core::DepthPatch &p = core::kMap7CapDepthPatch;
            std::printf("%.17g %d %d %d %d %d %d %d %d\n", core::kDepthUnit, core::kFloorDepthUnits,
                        core::kFloorDepthRange, core::kOnWallDepthUnits, core::kEventCubeDepthUnits, p.surface,
                        p.firstTriangle, p.triangleCount, p.units);
            continue;
        }
        float eye[3], point[3];
        if (std::scanf("%f %f %f %f %f %f", &eye[0], &eye[1], &eye[2], &point[0], &point[1], &point[2]) != 6) return 1;
        Surface a, b;
        if (!Read(a) || !Read(b)) return 1;
        const float dx = point[0] - eye[0], dy = point[1] - eye[1], dz = point[2] - eye[2];
        const bool steep = std::fabs(dy) > 0.99f * std::sqrt(dx * dx + dy * dy + dz * dz);
        const float up[3] = {steep ? 1.0f : 0.0f, steep ? 0.0f : 1.0f, 0.0f};
        const float fovY = 2.0f * std::atan(544.0f / 960.0f);      // CameraZoom 1: 90 degrees across
        const Mat4 projection = core::PerspectiveLH(fovY, 960.0f / 544.0f, 0.001f, 10.0f);
        const Mat4 view = core::LookAtLH(eye, point, up);
        for (int mode = 0; mode < 3; ++mode) {
            const Mat4 pv = core::Multiply(projection, mode > 0 ? core::RotationOnly(view) : view);
            // the pixel of the point, in double
            double p[3] = {point[0], point[1], point[2]};
            if (mode > 0) for (int k = 0; k < 3; ++k) p[k] -= eye[k];
            double c[4];
            for (int r = 0; r < 4; ++r) {
                c[r] = static_cast<double>(pv.m[r]) * p[0] + static_cast<double>(pv.m[4 + r]) * p[1] +
                       static_cast<double>(pv.m[8 + r]) * p[2] + pv.m[12 + r];
            }
            const float da = Depth(a, pv, eye, c[0] / c[3], c[1] / c[3], mode);
            const float db = Depth(b, pv, eye, c[0] / c[3], c[1] / c[3], mode);
            std::printf("%.9g ", (static_cast<double>(db) - da) * 16777216.0); // depth steps: positive, A wins
        }
        std::printf("%d %d %d\n", Units(a, eye[1]), Units(b, eye[1]), core::CameraDepthFloor(eye[1]));
    }
    return 0;
}
'''

Constants = collections.namedtuple('Constants', 'unit floor_units floor_range on_wall cube patch_surface patch_first '
                                                'patch_count patch_units')


class Harness:
    def __init__(self):
        self.dir = tempfile.TemporaryDirectory()
        src = Path(self.dir.name) / 'depth.cpp'
        exe = Path(self.dir.name) / 'depth'
        src.write_text(HARNESS)
        subprocess.run([CXX, '-std=c++17', '-O2', '-ffp-contract=off', '-I', str(SRC), str(src), '-o', str(exe)],
                       check=True)
        self.exe = str(exe)

    def run(self, lines):
        out = subprocess.run([self.exe], input='\n'.join(lines) + '\n', capture_output=True, text=True, check=True)
        return [line.split() for line in out.stdout.splitlines()]

    def constants(self):
        row = self.run(['C'])[0]
        return Constants(float(row[0]), *(int(v) for v in row[1:]))


# ---------------------------------------------------------------------------------------------------------------------
# Where the rooms can be, so that pairs that no map can hold are told apart (they must not tie, any winner will do)

def room_floors():
    """{room name: set of floor numbers} over many generated maps of every section; the debug menu can force the small
    events anywhere in their area and the set pieces only on their own floors, which the generator already covers."""
    floors = collections.defaultdict(set)
    for section in ('upper', 'lower', 'second'):
        for seed in range(1, 201):
            for line in generation_twin.generate(seed, section).splitlines():
                if line.startswith('floor '):
                    _, n, room, _sign = line.split(' ', 3)
                    floors[room].add(int(n))
    first = set().union(*(f for r, f in floors.items() if '_a2' not in r and not r.startswith('gfx/ending')))
    first = {n for n in first if 7 <= n <= 126}
    second = {n for n in set().union(*(f for r, f in floors.items() if r.endswith('_a2.x'))) if 141 <= n < 162 or n > 164}
    fixed = ('gfx/map0.x', 'gfx/map0_a2.x', 'gfx/mapending.x', 'gfx/mapending_a2.x', 'gfx/endingscene.b3d',
             'gfx/map_elevator.x', 'gfx/map_elevator_end.x', 'gfx/map_a1_transition.x', 'gfx/mapnothing.x')
    out = {}
    for room, seen in floors.items():
        out[room] = set(seen)
        if room not in fixed:           # a room a small event or a chance can put on any floor of its area
            out[room] |= second if room.endswith('_a2.x') else first
    return out


def possible(floors, a, b, k):
    """Can room a be on floor f and room b on floor f + k?"""
    return any(f + k in floors.get(b, ()) for f in floors.get(a, ()))


def floor_for(floors, a, b, k):
    """The floors f to try a pair on: its lowest and highest real ones (float precision is worst far from y = 0), or a
    made-up one for a pair no map holds."""
    real = sorted(f for f in floors.get(a, ()) if f + k in floors.get(b, ()))
    if real:
        return sorted({real[0], real[-1]})
    return [max(3, -k)]


# ---------------------------------------------------------------------------------------------------------------------
# The places

Side = collections.namedtuple('Side', 'name floor layer units patched surface triangle odd t v')


class Scan:
    """The scan's findings with what the port draws each side with."""

    def __init__(self, k):
        self.k = k
        self.floors = room_floors()
        with contextlib.redirect_stdout(io.StringIO()):
            self.findings = z.run(types.SimpleNamespace(seeds=2))[0]
        self.insts, self.meshes = z.run.insts, z.run.meshes

    def left_out(self, c):
        if c['kind'] == 'joint':
            if 'gfx/endingscene.b3d' in (c['a'], c['b']):
                return True
            return c['smin'] >= z.COPLANAR_EPS and not possible(self.floors, c['a'], c['b'], c['k'])
        return c['kind'] == 'sign' and c['b'] in ('gfx/map0.x', 'gfx/map0_a2.x') and c['k'] == 0

    def side(self, kind_of_entity, name, inst, ids, floor, dy_floor, odd_model):
        """The triangle `ids` of instance `inst` drawn on floor `floor` as an entity of the given kind. `dy_floor`: the
        floor whose origin the instance's coordinates are relative to."""
        i = inst.ids.index(ids)
        q = inst.tris[i]
        layer, units, patched, surface, triangle = -1, 0, 0, 0, 0
        if kind_of_entity == 'room':
            layer = -1 if name == 'gfx/endingscene.b3d' else floor
            patched = 1 if name == 'gfx/map7.x' else 0
            surface, triangle = ids
        elif kind_of_entity in ('sign', 'door', 'label'):
            layer, units = floor, self.k.on_wall
        else:
            units = self.k.cube
        if kind_of_entity == 'room' and odd_model:
            local = [z.place_point(p, 1) for p in q]
            t = (8.0, -2.0 * dy_floor, -7.0)
        else:
            local, t, odd_model = q, (0.0, -2.0 * dy_floor, 0.0), 0
        return Side(name, floor, layer, units, patched, surface, triangle, odd_model, t, local)

    def places(self):
        """(finding, f, Side A, Side B, point) for every cluster of two different entities, on real floors.

        Left out, because no run can show them (test_left_out_places_cannot_exist): the pairs of the ending scene with a
        room above it (floor 200 has none within 30 floors), and a gap of a joint or sign that no map holds (the rows of
        map0_a2.x under the rooms of floors 138 and 139, which do not exist, and its sign: floor 140 has none)."""
        for c in self.findings:
            if c['kind'] == 'self' or self.left_out(c):
                continue
            big = c['big']
            a, b, k = c['inst_a'], c['inst_b'], c['k']
            kind = c['kind']
            if kind == 'joint':
                floors = floor_for(self.floors, c['a'], c['b'], k)
            elif kind == 'sign':
                floors = sorted({f for f in (min(self.floors.get(c['b'], {7})), max(self.floors.get(c['b'], {7})))})
                floors = [f - k for f in floors if f - k >= 1 and (f - k) % 2 == c['pa']] or [20 + c['pa']]
            elif kind in ('door', 'label'):
                floors = [0]
            else:
                real = sorted(f for f in self.floors.get(c['b'], ()) if k == 0 and (f % 2) == c['pb'])
                if k != 0:
                    real = sorted(f - k for f in self.floors.get('gfx/map.x', ()) if (f - k) % 2 == c['pa'])
                floors = sorted({real[0], real[-1]}) if real else [8 + c['pa']]
            for f in floors:
                if f < 0 or f + k < 0:
                    continue
                pa = c['pa']
                room = lambda n, inst, ids, floor, odd: self.side('room', n, inst, ids, floor, floor, odd)  # noqa: E731
                if kind == 'joint':
                    sa = room(c['a'], a, big['ta'], f, c['pa'])
                elif kind in ('sign', 'door', 'label'):
                    sa = self.side(kind, c['a'], a, big['ta'], f, f, 0)
                else:
                    sa = self.side('cube', c['a'], a, big['ta'], f, f, 0)
                sb = room(c['b'], b, big['tb'], f + k, c['pb'])
                pts = big['poly']
                p = [sum(q[i] for q in pts) / len(pts) for i in range(3)]
                p[1] -= 2.0 * f
                yield c, f, sa, sb, tuple(p), pa


def eyes(point, normal, far, rng, count):
    """Eye positions in front of a place: up to 60 degrees off its normal, 0.35 to `far` away."""
    out = []
    while len(out) < count:
        d = [rng.gauss(0, 1) for _ in range(3)]
        ln = math.sqrt(sum(v * v for v in d))
        d = [v / ln for v in d]
        if sum(d[i] * normal[i] for i in range(3)) < 0.5:
            continue
        r = math.exp(rng.uniform(math.log(0.35), math.log(far)))
        out.append(tuple(point[i] + d[i] * r for i in range(3)))
    return out


def fmt_side(s):
    return (f'{s.layer} {s.units} {s.patched} {s.surface} {s.triangle} {s.odd} ' + ' '.join(f'{v:.9g}' for v in s.t)
            + ' ' + ' '.join(f'{v:.9g}' for p in s.v for v in p))


def item_of(c):
    """The row of docs/ZFIGHT_SCAN.md the finding belongs to."""
    a, b, kind = c['a'], c['b'], c['kind']
    coplanar = c['smin'] < z.COPLANAR_EPS
    if kind == 'event':
        if a == 'lock door' and c['k'] == 0:
            return 'Z2'
        if a == 'bigstairs door':
            return 'Z3'
        if a == 'trick3 door':
            return 'Z9'
        return 'events'
    if kind == 'sign':
        return 'Z7'
    if kind in ('label', 'door'):
        return 'Z8'
    if not coplanar:
        return 'Z10' if 'gfx/map0_a2.x' in (a, b) else 'near'
    if a == 'gfx/map3.x' and c['k'] == 1:
        return 'Z1'
    if a == 'gfx/map3.x' and b == 'gfx/map7.x':
        return 'Z6'
    if a == 'gfx/mapending_a2.x':
        return 'Z4'
    if b == 'gfx/map0_a2.x':
        return 'Z5'
    if b == 'gfx/endingscene.b3d':
        return 'Z6'
    return 'other'


def expected(c, camera_floor, floor):
    """'A', 'B' or None (either, but one): the surface that must be in front."""
    if c['smin'] >= z.COPLANAR_EPS:
        return 'A' if c['front'] > 0 else 'B'           # the one that is nearer in the geometry
    if c['kind'] == 'joint':
        if c['a'] == 'gfx/map3.x' and c['b'] == 'gfx/map7.x' and c['k'] == 2:
            return 'A'                                  # map3's floor, not the brick cap under it
        return 'B'                                      # the deeper room: Z1's ceiling is the lower room's own
    if c['kind'] == 'event' and camera_floor <= floor + 1:
        # the room, over a cube of its own floor; `floor` is the cube's. From two floors further down the order turns
        # round (the room is then pushed farther than the cube): no player sees a door from there
        return 'B'
    return None


Result = collections.namedtuple('Result', 'item finding floor possible visible before noise after before_tie winners '
                                          'margin wrong')


class Measure:
    CAMERAS = 48

    def __init__(self):
        self.h = Harness()
        self.k = self.h.constants()
        self.scan = Scan(self.k)

    def results(self):
        if hasattr(self, '_results'):
            return self._results
        rng = random.Random(191)
        jobs, lines = [], []
        for c, f, sa, sb, p, pa in self.scan.places():
            n = c['normal']
            far = 10.0 if c['smin'] < z.COPLANAR_EPS else z.FOG_END
            if c['kind'] == 'event':
                far = min(far, 6.0)         # the longest fog of an event with a cube (ACT_LOCK, game.bb:4856: 5.8)
            cams = eyes(p, n, far, rng, self.CAMERAS)
            jobs.append((c, f, sa, sb, p, cams))
            for e in cams:
                lines.append('D ' + ' '.join(f'{v:.9g}' for v in e + p) + ' ' + fmt_side(sa) + ' ' + fmt_side(sb))
        rows = self.h.run(lines)
        out, i = [], 0
        for c, f, sa, sb, p, cams in jobs:
            got = rows[i:i + len(cams)]
            i += len(cams)
            # an eye three storeys or more from a room's place sees only fog there; an event's cube is looked at from
            # its own storey or the next one
            reach = 2 if c['kind'] == 'event' else 3
            near = [(r, e) for r, e in zip(got, cams) if abs(int(r[5]) - f) <= reach]
            got, cams = [r for r, _ in near], [e for _, e in near]
            before = [float(r[0]) for r in got]
            noise = [float(r[1]) for r in got]
            after = [float(r[2]) for r in got]
            # A cube against the room of the storey ABOVE it is only 4 units away from it (half way between two floors'
            # biases): from 5 away that is down at the noise. Such a place exists only where the debug menu forces the
            # lock event onto a floor of the other parity.
            faint = c['kind'] == 'event' and c['k'] == -1
            winners = {'A' if v > 0 else ('B' if v < 0 else 'tie') for v, e in zip(after, cams)
                       if not (faint and v == 0 and math.dist(e, p) > 5.0)}
            wrong = 0
            for r, v, e in zip(got, after, cams):
                dist = math.dist(e, p)
                if c['smin'] >= z.COPLANAR_EPS and dist > z.FOG_END:
                    continue
                want = expected(c, int(r[5]), f)
                if want and (v > 0) != (want == 'A'):
                    wrong += 1
            real = True
            if c['kind'] == 'joint':
                real = possible(self.scan.floors, c['a'], c['b'], c['k'])
            out.append(Result(item_of(c), c, f, real, c['free'] >= 0.25, before, noise, after,
                              sum(1 for v in before if abs(v) <= 2.0), winners, min(abs(v) for v in after), wrong))
        self._results = out
        return out


_measure = None


def measure():
    global _measure
    if _measure is None:
        _measure = Measure()
    return _measure


@unittest.skipUnless(CXX, 'no host C++ compiler')
class Winners(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m = measure()
        cls.rows = cls.m.results()

    def test_every_listed_item_is_covered(self):
        items = collections.Counter(r.item for r in self.rows)       # Z10 to Z12 are inside one mesh: InsideOneMesh
        for name in ('Z1', 'Z2', 'Z3', 'Z4', 'Z5', 'Z6', 'Z7', 'Z8', 'Z9'):
            self.assertGreater(items[name], 0, name)

    def test_without_the_fix_the_eye_decides(self):
        """The model reproduces the problem: before D-191 the winner of a coplanar place changes with the eye."""
        coplanar = [r for r in self.rows if r.finding['smin'] < z.COPLANAR_EPS and r.finding['kind'] in ('joint', 'event')]
        mixed = sum(1 for r in coplanar if r.before_tie or (min(r.before) < 0 < max(r.before)))
        self.assertGreater(mixed, 0.95 * len(coplanar))

    def test_left_out_places_cannot_exist(self):
        floors = self.m.scan.floors
        self.assertEqual(floors['gfx/endingscene.b3d'], {200})
        self.assertLess(max(f for r, fs in floors.items() if r != 'gfx/endingscene.b3d' for f in fs), 171)
        self.assertEqual(floors['gfx/map0_a2.x'], {140})
        self.assertEqual(floors['gfx/mapending_a2.x'], {162})
        self.assertFalse({138, 139} & set().union(*floors.values()))
        for c in self.m.scan.findings:
            if c['kind'] == 'joint' and c['smin'] >= z.COPLANAR_EPS and c['b'] == 'gfx/map0_a2.x':
                self.assertFalse(possible(floors, c['a'], c['b'], c['k']), (c['a'], c['k']))

    def test_matrices_relative_to_the_eye_take_the_floor_out_of_the_rounding(self):
        """Coplanar pairs of rooms far down the stairwell, without any bias: the depth between the two meshes is
        rounding alone, many times smaller with the eye subtracted first."""
        rows = [r for r in self.rows if r.finding['kind'] == 'joint' and r.finding['smin'] < z.COPLANAR_EPS
                and r.floor >= 100]
        self.assertGreater(len(rows), 50)
        rms = lambda values: math.sqrt(sum(v * v for v in values) / len(values))      # noqa: E731
        world = rms([v for r in rows for v in r.before])
        relative = rms([v for r in rows for v in r.noise])
        self.assertGreater(world, 4 * relative, (world, relative))

    def test_one_winner_and_the_right_one(self):
        """Visible or not: every eye within three storeys, up to 10 away. A coplanar place: never a tie and never the
        wrong surface. A place with a gap: the nearer surface stays in front inside the fog."""
        for r in self.rows:
            c = r.finding
            what = (r.item, c['a'], c['b'], c['k'], c['pa'], r.floor, round(c['smin'] * 1000, 2), r.winners, r.margin)
            self.assertEqual(r.wrong, 0, what)
            if c['smin'] < z.COPLANAR_EPS:
                self.assertNotIn('tie', r.winners, what)


@unittest.skipUnless(CXX, 'no host C++ compiler')
class Danger(unittest.TestCase):
    """A bias of n units at eye distance d moves a surface's depth by n / 4096 * d: it can only bring a hidden surface
    in front when it lies behind the other by less than that."""

    @classmethod
    def setUpClass(cls):
        cls.m = measure()

    def pairs(self):
        """(finding, gap in m, the units the back surface can gain on the front one) for every pair of different
        entities with a gap that a map can hold, over every camera floor from which the fog can show it."""
        k = self.m.k
        for c, f, sa, sb, p, _pa in self.m.scan.places():
            if c['smin'] < z.COPLANAR_EPS:
                continue
            if c['kind'] == 'joint' and not possible(self.m.scan.floors, c['a'], c['b'], c['k']):
                continue
            front, back = (sa, sb) if c['front'] > 0 else (sb, sa)
            gain = 0
            for cam in range(f - 1, f + 2):
                patch = k.patch_units if (back.patched and back.surface == k.patch_surface and
                                          k.patch_first <= back.triangle < k.patch_first + k.patch_count) else 0
                units = lambda s: s.units + (0 if s.layer < 0 else max(-k.floor_range, min(k.floor_range,  # noqa: E731
                                                                      s.layer - cam)) * k.floor_units)
                gain = max(gain, units(back) + patch - units(front))
            yield c, c['smin'], gain

    def shows_from(self, gap, gain):
        return math.inf if gain <= 0 else gap / (gain * self.m.k.unit)

    def test_nothing_hidden_comes_through_inside_the_fog(self):
        checked = 0
        for c, gap, gain in self.pairs():
            checked += 1
            self.assertGreater(self.shows_from(gap, gain), z.FOG_END,
                               (c['kind'], c['a'], c['b'], c['k'], gap * 1000, gain))
        self.assertGreater(checked, 50)

    def test_wider_gaps_between_floors(self):
        """Parallel same-facing faces of two real floors up to 30 cm apart (the scan's own window is 5 cm): none of
        them comes through inside the normal fog either."""
        scan = self.m.scan
        k = self.m.k
        worst = math.inf
        rooms = sorted(n for n in scan.floors if n != 'gfx/endingscene.b3d' and (n, 0) in scan.insts)
        for an in rooms:
            for bn in rooms:
                for pa in (0, 1):
                    for d in (1, 2, 3):
                        if not possible(scan.floors, an, bn, d):
                            continue
                        a, b = scan.insts[(an, pa)], scan.insts[(bn, (pa + d) % 2)]
                        # A behind B by the gap: A (the upper, pushed farther) cannot gain; B (deeper, pulled nearer)
                        # can when it is the one behind
                        for r in scan_behind(a, b, -2.0 * d, 0.30):
                            back = r['back']
                            if back != 'B':
                                continue
                            worst = min(worst, self.shows_from(r['smin'], d * k.floor_units))
        self.assertGreater(worst, z.FOG_END)


def lightmap_difference(mesh, record, inst):
    """The largest difference (of 255) between the two lightmap texels over the overlap of two triangles of one mesh."""
    from PIL import Image
    worst = 0
    points = record['poly']
    centre = [sum(p[k] for p in points) / len(points) for k in range(3)]
    for p in [centre] + [[0.9 * q[k] + 0.1 * centre[k] for k in range(3)] for q in points]:
        colours = []
        for surface, triangle in (record['ta'], record['tb']):
            s = mesh[surface]
            i = inst.ids.index((surface, triangle))
            n = inst.nrm[i]
            drop = max(range(3), key=lambda k: abs(n[k]))
            u, v = [k for k in range(3) if k != drop]
            bary = z._bary((p[u], p[v]), [(q[u], q[v]) for q in inst.tris[i]])
            uv = [sum(bary[m] * s['uv1'][s['idx'][triangle][m]][j] for m in range(3)) for j in range(2)]
            name = s['tex'][1].rsplit('/', 1)[-1].split('.')[0].lower() + '.jpg'
            path = next(f for f in (z.ROOT / 'reference/original/scp087b-ee-v4.1/GFX').iterdir()
                        if f.name.lower() == name)
            with Image.open(path) as image:
                texel = (int(uv[0] % 1 * image.width) % image.width, int(uv[1] % 1 * image.height) % image.height)
                colours.append(image.convert('RGB').getpixel(texel))
        worst = max(worst, max(abs(x - y) for x, y in zip(*colours)))
    return worst


@unittest.skipUnless(CXX, 'no host C++ compiler')
class InsideOneMesh(unittest.TestCase):
    """Z10 to Z12: two triangles of one mesh share every matrix, so no layer can part them and none is needed: each
    pair either stays apart far beyond its fog, or shows the same picture, or is too small to see."""

    ENDING_FOG = 10.6       # the walk through the ending scene: 0.15 + 80 * 0.13 (game.bb:4239)

    @classmethod
    def setUpClass(cls):
        cls.m = measure()

    def why(self, c):
        fog = self.ENDING_FOG if c['a'] == 'gfx/endingscene.b3d' else z.FOG_END
        if c['free'] < 0.25:
            return 'hidden'
        if z.fight_range(c['smin'], 2.0) > fog:
            return 'apart to beyond the fog'
        if c['a'] != 'gfx/endingscene.b3d':
            if c['ident'] and c['same_tex'] and c['uvd'] < 0.02:
                return 'the same triangle twice'
            if c['same_tex'] and c['uvd'] < 0.02:
                return 'the same texels'
            if c['area'] < 1e-4:
                return 'under 1 cm2'
        return None

    def test_every_pair_has_an_answer(self):
        counts = collections.Counter()
        for c in self.m.scan.findings:
            if c['kind'] != 'self':
                continue
            why = self.why(c)
            if why is None and c['a'] == 'gfx/endingscene.b3d':
                mesh, inst = self.m.scan.meshes[c['a']], c['inst_a']
                records = [r for r in z.scan_pair(inst, inst, 0.0, same=True, window=0.0125)]
                by_ids = {(r['ta'], r['tb']): r for r in records}
                picked = [r for key, r in by_ids.items() if key[0] in c['ta'] and key[1] in c['tb']]
                self.assertTrue(picked)
                difference = max(lightmap_difference(mesh, r, inst) for r in picked)
                if c['smin'] < z.COPLANAR_EPS:
                    self.assertLessEqual(c['area'], 0.0040, c['box'])                  # 40 cm2 at the most
                    self.assertLessEqual(difference, 4, c['box'])
                else:       # the door's two copies, 7.5 mm apart: from 7.9 away, a quarter of the light left in the fog
                    self.assertGreater(z.fight_range(c['smin'], 2.0), 7.5, c['box'])
                    self.assertLessEqual(c['area'], 0.0800, c['box'])
                    self.assertLessEqual(difference, 16, c['box'])
                why = 'lightmaps alike'
            self.assertIsNotNone(why, (c['a'], c['smin'] * 1000, c['area'], c['uvd'], c['box']))
            counts[why] += 1
        self.assertGreater(sum(counts.values()), 30)

    def test_the_wall_pieces_of_map0_a2(self):
        """Z10: 10 mm, two steps apart only from 9.2 away; its floor's fog ends at 2.8."""
        rows = [c for c in self.m.scan.findings
                if c['kind'] == 'self' and c['a'] == 'gfx/map0_a2.x' and 0.009 < c['smin'] < 0.011]
        self.assertTrue(rows)
        self.assertGreater(min(z.fight_range(c['smin'], 2.0) for c in rows), 9.0)


def scan_behind(a, b, dy, window):
    """The pairs of z.scan_pair with a gap, told which side is behind."""
    for r in z.scan_pair(a, b, dy, window=window):
        if r['smin'] >= z.COPLANAR_EPS and r['area'] > 1e-4:
            r['back'] = 'B' if r['front'] > 0 else 'A'
            yield r


class Wiring(unittest.TestCase):
    """What each entity is given (the files call vitaGL or need the scene: read as text)."""

    def text(self, name):
        return (SRC / name).read_text()

    def test_entities(self):
        stack = self.text('game/floor_stack.cpp')
        self.assertIn('layer.floor = static_cast<std::int16_t>(room.depthLayered ? floornum : core::kNoDepthFloor);',
                      stack)
        self.assertIn('layer.units = core::kOnWallDepthUnits;', stack)          # the sign
        self.assertIn('layer.units = core::kOnWallDepthUnits;', self.text('game/floor_placement.cpp'))
        self.assertIn('layer.units = core::kEventCubeDepthUnits;', self.text('game/objects.cpp'))
        res = self.text('game/resources.cpp')
        self.assertIn('out.depthLayered = room != Room::MapEndingScene;', res)
        self.assertIn('out.depthPatch = room == Room::Map7 ? &core::kMap7CapDepthPatch : nullptr;', res)

    def test_one_rule_for_every_world_program(self):
        src = self.text('engine/render/scene_renderer.cpp')
        self.assertIn('core::DepthUnits(item.depth, cameraFloor)', src)
        self.assertIn('core::DepthPull(plain, core::DepthUnitsPull(depthUnits, nearRange))', src)
        # the matrices are relative to the eye: the view's translation goes into each model, sprites too
        self.assertIn('core::RotationOnly(ToMat4(cam.tform.inverse()))', src)
        self.assertIn('core::Multiply(projectionRotation, RelativeModel(model))', src)
        self.assertIn('core::Multiply(projectionRotation, RelativeModel(item.tform))', src)
        self.assertIn('v = v - camera.tform.v;', src)
        self.assertIn('cameraFloor = core::CameraDepthFloor(cam.tform.v.y);', src)
        for upload in ('prog.uniform[kKMvp], 1, GL_FALSE, mvp.m', 'prog.uniform[kNMvp], 1, GL_FALSE, mvp.m',
                       'prog.uniform[kWMvp], 1, GL_FALSE, mvp.m', 'prog.uniform[kLMvp], 1, GL_FALSE, mvp.m'):
            self.assertIn(upload, src)
        # the glyphs stay their 16 steps in front of the sign's face
        self.assertIn('core::DepthBias(face, kSignDepthBias)', src)
        m = re.search(r'constexpr float kSignDepthBias = 2\.0f \* ([\d.e-]+)f;', src)
        self.assertAlmostEqual(2.0 * float(m.group(1)), 16 * 2.0 ** -23)

    def test_drawing_only(self):
        for name in ('engine/collision/world.cpp', 'engine/collision/mesh_collider.cpp'):
            self.assertNotIn('depth_layers', self.text(name))

    @unittest.skipUnless(CXX, 'no host C++ compiler')
    def test_the_patch_is_the_two_triangles_of_the_place(self):
        m = measure()
        k = m.k
        found = set()
        for c in m.scan.findings:
            if c['a'] == 'gfx/map3.x' and c['b'] == 'gfx/map7.x' and c['k'] == 2 and c['smin'] < z.COPLANAR_EPS:
                found.update(c['tb'])
        self.assertEqual(found, {(k.patch_surface, k.patch_first + i) for i in range(k.patch_count)})


def report():
    m = measure()
    rows = m.results()
    by = collections.defaultdict(list)
    for r in rows:
        by[r.item].append(r)
    print('item   places real visible | before: cameras within 2 steps | after: winner, smallest margin (steps), '
          'eyes wrong or tied')
    for name in sorted(by, key=lambda n: (not n.startswith('Z'), int(n[1:]) if n[1:].isdigit() else 99, n)):
        g = by[name]
        cams = sum(len(r.before) for r in g)
        tied = sum(r.before_tie for r in g)
        winners = sorted(set().union(*(r.winners for r in g)))
        print(f'{name:6s} {len(g):6d} {sum(r.possible for r in g):4d} {sum(r.visible for r in g):7d} | '
              f'{100.0 * tied / cams:5.1f} % | {"/".join(winners):8s} {min(r.margin for r in g):8.1f}  '
              f'wrong {sum(r.wrong for r in g)}')
    d = Danger()
    Danger.m = m
    worst = min(d.shows_from(gap, gain) for _c, gap, gain in d.pairs())
    print(f'danger: the nearest distance from which a hidden surface of a listed pair could show: {worst:.2f} m')


if __name__ == '__main__':
    if '--report' in sys.argv:
        report()
    else:
        unittest.main()
