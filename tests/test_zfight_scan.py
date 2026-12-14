"""Unit tests of tests/zfight_scan.py: the geometry predicates, the depth model, the placement of the cubes, the pair scan
on small synthetic scenes and the ranking rules. No reference/ data is needed (the full scan, `python3
tests/zfight_scan.py`, is the report tool; its numbers are in docs/ZFIGHT_SCAN.md)."""
import math
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import zfight_scan as z  # noqa: E402


def up_quad(x0, z0, x1, z1, y):
    """Two triangles of a quad facing up (+y), wound as Blitz front faces."""
    return [((x0, y, z0), (x0, y, z1), (x1, y, z0)), ((x1, y, z0), (x0, y, z1), (x1, y, z1))]


class Predicates(unittest.TestCase):
    def test_cube_faces_match_createcube_table(self):
        # meshutil.cpp:5-8 normals, one per face, two triangles each, in this order
        want = [(0, 0, -1), (1, 0, 0), (0, 0, 1), (-1, 0, 0), (0, 1, 0), (0, -1, 0)]
        tris = z.cube_triangles()
        self.assertEqual(len(tris), 12)
        for face, n in enumerate(want):
            for t in tris[face * 2:face * 2 + 2]:
                got, area = z.tri_normal(*t)
                self.assertEqual(tuple(round(c) for c in got), n)
                self.assertAlmostEqual(area, 2.0)       # a 2 x 2 face: two triangles of 2 m2

    def test_degenerate_triangle(self):
        self.assertIsNone(z.tri_normal((0, 0, 0), (1, 0, 0), (2, 0, 0)))

    def test_overlap_of_identical_coplanar_triangles(self):
        t = ((0, 0, 0), (0, 0, 1), (1, 0, 0))
        n, _ = z.tri_normal(*t)
        r = z.overlap_info(t, n, t, n)
        self.assertAlmostEqual(r['area'], 0.5)
        self.assertEqual((r['smin'], r['smax']), (0.0, 0.0))
        self.assertTrue(z.same_triangle(t, t))

    def test_overlap_area_of_shifted_triangle(self):
        a = ((0, 0, 0), (0, 0, 1), (1, 0, 0))
        b = tuple((p[0] + 0.5, p[1], p[2]) for p in a)
        n, _ = z.tri_normal(*a)
        self.assertAlmostEqual(z.overlap_info(a, n, b, n)['area'], 0.125)
        self.assertFalse(z.same_triangle(a, b))

    def test_touching_edge_is_no_overlap(self):
        a = ((0, 0, 0), (0, 0, 1), (1, 0, 0))
        b = tuple((p[0] + 1.0, p[1], p[2]) for p in a)       # shares only the point (1, 0, 0)... and nothing else
        n, _ = z.tri_normal(*a)
        r = z.overlap_info(a, n, b, n)
        self.assertTrue(r is None or r['area'] < 1e-9)

    def test_separation_and_front(self):
        a = ((0, 0, 0), (0, 0, 1), (1, 0, 0))
        b = tuple((p[0], p[1] + 0.003, p[2]) for p in a)     # B is 3 mm above A, same facing
        n, _ = z.tri_normal(*a)
        r = z.overlap_info(a, n, b, n)
        self.assertAlmostEqual(r['smin'], 0.003, places=9)
        self.assertAlmostEqual(r['smax'], 0.003, places=9)
        self.assertEqual(r['front'], -1)                       # A is behind B
        self.assertEqual(z.overlap_info(b, n, a, n)['front'], 1)

    def test_crossing_planes_are_not_a_finding(self):
        a = ((0, 0, 0), (0, 0, 2), (2, 0, 0))
        b = ((0, -0.5, 0), (0, 0.5, 2), (2, -0.5, 0))        # tilted through A's plane
        na, _ = z.tri_normal(*a)
        nb, _ = z.tri_normal(*b)
        self.assertIsNone(z.overlap_info(a, na, b, nb))

    def test_uv_difference(self):
        a = ((0, 0, 0), (0, 0, 1), (1, 0, 0))
        n, _ = z.tri_normal(*a)
        uv = ((0, 0), (0, 1), (1, 0))
        self.assertAlmostEqual(z.overlap_info(a, n, a, n, uv, uv)['uvd'], 0.0)
        uv2 = tuple((u + 0.25, v) for u, v in uv)
        self.assertAlmostEqual(z.overlap_info(a, n, a, n, uv, uv2)['uvd'], 0.25)

    def test_ray_triangle(self):
        t = ((0, 0, 0), (0, 0, 2), (2, 0, 0))
        self.assertAlmostEqual(z.ray_triangle((0.2, 1.0, 0.2), (0, -1, 0), *t, 10.0), 1.0)
        self.assertIsNone(z.ray_triangle((0.2, 1.0, 0.2), (0, 1, 0), *t, 10.0))      # away
        self.assertIsNone(z.ray_triangle((1.8, 1.0, 1.8), (0, -1, 0), *t, 10.0))     # outside


class DepthModel(unittest.TestCase):
    def test_depth_range(self):
        self.assertAlmostEqual(z.depth01(10.0), 1.0, places=9)
        self.assertAlmostEqual(z.depth01(0.002), 0.5 * 10.0 / 9.999, places=6)

    def test_step_matches_closed_form(self):
        # 2^-24 * (f - n) * z^2 / (f * n) for float depth in [0.5, 1)
        for d in (0.5, 1.0, 2.8, 10.0):
            want = 2.0 ** -24 * (z.FAR - z.NEAR) * d * d / (z.FAR * z.NEAR)
            self.assertAlmostEqual(z.depth_step(d) / want, 1.0, places=6)
        # float32 and 24-bit integer depth are the same size of step here; 16 bit is 256 times coarser
        self.assertAlmostEqual(z.depth_step(2.0, 24) / z.depth_step(2.0), 1.0, delta=0.01)
        self.assertAlmostEqual(z.depth_step(2.0, 16) / z.depth_step(2.0, 24), 256.0, delta=0.5)

    def test_fight_range(self):
        self.assertEqual(z.fight_range(0.0), 0.0)
        self.assertAlmostEqual(z.fight_range(0.010), 9.16, delta=0.05)     # the 1 cm of the sign cubes, 2 steps
        self.assertAlmostEqual(z.fight_range(0.010, bits=16), 0.57, delta=0.02)
        self.assertEqual(z.fight_range(0.1), math.inf)
        r = [z.fight_range(s) for s in (0.0002, 0.0005, 0.001, 0.002, 0.005)]
        self.assertEqual(r, sorted(r))

    def test_float_depth_cannot_separate(self):
        self.assertTrue(z.same_float_depth(10.0, 1e-6))
        self.assertFalse(z.same_float_depth(1.0, 1e-3))


class Placement(unittest.TestCase):
    def test_half_turn_of_odd_floors(self):
        self.assertEqual(z.place_point((1.0, 2.0, 3.0), 0), (1.0, 2.0, 3.0))
        self.assertEqual(z.place_point((1.0, 2.0, 3.0), 1), (7.0, 2.0, -10.0))     # game.bb:2051-2053

    def test_sign_position(self):
        self.assertEqual(z.sign_box(0), ((-0.24, -0.6, -0.5), (0.25, 0.25, 0.25)))      # game.bb:2113-2117
        c, _ = z.sign_box(3)
        self.assertAlmostEqual(c[0], 8.24)
        self.assertAlmostEqual(c[1], -6.6)
        self.assertAlmostEqual(c[2], -6.5)

    def test_door_and_label_boxes(self):
        self.assertEqual(z.DOOR_BOX, ((-3.5, -1.0, -0.5), (0.5, 1.0, 0.5)))
        self.assertEqual(z.LABEL_BOX, ((0.34, -0.7, -1.49), (0.35, 0.35, 0.35)))

    def test_event_objects_cover_both_parities(self):
        for (_label, _act, _line, half, fn, rooms) in z.EVENT_OBJECTS:
            self.assertEqual(len(half), 3)
            self.assertTrue(rooms)
            for odd in (0, 1):
                self.assertEqual(len(fn(odd)), 3)
        # p even <-> odd room: startx 7.5 (game.bb:2896-2897)
        self.assertEqual(z._sx(1), 7.5)
        self.assertEqual(z._fz(0), -0.25)


class PairScan(unittest.TestCase):
    def scan(self, ta, tb, dy=0.0, same=False):
        a = z.Inst('a', ta, 0)
        b = a if same else z.Inst('b', tb, 0)
        return z.scan_pair(a, b, dy, same=same)

    def test_coplanar_overlap_found(self):
        recs = self.scan(up_quad(0, 0, 2, 2, 0.0), up_quad(1, 1, 3, 3, 0.0))
        self.assertTrue(recs)
        self.assertAlmostEqual(sum(r['area'] for r in recs), 1.0)       # the 1 x 1 corner, counted once per tri pair
        self.assertTrue(all(r['smax'] < 1e-9 for r in recs))

    def test_near_coplanar_found_with_separation(self):
        recs = self.scan(up_quad(0, 0, 2, 2, 0.0), up_quad(0, 0, 2, 2, 0.004))
        self.assertTrue(recs)
        self.assertAlmostEqual(min(r['smin'] for r in recs), 0.004, places=9)

    def test_dy_moves_the_second_instance(self):
        a, b = up_quad(0, 0, 2, 2, 0.0), up_quad(0, 0, 2, 2, 2.0)
        self.assertFalse(self.scan(a, b))
        self.assertTrue(self.scan(a, b, dy=-2.0))                        # b moved down by 2: same plane

    def test_opposite_facing_is_not_scanned(self):
        flipped = [(t[0], t[2], t[1]) for t in up_quad(0, 0, 2, 2, 0.0)]    # a ceiling in the same plane
        self.assertFalse(self.scan(up_quad(0, 0, 2, 2, 0.0), flipped))

    def test_far_apart_is_not_found(self):
        self.assertFalse(self.scan(up_quad(0, 0, 2, 2, 0.0), up_quad(0, 0, 2, 2, 0.2)))

    def test_model_against_itself_counts_each_pair_once(self):
        both = up_quad(0, 0, 2, 2, 0.0) + up_quad(0, 0, 2, 2, 0.0)
        recs = self.scan(both, None, same=True)
        # four triangles in two identical quads: the two identical pairs across the quads; the other pairs (the
        # neighbours inside one quad, the crossed ones) only share an edge
        self.assertEqual(len(recs), 2)
        self.assertTrue(all(r['ident'] for r in recs))

    def test_cluster_merges_a_patch(self):
        a = z.Inst('a', up_quad(0, 0, 2, 2, 0.0), 0)
        b = z.Inst('b', up_quad(0, 0, 2, 2, 0.0), 0)
        recs = z.scan_pair(a, b, 0.0)
        for r in recs:
            r['n'] = (0.0, 1.0, 0.0)
            r['pkey'] = (0, 10, 0)
            r['pd'] = 0.0
        cl = z.cluster(recs)
        self.assertEqual(len(cl), 1)
        self.assertAlmostEqual(cl[0]['area'], 4.0)


class Ranking(unittest.TestCase):
    def spot(self, **kw):
        s = dict(kind='joint', k=1, area=1.0, free=3.0, onset=0.0, per100=2.0, ident=False, same_tex=False, uvd=1.0,
                 smin=0.0, smax=0.0)
        s.update(kw)
        return s

    def test_critical(self):
        self.assertEqual(z.classify(self.spot())[0], 'CRITICAL')

    def test_rare_is_major_or_minor(self):
        self.assertEqual(z.classify(self.spot(per100=0.5))[0], 'MAJOR')
        self.assertEqual(z.classify(self.spot(per100=0.01))[0], 'MINOR')

    def test_hidden_fogged_tiny_and_invisible(self):
        self.assertEqual(z.classify(self.spot(free=0.1))[0], 'MINOR')
        self.assertEqual(z.classify(self.spot(onset=9.0, smin=0.01))[0], 'MINOR')
        self.assertEqual(z.classify(self.spot(area=0.01))[0], 'MINOR')
        self.assertEqual(z.classify(self.spot(ident=True, same_tex=True))[0], 'MINOR')
        self.assertEqual(z.classify(self.spot(same_tex=True, uvd=0.0))[0], 'MINOR')

    def test_canonical_frame_merges_parities(self):
        c = dict(box=((0.0, -2.0, -1.0), (1.0, -2.0, 0.0)), normal=(0.0, -1.0, 0.0), pa=1)
        lo, hi, n = z.canon(c)
        self.assertEqual((lo, hi), ((7.0, -2.0, -7.0), (8.0, -2.0, -6.0)))
        self.assertEqual(n, (-0.0, -1.0, -0.0))


if __name__ == '__main__':
    unittest.main()
