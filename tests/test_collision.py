"""Tests of the collision code of M4 step 4.1 (src/engine/collision, src/core/b3d_geom.h; docs/ARCHITECTURE.md,
"Collision"). Four kinds of check, all on the host; nothing here ran on a PS Vita and the game was not built:

 1. HAND-DERIVED: a sphere or ellipsoid swept against a plane, a wall, a step edge, a corner and a slope, with the numbers
    worked out on paper below (the rules of Blitz's collide(): contact when the centre is `radius` from the surface, then
    rest 0.001 further out, then slide), against tests/collision_port.py.
 2. THE BVH: MeshCollider against a brute force over every triangle; the tie rule (the LAST of equal hit times wins).
 3. THE LAYOUT (needs reference/original): the real rooms of the test layout (debug/test_layout.h) placed as CreateFloor
    places them; random sweeps with the broad phase must equal the full scan bit for bit; a LinePick down onto floor 0;
    and GOLDEN numbers printed by the real C++ (src/engine/collision, src/engine/scene, src/game) compiled on the build
    machine with `clang++ -std=c++17 -ffp-contract=off` and run with a throwaway harness kept out of the repository (the
    game has no PC build, D-110). The twin must reproduce them bit for bit.
 4. EntityInView / EntityVisible: the rest-pose box against the 16:9 view frustum (D-182), and the line of sight past obscurers.
"""

import math
import random
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

import collision_port as cp  # noqa: E402
from collision_port import (IDENTITY, POLYGON, SLIDE, SLIDE_XZ, Box, Collision, Line, MeshCollider, collide,  # noqa: E402
                            f, translation)

FLAT = IDENTITY


def quad(a, b, c, d):
    """Two triangles of the quad a, b, c, d (counter-clockwise seen from the front, the front faces the mover)."""
    return [a, b, c, d], [(0, 1, 2), (0, 2, 3)]


def mesh(*quads):
    """A one-surface MeshCollider from quads (each a 4-tuple of vertices)."""
    pos, tris = [], []
    for q in quads:
        base = len(pos)
        pos.extend(q)
        tris.extend([(base, base + 1, base + 2), (base, base + 2, base + 3)])
    return MeshCollider([(pos, tris)])


# Blitz is left handed; a triangle faces the side its (v1-v0)x(v2-v0) points to. These are written so that the normals
# are +y (floor), -x (the wall of x = 0 seen from x < 0) and so on; the tests assert the normals they get.
FLOOR = mesh(((-10, 0, -10), (-10, 0, 10), (10, 0, 10), (10, 0, -10)))
WALL_X = mesh(((0, -10, -10), (0, -10, 10), (0, 10, 10), (0, 10, -10)))  # the plane x = 0, front towards -x


def sweep(collider, sv, dv, radii=(0.5, 0.5, 0.5), response=SLIDE, tform=FLAT):
    return collide(tuple(f(v) for v in sv), tuple(f(v) for v in dv), tuple(f(v) for v in radii), response,
                   [(tform, collider)])


class TestPrimitives(unittest.TestCase):
    """Sweeps against single planes and edges with the results derived on paper."""

    def test_floor_normal_and_rest_height(self):
        # radius 0.5 sphere from y = 1 down to y = 0.2: contact when the centre is 0.5 above the plane (t = 0.5/0.8), then
        # the plane is moved out by COLLISION_EPSILON = 0.001 and the sphere is put on it: y = 0.501.
        end, hits, records = sweep(FLOOR, (0, 1, 0), (0, 0.2, 0))
        self.assertEqual(hits, 1)
        self.assertAlmostEqual(end[1], 0.501, places=5)
        self.assertAlmostEqual(end[0], 0.0, places=6)
        (x, y, z, normal, time), = records
        self.assertEqual(normal, (0.0, 1.0, 0.0))
        self.assertAlmostEqual(time, 0.625, places=6)         # (1 - 0.5) / 0.8
        self.assertAlmostEqual(y, 0.0, places=5)              # CollisionY: the contact point is ON the floor
        self.assertEqual(sweep(FLOOR, (0, 1, 0), (0, 0.6, 0))[1], 0)  # stops 0.1 above the contact height: no hit

    def test_ellipsoid_is_a_sphere_scaled_in_y(self):
        # The player: radii (0.2, 0.72). World y is scaled by 0.2 / 0.72, so the rest height is
        # (0.2 + 0.001) / (0.2 / 0.72) = 0.7236 above the floor (the walker of the render test rests at -2 + 0.7236 = -1.2764).
        end, hits, _ = sweep(FLOOR, (0, 1, 0), (0, 0.5, 0), radii=(0.2, 0.72, 0.2))
        self.assertEqual(hits, 1)
        self.assertAlmostEqual(end[1], 0.7236, places=4)

    def test_wall_slide_keeps_the_tangential_motion(self):
        # radius 0.2 from (-1, 0, 0) towards (0.2, 0, 0.6) into the wall x = 0: contact at x = -0.2 (t = 2/3), the rest
        # point is x = -0.201, and the remaining motion along the wall (z from 0.4 to 0.6) is kept.
        for response in (SLIDE, SLIDE_XZ):
            end, hits, records = sweep(WALL_X, (-1, 0, 0), (0.2, 0, 0.6), radii=(0.2, 0.2, 0.2), response=response)
            self.assertEqual(hits, 1)
            self.assertAlmostEqual(end[0], -0.201, places=5)
            self.assertAlmostEqual(end[1], 0.0, places=6)
            self.assertAlmostEqual(end[2], 0.6, places=5)
            self.assertEqual(records[0][3], (-1.0, 0.0, 0.0))
            self.assertAlmostEqual(records[0][4], 2.0 / 3.0, places=5)

    def test_head_on_wall_stops(self):
        end, hits, _ = sweep(WALL_X, (-1, 0, 0), (1, 0, 0), radii=(0.2, 0.2, 0.2))
        self.assertAlmostEqual(end[0], -0.201, places=5)
        self.assertEqual(hits, 1)

    def test_moving_away_from_a_plane_does_not_hit(self):
        self.assertEqual(sweep(FLOOR, (0, 0.6, 0), (0, 3, 0))[1], 0)       # leaving it
        self.assertEqual(sweep(FLOOR, (0, 1, 0), (5, 1, 0))[1], 0)         # parallel to it
        self.assertEqual(sweep(FLOOR, (0, -1, 0), (0, -3, 0))[1], 0)       # the back of the floor does not collide

    def test_step_edge_pushes_the_sphere_up_and_back(self):
        # A riser whose top edge is the line x = 1, y = 0.3 (along z). A radius 0.5 sphere rolls at height 0.501 towards +x:
        # the cylinder test of the edge gives contact at dx = sqrt(0.25 - 0.201^2) = 0.45785 before the edge, normal =
        # (centre - edge) / 0.5 = (-0.91570, 0.402, 0).
        riser = mesh(((1, -10, -10), (1, -10, 10), (1, 0.3, 10), (1, 0.3, -10)))   # the vertical face x = 1 below the edge
        end, hits, records = sweep(riser, (0, 0.501, 0), (3, 0.501, 0))
        self.assertGreaterEqual(hits, 1)
        x, y, z, normal, time = records[0]
        dx = math.sqrt(0.25 - 0.201 * 0.201)
        self.assertAlmostEqual(normal[0], -dx / 0.5, places=4)
        self.assertAlmostEqual(normal[1], 0.201 / 0.5, places=4)
        self.assertAlmostEqual(normal[2], 0.0, places=6)
        self.assertAlmostEqual(time, (1 - dx) / 3.0, places=4)
        # The rest of the motion (3 - 0.5422 = 2.4578) is projected on the tangent plane of the edge (the plane of the contact,
        # moved 0.001 out): the sphere is lifted over the step, not stopped by it. dv = (3, 0.501):
        # n . (dv - P) = -0.91570 * 2.45785 = -2.2507, so it ends at dv + n * (2.2507 + 0.001) = (0.9381, 1.4061).
        self.assertAlmostEqual(end[0], 0.9381, places=2)
        self.assertAlmostEqual(end[1], 1.4061, places=2)
        self.assertAlmostEqual(end[2], 0.0, places=6)

    def test_corner_stops_both_ways(self):
        # Two walls x = 0 and z = 0 (the inside of the corner is x < 0, z < 0); radius 0.2 pushed diagonally into it.
        corner = mesh(((0, -10, -10), (0, -10, 10), (0, 10, 10), (0, 10, -10)),
                      ((-10, -10, 0), (-10, 10, 0), (10, 10, 0), (10, -10, 0)))
        end, hits, records = sweep(corner, (-1, 0, -1), (0.5, 0, 0.5), radii=(0.2, 0.2, 0.2))
        self.assertGreaterEqual(hits, 2)
        self.assertAlmostEqual(end[0], -0.201, places=3)
        self.assertAlmostEqual(end[2], -0.201, places=3)
        normals = {r[3] for r in records}
        self.assertIn((-1.0, 0.0, 0.0), normals)
        self.assertIn((0.0, 0.0, -1.0), normals)

    def test_slope_slide_sums(self):
        # A ramp rising towards +x at 45 degrees through the origin: normal (-1, 1, 0) / sqrt 2. A radius 0.5 sphere falls
        # straight from (2, 3, 0) to (2, 1, 0): contact at y = 2 + 0.5 sqrt 2 = 2.7071 (t = 0.14645); the remaining fall
        # 2 * (1 - t) = 1.7071 is projected on the ramp: 1.7071 * cos 45 = 1.2071 down the slope (the 0.001 rest distance
        # moves the end point 0.0007 along the normal).
        ramp = mesh(((0, 0, -10), (0, 0, 10), (5, 5, 10), (5, 5, -10)))
        s2 = math.sqrt(2.0)
        end, hits, records = sweep(ramp, (2, 3, 0), (2, 1, 0))
        self.assertEqual(hits, 1)
        self.assertAlmostEqual(records[0][3][0], -1 / s2, places=5)
        self.assertAlmostEqual(records[0][3][1], 1 / s2, places=5)
        self.assertAlmostEqual(records[0][4], 0.14645, places=4)
        # It ends on the plane moved out to 0.501 from the ramp, at the foot of the perpendicular from dv = (2, 1):
        # dv + n * (1 / sqrt 2 + 0.501) = (2 - k, 1 + k) with k = 0.5 + 0.501 / sqrt 2 = 0.85430.
        k = 0.5 + 0.501 / s2
        self.assertAlmostEqual(end[0], 2 - k, places=4)
        self.assertAlmostEqual(end[1], 1 + k, places=4)
        # response 3 (slide in xz) with a motion that has no horizontal part: the allowed horizontal slide is 0, so the
        # sphere stays where it touched.
        end, hits, _ = sweep(ramp, (2, 3, 0), (2, 1, 0), response=SLIDE_XZ)
        self.assertEqual(hits, 1)
        self.assertAlmostEqual(end[0], 2.0, places=5)
        self.assertAlmostEqual(end[1], 2 + 0.501 * s2, places=4)   # on the plane moved out to 0.501: y = 2 + 0.501 sqrt 2

    def test_equal_hit_times_the_last_triangle_wins(self):
        # The same triangle twice: Collision::update accepts a hit with the SAME time (`t > time` is the only reject),
        # so the later triangle replaces the earlier one.
        tri = [(-1, 0, -1), (-1, 0, 1), (1, 0, 0)]
        collider = MeshCollider([(tri + tri, [(0, 1, 2), (3, 4, 5)])])
        coll = Collision()
        line = Line((0.0, 1.0, 0.0), (0.0, -2.0, 0.0))
        self.assertTrue(collider.collide(line, 0.5, coll, FLAT))
        self.assertEqual((coll.surface, coll.index), (0, 1))
        self.assertAlmostEqual(coll.time, 0.25, places=6)

    def test_a_zero_area_triangle_is_skipped(self):
        # D-139: IEEE would give a NaN plane, a NaN "hit" and a NaN position.
        pos = [(0, 0, 0), (1, 0, 0), (2, 0, 0)]    # collinear
        collider = MeshCollider([(pos, [(0, 1, 2)])])
        end, hits, _ = sweep(collider, (1, 1, 0), (1, -1, 0))
        self.assertEqual(hits, 0)
        self.assertIsNone(end)


class TestBvh(unittest.TestCase):
    def bumpy(self, rng, n=12):
        pos, tris = [], []
        for i in range(n + 1):
            for j in range(n + 1):
                pos.append((float(i), f(rng.uniform(-0.4, 0.4)), float(j)))
        for i in range(n):
            for j in range(n):
                a = i * (n + 1) + j
                b = a + 1
                c = a + n + 1
                d = c + 1
                tris.append((a, c, d))
                tris.append((a, d, b))
        return pos, tris

    def test_tree_has_leaves_of_at_most_16_triangles(self):
        rng = random.Random(7)
        pos, tris = self.bumpy(rng)
        c = MeshCollider([(pos, tris)])
        leaves = []

        def walk(node):
            if node.tris:
                leaves.append(len(node.tris))
            else:
                walk(node.left)
                walk(node.right)
        walk(c.tree)
        self.assertEqual(sum(leaves), len(tris))
        self.assertTrue(all(1 <= n <= 16 for n in leaves))
        self.assertEqual(c.tree.box.a[1] <= c.tree.box.b[1], True)

    def test_tree_equals_brute_force(self):
        rng = random.Random(11)
        pos, tris = self.bumpy(rng)
        c = MeshCollider([(pos, tris)])
        for _ in range(150):
            o = (f(rng.uniform(0, 12)), f(rng.uniform(0.5, 2.5)), f(rng.uniform(0, 12)))
            d = (f(rng.uniform(-2, 2)), f(rng.uniform(-3, 0.5)), f(rng.uniform(-2, 2)))
            line = Line(o, d)
            a = Collision()
            hit_a = c.collide(line, 0.3, a, FLAT)
            b = Collision()
            hit_b = False
            for k, t in enumerate(c.tris):
                tb = Box(c.verts[t[0]], c.verts[t[0]])
                tb.update(c.verts[t[1]])
                tb.update(c.verts[t[2]])
                lb = Box.from_line(line)
                lb.expand(0.3)
                if not tb.overlaps(lb):
                    continue
                if b.triangle_collide(line, 0.3, c.verts[t[0]], c.verts[t[1]], c.verts[t[2]]):
                    hit_b = True
            self.assertEqual(hit_a, hit_b)
            if hit_a:
                self.assertEqual(a.time, b.time)
                self.assertEqual(a.normal, b.normal)

    def test_empty_mesh_never_collides(self):
        c = MeshCollider([([], [])])
        coll = Collision()
        self.assertFalse(c.collide(Line((0.0, 0.0, 0.0), (0.0, -1.0, 0.0)), 0.5, coll, FLAT))
        self.assertTrue(c.tree_box().empty())


# --- the layout ----------------------------------------------------------------------------------------------------------

ODD_ROT = ((-1.0, 0.0, -float.fromhex('0x1.777a5cp-24')), (0.0, 1.0, 0.0), (float.fromhex('0x1.777a5cp-24'), 0.0, -1.0))
H = float.fromhex

# Printed by the C++ harness (see the module docstring): floor, radii set (0: 0.2/0.72, 1: 0.2/0.5, 2: 0.3/0.3), the start,
# the end asked for, the position the real code ended at, the number of collisions it registered.
GOLDEN_SWEEPS = [
    (43, 0, ('0x1.1885f6p+1', '-0x1.5f6b84p+6', '-0x1.50a7aep+2'), ('0x1.2d4e9cp+1', '-0x1.6297ecp+6', '-0x1.cc22f4p+1'),
     ('0x1.2d4e9cp+1', '-0x1.5edf2cp+6', '-0x1.4c383cp+2'), 1),
    (7, 2, ('0x1.8adfd6p-2', '-0x1.f24b9p+3', '-0x1.7e7314p+2'), ('-0x1.c2069cp-3', '-0x1.1036ap+4', '-0x1.c29084p+2'),
     ('0x1.343958p-2', '-0x1.f65e34p+3', '-0x1.acbc6cp+2'), 3),
    (49, 1, ('0x1.b4ef72p+2', '-0x1.972a58p+6', '-0x1.bf9e1p+0'), ('0x1.f4edd6p+2', '-0x1.9a978ap+6', '-0x1.ca6602p-1'),
     ('0x1.e68904p+2', '-0x1.921e74p+6', '-0x1.305902p+0'), 2),
    (28, 1, ('0x1.9f7844p+1', '-0x1.ced926p+5', '0x1.1dd75p+0'), ('0x1.4a4a92p+3', '-0x1.d72f26p+5', '0x1.f2d9acp+1'),
     ('0x1.e645a2p+1', '-0x1.c4051ep+5', '0x1.3322d2p+2'), 4),
    (33, 0, ('0x1.0b0e52p+3', '-0x1.0ae0dap+6', '-0x1.806aap+2'), ('0x1.d45bdp+1', '-0x1.049764p+6', '-0x1.972f94p+1'),
     ('0x1.ccdd2ep+2', '-0x1.077a9p+6', '-0x1.11cfcap+2'), 5),
]
RADII_SETS = [(0.2, 0.72, 0.2), (0.2, 0.5, 0.2), (0.3, 0.3, 0.3)]
GOLDEN_REST_Y = H('-0x1.46c226p+0')  # the player dropped from y = -1 onto floor 0 with the gravity of game.bb:1216, at rest

# Step 4.1b (D-139 item 6): picks through the floors the floor window hides. Printed by the C++ harness for the real
# World with the 61 floors of the layout: the pick starts at the local point (lx, lz) of `from_floor` 1.0 above its floor
# base, straight along dy (dy < 0 down); the floor window is [player_floor - 3, player_floor + 6], everything else hidden.
# Columns: from_floor, lx, lz, dy, player_floor, floor the full scan hits (-1 a miss), floor the window alone hits, the point
# and the time (fraction of dy). The C++ result with the hidden floors marked equalled the full scan in all of them.
GOLDEN_HIDDEN_PICKS = [
    (30, 0.5, -1.0, -40.0, 10, 30, -1, ('0x1p-1', '-0x1.fp+5', '-0x1p+0'), '0x1.99999ap-6'),
    (30, 3.0, -3.0, -40.0, 10, -1, -1, None, None),
    (45, 1.0, -2.0, -20.0, 12, 44, -1, ('0x1.cp+2', '-0x1.7p+6', '-0x1.4p+2'), '0x1.99999ap-5'),
    (20, 2.5, -0.5, 40.0, 40, 10, -1, ('0x1.4p+1', '-0x1.4p+4', '-0x1p-1'), '0x1.0cccccp-1'),
    (5, 0.5, -1.0, -40.0, 25, 5, 23, ('0x1.ep+2', '-0x1.8p+3', '-0x1.8p+2'), '0x1.99999ap-6'),
    (33, 0.5, -1.0, -40.0, 33, 33, 33, ('0x1.ep+2', '-0x1.1p+6', '-0x1.8p+2'), '0x1.99999ap-6'),
]
# What the C++ harness counted per pick on these 61 floors (Stats::pickBoxTests / pickHiddenBoxTests): one box test for
# every pickable mesh, 10 floors in the window and 51 hidden ones. 3000 random picks (random start, any direction up to 60
# long): 0 differences between "hidden floors marked" and the full scan, 1871 where the window alone gives another answer.
GOLDEN_PICK_BOX_TESTS = (61, 51)
# Where the real respawn rule found the floor under the stair landing (0.5, -1.0): at floor base - 2.0 on 59 of the 61
# floors; mapnothing (floor 38) and map_elevator_end (floor 41) are empty there, the pick falls on the floor below (40, 43).
GOLDEN_NO_LANDING_FLOOR = {38: (40, -82.0), 41: (43, -88.0)}


def floor_transform(n):
    y = float(-n * 2)
    if n % 2 == 0:
        return translation(0.0, y, 0.0)
    return (ODD_ROT[0], ODD_ROT[1], ODD_ROT[2], (8.0, y, -7.0))


def load_layout_colliders():
    from assets import cli, plan, uses
    import mesh_reader
    items, report = plan.build_plan()
    textures = {uses.entry_path(u.file, u.kind, u.flags) for found in report['uses'].values() for u in found
                if u.kind == 'texture'}
    todo = [i for i in items if plan.pack_type(i.path) == 'mesh']
    results = cli._convert_meshes(todo, report, textures, 1, cli._media_files(plan.GAME_DIR))
    out = {}
    for it in todo:
        (e,) = results[(it.pack, it.path)]
        m = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), textures)
        if m['load'] != 0:
            continue
        out[it.path] = MeshCollider([([tuple(p) for p in s['positions']], [tuple(t) for t in s['indices']])
                                     for s in m['surfaces']])
    return out


def room_path(n):
    from floors_port import room_for_floor
    return room_for_floor(n)[:-2]  # 'gfx/map0.x.m' -> 'gfx/map0.x'


def have_reference():
    try:
        from assets import plan
        return plan.GAME_DIR.is_dir()
    except Exception:  # pragma: no cover
        return False


@unittest.skipUnless(have_reference(), 'reference/original not present')
class TestLayout(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.colliders = load_layout_colliders()
        cls.objs = [(floor_transform(n), cls.colliders[room_path(n)]) for n in range(61)]

    def test_triangle_counts_of_the_layout(self):
        # What the C++ harness reported for the same 47 collapsed meshes: 30046 triangles in total, 2813 in the biggest.
        total = sum(len(c.tris) for c in self.colliders.values())
        self.assertEqual(total, 30046)
        self.assertEqual(max(len(c.tris) for c in self.colliders.values()), 2813)

    def test_the_twin_equals_the_cpp_on_real_rooms(self):
        for floor, radii_set, sv, dv, want, count in GOLDEN_SWEEPS:
            sv, dv, want = (tuple(H(x) for x in v) for v in (sv, dv, want))
            radii = tuple(f(x) for x in RADII_SETS[radii_set])
            end, hits, records = collide(sv, dv, radii, SLIDE, self.objs, broad=True)
            self.assertEqual(hits, count, floor)
            self.assertEqual(end, want, floor)
            end_full, hits_full, _ = collide(sv, dv, radii, SLIDE, self.objs, broad=False)
            self.assertEqual((end_full, hits_full), (end, hits), floor)

    def test_player_rests_on_floor_0(self):
        # game.bb:1216-1225 with the player of game.bb:489-491 dropped from the start at y = -1 onto floor 0.
        objs = [self.objs[0]]
        y, drop = -1.0, 0.0
        for _ in range(60):
            drop = f(drop - f(0.004))
            end, hits, records = collide((-2.5, y, -0.5), (-2.5, f(y + drop), -0.5), (f(0.2), f(0.72), f(0.2)), SLIDE, objs,
                                         broad=True)
            if end is not None:
                y = end[1]
                if any(r[1] < y - f(0.1) for r in records):
                    drop = 0.0
            else:
                y = f(y + drop)
        self.assertEqual(y, GOLDEN_REST_Y)
        self.assertAlmostEqual(y, -2.0 + 0.7236, places=4)

    def test_line_pick_down_onto_floor_0(self):
        # LinePick (-2.5, -1, -0.5) straight down 4 units: floor 0 is at y = -2, so time 0.25 and the normal is +y.
        n, point, normal, time = cp.line_pick(self.objs, (-2.5, -1.0, -0.5), (0.0, -4.0, 0.0))
        self.assertEqual(n, 0)
        self.assertEqual((point[1], time, normal), (-2.0, 0.25, (0.0, 1.0, 0.0)))
        n, point, normal, time = cp.line_pick(self.objs, (-2.5, -1.0, -0.5), (0.0, 4.0, 0.0))   # up: the ceiling at y = 0
        self.assertEqual(n, 0)
        self.assertEqual(point[1], 0.0)
        n, point, _, time = cp.line_pick(self.objs, (-2.5, 5.0, -0.5), (0.0, 1.0, 0.0))  # nothing above floor 0: a miss
        self.assertEqual((n, time), (-1, 1.0))

    def test_broad_phase_equals_the_full_scan(self):
        # The argument of D-139: the broad phase only leaves out meshes whose root box test would reject the sweep anyway.
        # Random sweeps (short, medium and long, falls, the three radii sets) in the rooms of 61 floors must end at
        # exactly the same float bits with and without it. (The C++ harness ran 20000 of them: 0 differences, 3470 with hits.)
        rng = random.Random(1087)
        rejected = {}
        with_hits = 0
        for i in range(120):
            n = rng.randrange(61)
            box = cp.t_box(self.objs[n][0], self.objs[n][1].tree_box())
            sv = tuple(f(rng.uniform(box.a[k], box.b[k])) for k in range(3))
            r = rng.random()
            length = rng.uniform(0.05, 0.35) if r < 0.6 else (rng.uniform(0, 2) if r < 0.9 else rng.uniform(0, 8))
            theta, phi = rng.uniform(0, 2 * math.pi), rng.uniform(-math.pi / 2, math.pi / 2)
            d = [math.cos(phi) * math.cos(theta) * length, math.sin(phi) * length, math.cos(phi) * math.sin(theta) * length]
            if rng.random() < 0.3:
                d[1] = -abs(d[1]) - 0.01
            dv = tuple(f(sv[k] + f(d[k])) for k in range(3))
            radii = tuple(f(x) for x in RADII_SETS[i % 3])
            a = collide(sv, dv, radii, SLIDE, self.objs, broad=True, stats=rejected)
            b = collide(sv, dv, radii, SLIDE, self.objs, broad=False)
            self.assertEqual((a[0], a[1]), (b[0], b[1]), (i, n, sv, dv))
            self.assertEqual(a[2], b[2])
            with_hits += 1 if a[1] else 0
        self.assertGreater(rejected['rejected'], 120 * 40)    # about 60 of 61 floors are left out per pass
        self.assertGreater(with_hits, 10)

    # --- step 4.1b: hidden floors in picks, and the walker's respawn --------------------------------------------------

    @staticmethod
    def landing_point(floor, lx, lz):
        """The world position of the local point (lx, lz) of a floor, 1.0 above its base (CreateFloor, game.bb:2049-2054)."""
        y = f(-2.0 * floor - 1.0)
        if floor % 2 == 0:
            return (f(lx), y, f(lz))
        return (f(8.0 - lx), y, f(-7.0 - lz))

    def test_picks_through_hidden_floors_equal_the_full_scan(self):
        # D-139 item 6, the owner's choice: LinePick also tests the floors the floor window hides, in creation order, so it
        # returns what a scan over every floor returns. The C++ (World::SetPickWhenHidden) did, bit for bit, for the rows
        # of GOLDEN_HIDDEN_PICKS; the twin's full scan (collision_port.line_pick, no window, no broad phase) gives the same
        # numbers, and the window alone (the old behaviour) gives another answer in 4 of the 6 rows.
        changed = 0
        for from_floor, lx, lz, dy, player, want_floor, window_floor, point, time in GOLDEN_HIDDEN_PICKS:
            start = self.landing_point(from_floor, lx, lz)
            direction = (0.0, f(dy), 0.0)
            n, got_point, normal, got_time = cp.line_pick(self.objs, start, direction)
            self.assertEqual(n, want_floor, from_floor)
            if point is not None:
                self.assertEqual(got_point, tuple(H(x) for x in point), from_floor)
                self.assertEqual(got_time, H(time), from_floor)
            lo, hi = player - 3, player + 6
            visible = [k for k in range(61) if lo <= k <= hi]
            w, _, _, _ = cp.line_pick([self.objs[k] for k in visible], start, direction)
            got_window = visible[w] if w >= 0 else -1
            self.assertEqual(got_window, window_floor, from_floor)
            changed += 1 if got_window != n else 0
            # the cost: a box test for each of the 61 floors (the 10 of the window and the 51 hidden ones)
            self.assertEqual((len(self.objs), len(self.objs) - len(visible)), GOLDEN_PICK_BOX_TESTS)
        self.assertEqual(changed, 4)

    def test_hidden_floors_come_in_creation_order(self):
        # Equal hit times resolve to the LAST entity of the scan (Collision::update keeps the last of equal times). Two
        # copies of one floor on the same place: the full scan returns the later one. The C++ harness did the same with
        # the window hiding the earlier copy, the later one, or neither (both marked), and left a hidden copy that was
        # NOT marked out: the marked floors keep their place in the creation order.
        a = (FLAT, self.colliders[room_path(0)])
        b = (FLAT, self.colliders[room_path(0)])
        n, _, _, _ = cp.line_pick([a, b], (-2.5, -1.0, -0.5), (0.0, -4.0, 0.0))
        self.assertEqual(n, 1)

    def drop(self, objs, start_y, ticks):
        """The walker's loop of game.bb:1216-1225 from (-2.5, start_y, -0.5): (final y, collisions registered)."""
        y, drop, hits_total = f(start_y), 0.0, 0
        for _ in range(ticks):
            drop = f(drop - f(0.004))
            end, hits, records = collide((-2.5, y, -0.5), (-2.5, f(y + drop), -0.5), (f(0.2), f(0.72), f(0.2)), SLIDE, objs,
                                         broad=True)
            hits_total += hits
            if end is not None:
                y = end[1]
                if any(r[1] < y - f(0.1) for r in records):
                    drop = 0.0
            else:
                y = f(y + drop)
        return y, hits_total

    def test_respawn_height_of_the_game_lands_and_the_pivot_height_falls_through(self):
        # The start of the game is ColliderDefaultY = -1.0 (game.bb:435, 805), not -1.3 (game.bb:489, where the pivot is
        # made). The floor of map0 is at y = -2.0 and the ellipsoid reaches 0.72 below its centre: at -1.3 it starts 0.02
        # inside the floor, and Blitz ignores a plane that the sphere starts more than 0.001 behind (collision.cpp:205,
        # Collision::update), so the collider falls through without one collision. The engine does the same: it is
        # faithful, the walker's start was wrong. At -1.0 it lands at y = -2.0 + 0.7236. PickedY + 0.5 (game.bb:5467) is
        # y = -1.5, 0.22 inside the floor: it falls through too when the collider is reset there.
        objs = [self.objs[0]]
        y, hits = self.drop(objs, -1.0, 60)
        self.assertEqual(y, GOLDEN_REST_Y)
        self.assertGreater(hits, 0)
        for start in (-1.3, -1.5):
            y, hits = self.drop(objs, start, 60)
            self.assertEqual(hits, 0, start)
            self.assertLess(y, -2.72, start)

    def test_the_landing_has_a_floor_in_34_of_36_rooms(self):
        # The walker respawns on floors other than 0 at the stair landing (0.5, -1.0): map0's start point has a floor
        # only in map0. A pick down 40 from the landing meets a floor at y = -2.0 (local) in 34 of the 36 rooms of the
        # first area (map0 and the 35 of the layout); mapnothing and map_elevator_end are empty there.
        from floors_port import first_area_rooms
        names = ['gfx/map0.x.m'] + list(first_area_rooms())
        self.assertEqual(len(names), 36)
        without = []
        for name in names:
            collider = self.colliders[name[:-2]]
            n, point, _, _ = cp.line_pick([(FLAT, collider)], (0.5, -1.0, -1.0), (0.0, -40.0, 0.0))
            if n < 0 or point[1] != -2.0:
                without.append(name)
        self.assertEqual(sorted(without), ['gfx/map_elevator_end.x.m', 'gfx/mapnothing.x.m'])

    def test_the_respawn_pick_finds_the_floor_under_the_landing_on_every_floor(self):
        # The same pick with the real placement of all 61 floors: the floor's own plane at base - 2.0, except the two
        # empty rooms, where the pick lands on the floor below (what the C++ reported and the walker logs as "no floor
        # under the landing").
        for floor in range(1, 61):
            start = self.landing_point(floor, 0.5, -1.0)
            n, point, _, _ = cp.line_pick(self.objs, start, (0.0, -40.0, 0.0))
            if floor in GOLDEN_NO_LANDING_FLOOR:
                self.assertEqual((n, point[1]), GOLDEN_NO_LANDING_FLOOR[floor], floor)
            else:
                self.assertEqual((n, point[1]), (floor, f(-2.0 * floor - 2.0)), floor)

    def test_odd_floors_count_as_axis_aligned(self):
        # The half turn of an odd floor has sinf(pi) = 8.7e-8 in its matrix; the broad phase must still treat it as a box.
        self.assertFalse(not cp.axis_aligned(floor_transform(1)))
        tilted = ((0.9, 0.0, 0.4), (0.0, 1.0, 0.0), (-0.4, 0.0, 0.9), (0.0, 0.0, 0.0))
        self.assertFalse(cp.axis_aligned(tilted))


class TestWalkerRoom(unittest.TestCase):
    """The room that WALK mode enters with (render_test.cpp, the walk toggle): PlayerFloor - 1 of the collider Enter
    places (pose.y - 0.58), clamped to 0..60. WalkMode's floor_ is a ROOM index (floor 0 is the start,
    Left / Right step rooms), and PlayerFloor is room + 1 on a floor, so entering in room 0 must give 0, not 1 (the owner's
    boot.log: 'WALK: entered floor=1 collider at 3.953,-1.198,-0.208'). Host arithmetic only; the C++ is not built here."""

    @staticmethod
    def room_entered(collider_y):
        from floors_port import player_floor_at_y
        return min(max(player_floor_at_y(collider_y) - 1, 0), 60)

    def test_room_0_as_the_owner_entered_it_is_room_0(self):
        self.assertEqual(self.room_entered(-1.198), 0)      # the boot.log case: PlayerFloor 1 before the fix
        self.assertEqual(self.room_entered(f(-1.0)), 0)      # the game start (ColliderDefaultY): PlayerFloor 0, clamped

    def test_a_collider_standing_in_room_n_is_room_n(self):
        rest = float.fromhex('-0x1.46c226p+0')               # the rest height on floor 0 (test_player_rests_on_floor_0)
        for n in range(61):
            self.assertEqual(self.room_entered(f(-2.0 * n + rest)), n, n)

    def test_mid_air_counts_as_the_room_whose_band_it_is_in(self):
        # room n covers y from -2n - 3.1 to -2n - 1.1. Room 1 stands at -3.2764 and its band ends at -3.1, so 0.18 above
        # a standing collider in room 1 is already room 0; just below the edge it is still room 1.
        self.assertEqual(self.room_entered(-3.09), 0)
        self.assertEqual(self.room_entered(-3.11), 1)
        self.assertEqual(self.room_entered(-3.2764), 1)


# --- EntityInView and EntityVisible ----------------------------------------------------------------------------------------

def box_at(cx, cy, cz, half=0.5):
    return Box((f(cx - half), f(cy - half), f(cz - half)), (f(cx + half), f(cy + half), f(cz + half)))


class TestInView(unittest.TestCase):
    """The camera of the game at the origin looking along +z, zoom 1, range 0.001..10: the frustum is the 16:9 picture
    (DEVIATION(D-182, OB-012); the original's is 4:3): half angles tan = 0.75 * 960 / 544 = 1.32 horizontally and 0.75
    vertically, so at distance z the box must reach |x| < 1.32 z and |y| < 0.75 z."""

    def view(self, box, at, cam=FLAT, zoom=1.0, far=10.0):
        ent = translation(*at)
        return cp.entity_in_view(ent, box, cam, zoom=zoom, far=far)

    def test_boxes_in_front(self):
        unit = box_at(0, 0, 0)
        self.assertTrue(self.view(unit, (0, 0, 5)))
        self.assertTrue(self.view(unit, (6.4, 0, 5)))          # inside x < 1.32 z
        self.assertTrue(self.view(unit, (7.5, 0, 5)))          # the conservative test: corner (7.0, y, 5.5) is inside
        self.assertFalse(self.view(unit, (8.0, 0, 5)))         # min x = 7.5 > 1.32 * max z = 7.28: outside the right plane
        self.assertFalse(self.view(unit, (0, 5.0, 5)))         # min y = 4.5 > 0.75 * max z = 4.125
        self.assertTrue(self.view(unit, (0, 3.2, 5)))
        self.assertFalse(self.view(unit, (0, 0, -5)))          # behind
        self.assertFalse(self.view(unit, (0, 0, 20)))          # past the far plane (10)
        self.assertTrue(self.view(unit, (0, 0, 10.2)))         # straddles it
        self.assertTrue(self.view(unit, (0, 0, 0)))            # the camera is inside the box

    def test_the_frustum_is_the_screen_not_4_by_3(self):
        # 6 units to the side at z = 5 (tan 1.2): on the screen, outside the original's 4:3 view (tan 1).
        unit = box_at(0, 0, 0, 0.2)
        self.assertTrue(self.view(unit, (6.0, 0, 5)))
        self.assertTrue(self.view(unit, (4.0, 0, 5)))
        self.assertFalse(self.view(unit, (7.3, 0, 5)))         # min x = 7.1 > 1.32 * 5.2
        self.assertFalse(self.view(unit, (0, 4.2, 5)))         # vertically nothing changed

    def test_zoom_narrows_it(self):
        unit = box_at(0, 0, 0, 0.2)
        self.assertTrue(self.view(unit, (4.0, 0, 5), zoom=1.0))
        self.assertFalse(self.view(unit, (4.0, 0, 5), zoom=2.0))   # tan = 0.66: |x| < 3.4
        self.assertFalse(self.view(unit, (12.0, 0, 5), zoom=1.0))
        self.assertTrue(self.view(unit, (12.0, 0, 5), zoom=0.5))   # the ending's zoom (game.bb:4223) widens it

    def test_moved_camera(self):
        cam = translation(10.0, -3.0, 2.0)
        unit = box_at(0, 0, 0)
        self.assertTrue(cp.entity_in_view(translation(10.0, -3.0, 7.0), unit, cam))
        self.assertFalse(cp.entity_in_view(translation(10.0, -3.0, -3.0), unit, cam))


class TestVisible(unittest.TestCase):
    def test_floor_between_two_points_obscures(self):
        obscurers = [(FLAT, FLOOR)]
        self.assertFalse(cp.entity_visible((0.0, 1.0, 0.0), (0.0, -1.0, 0.0), obscurers))
        self.assertTrue(cp.entity_visible((0.0, 1.0, 0.0), (3.0, 2.0, 1.0), obscurers))
        self.assertTrue(cp.entity_visible((0.0, 1.0, 0.0), (0.0, 1.0, 5.0), []))

    def test_segment_ends_before_the_surface(self):
        self.assertTrue(cp.entity_visible((0.0, 1.0, 0.0), (0.0, 0.1, 0.0), [(FLAT, FLOOR)]))  # time 1 is the limit


if __name__ == '__main__':
    unittest.main()
