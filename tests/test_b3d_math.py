"""Tests of the Blitz scene maths of M3 step 3.3 (docs/ARCHITECTURE.md, "Scene graph"), through the Python port
tests/b3d_math_port.py. Three kinds of check:

 1. FIRST PRINCIPLES (double precision, a different algorithm): rotation matrices composed by hand, written-out
    projection and packing arithmetic, compared with the float32 port.
 2. HOST C++ (golden): the numbers of CPP_CHAINS were printed by the real src/engine/scene code compiled on the build
    machine with `clang++ -std=c++17 -O1 -ffp-contract=off` (a throwaway harness kept out of the repository, because
    the game has no PC build, D-110). The Python port must agree within the one-ulp spread of a different libm.
 3. Facts of Blitz3D (left handed, y up): yaw 90 faces -X, pitch 90 looks down, a child follows its parent.

Nothing here ran on a PS Vita.
"""

import math
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from b3d_math_port import (Entity, Matrix, ambient_light, f,  # noqa: E402
                           logic_frustum_size, pack_rgb, perspective_projection, project, render_frustum_size,
                           rotation_quat)

# name x y z, printed with %.9g by the host harness.
CPP_CHAINS = """
c1.pos -1.00000024 2 3
c1.i -1.1920929e-07 0 1.00000012
c1.j 0 1 0
c1.k -1.00000012 0 -1.1920929e-07
c1.ang -0 90 0
c2.pos -3.45781636 1.25706232 4.23492336
c2.i -0.171010137 0.29619813 0.939692616
c2.j -0.469846308 0.813797712 -0.342020154
c2.k -0.866025448 -0.5 0
c2.ang 30.0000019 90 20
c3.pos 3.56974745 1.54844069 4.82512426
c3.i 1.4540906 0.44743517 -0.98968941
c3.j 0.27854228 0.281003952 0.508665502
c3.k 0.556147218 -0.825059414 1.34187353
c3.ang 38.1634331 -34.7901382 10.2800961
d0.pos 5 -1 2
d0.i -0.574267864 0.195373088 0.79501313
d0.j 0.389920324 0.919158101 0.0557725877
d0.k -0.719846308 0.342020154 -0.604022861
d0.ang -20 130 12
d1.pos 5.00000048 -1.00000024 2
d1.i -1.25572276 -0.74864006 1.69391918
d1.j 0.487987161 0.874011755 0.13770467
d1.k -0.719846368 0.342020214 -0.60402292
d1.ang -21.5763817 123.54644 -12.8747454
d1.local 1.83136499 -5.32383251 4.40951586
d1.localang -5.38738918 -163.418457 9.19020176
pt.pos 1 1 1
pt.i 0.912542522 0.158518374 -0.377012044
pt.j 0.0244848207 0.899002373 0.43725881
pt.k 0.408248276 -0.408248335 0.816496611
pt.ang 24.0948448 -26.5650501 10
g1.pos 4.5697484 3.54844069 7.82512474
g1.i 1.47967994 0.484657288 -0.900651336
g1.j 0.0641080588 0.195780933 0.675700486
g1.k 0.554709673 -0.828650653 1.33082938
g1.ang 39.0899506 -35.1791 19.2513237
"""

ANGLE_TOLERANCE = 2e-5  # degrees: one float ulp at 90 is 7.6e-6
VALUE_TOLERANCE = 1e-5


def parse_chains():
    out = {}
    for line in CPP_CHAINS.strip().splitlines():
        name, *values = line.split()
        out[name] = [float(v) for v in values]
    return out


def chain_results():
    """The same chains as the host harness, with the Python port."""
    res = {}

    def world(name, e):
        t = e.world()
        res[name + '.pos'] = t.v.t()
        res[name + '.i'] = t.m.i.t()
        res[name + '.j'] = t.m.j.t()
        res[name + '.k'] = t.m.k.t()
        res[name + '.ang'] = (e.pitch(True), e.yaw(True), e.roll(True))

    a = Entity()
    a.position(1, 2, 3)
    a.turn(0, 90, 0)
    a.move(0, 0, 2)
    world('c1', a)
    a.turn(30, 0, 0)
    a.move(1, 0.5, 1.5)
    a.turn(0, 0, 20)
    a.move(0.25, 0, 1)
    world('c2', a)
    p = Entity()
    p.position(-2.5, 1, 4)
    p.rotate(10, -70, 25)
    p.scale(2, 0.5, 1.5)
    c = Entity(p)
    c.position(1, 2, 3)
    c.turn(15, 40, -5)
    c.move(0.5, 0, 0.75)
    world('c3', c)
    d = Entity()
    d.position(5, -1, 2)
    d.rotate(-20, 130, 12)
    world('d0', d)
    d.set_parent(p, True)
    world('d1', d)
    res['d1.local'] = (d.x(), d.y(), d.z())
    res['d1.localang'] = (d.pitch(), d.yaw(), d.roll())
    q = Entity()
    q.position(1, 1, 1)
    t = Entity()
    t.position(4, -2, 7)
    q.point(t, 10)
    world('pt', q)
    c.turn(5, 5, 5, True)
    c.translate(1, 2, 3, True)
    world('g1', c)
    return res


# --- double precision references (a different algorithm: plain 3 x 3 matrices of geom.h:450-460) ---------------------


def mat_mul(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(3)) for c in range(3)] for r in range(3)]


def rows_from_columns(i, j, k):
    return [[i[0], j[0], k[0]], [i[1], j[1], k[1]], [i[2], j[2], k[2]]]


def pitch_rows(q):
    return rows_from_columns((1, 0, 0), (0, math.cos(q), math.sin(q)), (0, -math.sin(q), math.cos(q)))


def yaw_rows(q):
    return rows_from_columns((math.cos(q), 0, math.sin(q)), (0, 1, 0), (-math.sin(q), 0, math.cos(q)))


def roll_rows(q):
    return rows_from_columns((math.cos(q), math.sin(q), 0), (-math.sin(q), math.cos(q), 0), (0, 0, 1))


def euler_rows(p_deg, y_deg, r_deg):
    """Blitz order: roll, then pitch, then yaw (rotationQuat = yaw * pitch * roll)."""
    p, y, r = (math.radians(a) for a in (p_deg, y_deg, r_deg))
    return mat_mul(yaw_rows(y), mat_mul(pitch_rows(p), roll_rows(r)))


def apply_rows(m, v):
    return [sum(m[r][c] * v[c] for c in range(3)) for r in range(3)]


class RefEntity:
    """MoveEntity / TurnEntity / PositionEntity with plain matrices and no quaternions."""

    def __init__(self):
        self.pos = [0.0, 0.0, 0.0]
        self.rot = [[1.0, 0, 0], [0, 1.0, 0], [0, 0, 1.0]]

    def position(self, x, y, z):
        self.pos = [x, y, z]

    def turn(self, p, y, r):
        self.rot = mat_mul(self.rot, euler_rows(p, y, r))

    def move(self, x, y, z):
        d = apply_rows(self.rot, (x, y, z))
        self.pos = [self.pos[i] + d[i] for i in range(3)]


class TestRotationAndMove(unittest.TestCase):
    def assertVec(self, got, want, tol=VALUE_TOLERANCE):
        for g, w in zip(got, want):
            self.assertAlmostEqual(g, w, delta=tol, msg=f'{got} != {want}')

    def test_quaternion_path_equals_matrix_path(self):
        """rotationQuat(p, y, r) as a matrix equals yaw * pitch * roll of the plain matrices."""
        for p in (-80, -30, 0, 17, 45, 90):
            for y in (-170, -90, 0, 33, 90, 179):
                for r in (-45, 0, 12, 90):
                    q = rotation_quat(f(math.radians(p)), f(math.radians(y)), f(math.radians(r)))
                    m = Matrix.from_quat(q)
                    want = euler_rows(p, y, r)
                    got = rows_from_columns(m.i.t(), m.j.t(), m.k.t())
                    for row in range(3):
                        self.assertVec(got[row], want[row], 2e-6)

    def test_position_turn_move_chain(self):
        a, b = Entity(), RefEntity()
        script = [('position', (1, 2, 3)), ('turn', (0, 90, 0)), ('move', (0, 0, 2)), ('turn', (30, 0, 0)),
                  ('move', (1, 0.5, 1.5)), ('turn', (0, 0, 20)), ('move', (0.25, 0, 1)), ('turn', (-12, 200, 33)),
                  ('move', (-1, 1, -1))]
        for name, args in script:
            getattr(a, name)(*args)
            getattr(b, name)(*args)
            self.assertVec(a.pos.t(), b.pos, 5e-6)
        got = Matrix.from_quat(a.rot)
        self.assertVec(rows_from_columns(got.i.t(), got.j.t(), got.k.t())[0], b.rot[0], 5e-6)

    def test_blitz_facts(self):
        e = Entity()
        e.turn(0, 90, 0)
        e.move(0, 0, 1)
        self.assertVec(e.pos.t(), (-1, 0, 0), 2e-6)  # yaw 90 faces -X (the game's yaw -90 faces +X, game.bb:806)
        e = Entity()
        e.turn(90, 0, 0)
        e.move(0, 0, 1)
        self.assertVec(e.pos.t(), (0, -1, 0), 2e-6)  # positive pitch looks down
        e = Entity()
        e.turn(0, -90, 0)
        e.move(0, 0, 2)
        self.assertVec(e.pos.t(), (2, 0, 0), 2e-6)

    def test_child_follows_parent(self):
        parent = Entity()
        parent.position(10, 0, 0)
        parent.turn(0, 90, 0)
        parent.scale(2, 2, 2)
        child = Entity(parent)
        child.position(0, 0, 1)
        # local (0, 0, 1) -> scaled (0, 0, 2) -> yaw 90 turns +Z to -X -> world (10 - 2, 0, 0)
        self.assertVec(child.world().v.t(), (8, 0, 0), 5e-6)

    def test_parent_global_keeps_world_transform_with_uniform_parent_scale(self):
        parent = Entity()
        parent.position(-2, 1, 4)
        parent.rotate(10, -70, 25)
        parent.scale(2, 2, 2)
        child = Entity()
        child.position(5, -1, 2)
        child.rotate(-20, 130, 12)
        before = child.world()
        child.set_parent(parent, True)
        after = child.world()
        self.assertVec(after.v.t(), before.v.t(), 5e-5)
        for a, b in zip((after.m.i, after.m.j, after.m.k), (before.m.i, before.m.j, before.m.k)):
            self.assertVec(a.t(), b.t(), 5e-5)

    def test_point_entity_looks_at_target(self):
        e, target = Entity(), Entity()
        e.position(1, 1, 1)
        target.position(4, -2, 7)
        e.point(target)
        direction = e.world().m.k.t()
        want = (3, -3, 6)
        length = math.sqrt(sum(c * c for c in want))
        self.assertVec(direction, [c / length for c in want], 5e-6)


class TestHostCpp(unittest.TestCase):
    def test_chains_match_the_real_cpp(self):
        golden = parse_chains()
        got = chain_results()
        self.assertEqual(sorted(golden), sorted(got))
        for name, want in golden.items():
            tol = ANGLE_TOLERANCE if name.endswith('ang') else VALUE_TOLERANCE
            for g, w in zip(got[name], want):
                self.assertAlmostEqual(g, w, delta=tol, msg=f'{name}: {got[name]} != {want}')


class TestFrusta(unittest.TestCase):
    NEAR, FAR = 0.001, 10.0

    def sizes(self, zoom):
        return logic_frustum_size(f(zoom), f(self.NEAR)), render_frustum_size(f(zoom), f(self.NEAR))

    def test_logic_frustum_is_the_original_4_3(self):
        for zoom in (1.0, 1.5, 2.0):
            (w, h), _ = self.sizes(zoom)
            self.assertAlmostEqual(w, 2 * self.NEAR / zoom, delta=1e-9)
            self.assertAlmostEqual(h / w, 600 / 800, delta=1e-6)

    def test_render_frustum_has_the_same_height_and_widens_to_16_9(self):
        for zoom in (1.0, 1.5, 2.0):
            (lw, lh), (rw, rh) = self.sizes(zoom)
            self.assertEqual(lh, rh)
            self.assertAlmostEqual(rw / rh, 960 / 544, delta=1e-5)
            self.assertGreater(rw, lw)

    def test_projection_maps_the_frustum_edge_to_ndc_one(self):
        """A point on the right / top edge of each frustum at depth z lands on x = 1 / y = 1; near -> -1, far -> +1."""
        for zoom in (1.0, 1.5, 2.0):
            for (w, h) in self.sizes(zoom):
                m = perspective_projection(f(self.NEAR), f(self.FAR), w, h)
                for z in (0.5, 3.0, 9.0):
                    px, py = (w / 2) / self.NEAR * z, (h / 2) / self.NEAR * z
                    cx, cy, cz, cw = project(m, (px, py, z))
                    self.assertAlmostEqual(cx / cw, 1.0, delta=1e-5)
                    self.assertAlmostEqual(cy / cw, 1.0, delta=1e-5)
                    self.assertAlmostEqual(cw, z, delta=1e-6)  # clip.w is the eye depth (W fog)
                for z, want in ((self.NEAR, -1.0), (self.FAR, 1.0)):
                    cx, cy, cz, cw = project(m, (0.0, 0.0, z))
                    self.assertAlmostEqual(cz / cw, want, delta=1e-4)

    def test_same_vertical_field_of_view(self):
        """Both frusta see the same vertical angle: tan(v / 2) = 0.75 / zoom (4:3 height over width 2)."""
        for zoom in (1.0, 1.5, 2.0):
            (_, lh), (_, rh) = self.sizes(zoom)
            for h in (lh, rh):
                self.assertAlmostEqual((h / 2) / self.NEAR, 0.75 / zoom, delta=1e-5)

    def test_values_of_the_host_cpp(self):
        """frustum / render / projection lines of the host harness, zoom 1."""
        (lw, lh), (rw, rh) = self.sizes(1.0)
        self.assertAlmostEqual(lw, 0.00200000009, delta=1e-9)
        self.assertAlmostEqual(lh, 0.00150000001, delta=1e-9)
        self.assertAlmostEqual(rw, 0.00264705881, delta=1e-9)
        m = perspective_projection(f(self.NEAR), f(self.FAR), rw, rh)
        for got, want in zip((m[0], m[5], m[10], m[11], m[14]),
                             (0.75555557, 1.33333337, 1.00020015, 1.0, -0.00200020033)):
            self.assertAlmostEqual(got, want, delta=2e-7)


class TestAmbientPacking(unittest.TestCase):
    """gxscene.cpp:308-310 packs int(r * 255) << 16 | int(g * 255) << 8 | int(b * 255) with C truncation, NO clamp.
    AmbientLight (bbblitz3d.cpp:259) multiplies the 0..255 arguments by ctof first."""

    def test_in_range_values_survive_the_float_round_trip(self):
        """Every integer 0..255 gives back exactly itself (the truncation never loses one)."""
        for v in range(256):
            self.assertEqual(ambient_light(v, v, v), (v << 16) | (v << 8) | v, v)

    def test_values_of_the_game(self):
        self.assertEqual(ambient_light(80, 80, 80), 0x505050)    # Brightness 80
        self.assertEqual(ambient_light(114, 114, 114), 0x727272)  # Brightness + 34
        self.assertEqual(ambient_light(30, 30, 30), 0x1E1E1E)     # Max(Brightness - 50, 10)
        self.assertEqual(ambient_light(0, 0, 0), 0)               # the match flicker
        self.assertEqual(ambient_light(80, 34, 255), 0x5022FF)

    def test_out_of_range_spills_into_the_next_byte_and_does_not_clamp(self):
        self.assertEqual(ambient_light(300, 300, 300), 0x012D2D2C)  # as the host harness printed
        self.assertEqual(ambient_light(-20, -20, -20), 0xFFFFFFEC)  # negative: sign bits fill the higher bytes
        # 256 carries into the next byte of each component; 1000 spills into the alpha byte. Both as the host harness
        # printed them (0x01010100 and 0x03EBEBE8).
        self.assertEqual(ambient_light(256, 256, 256), 0x01010100)
        self.assertEqual(ambient_light(1000, 1000, 1000), 0x03EBEBE8)

    def test_truncation_not_rounding(self):
        self.assertEqual(pack_rgb(0.999, 0.0, 0.0), 254 << 16)  # int(254.745) = 254
        self.assertEqual(pack_rgb(0.0, 0.0, 0.0039), 0)         # int(0.9945) = 0


if __name__ == '__main__':
    unittest.main()
