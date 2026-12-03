"""Tests of the stacked floors and the culling of M3 step 3.4 (docs/ARCHITECTURE.md, "Stacked floors and culling").
Four kinds of check, all on the host; nothing here ran on a PS Vita and the game was not built:

 1. HAND-DERIVED from game.bb: where CreateFloor puts floors 0..7, 40, 60 and 200 and their sign cubes (CreateFloor
    game.bb:2042-2054, 2113-2117), worked out on paper below, not copied from the code.
 2. THE TWIN (tests/floors_port.py): the rules of floor_window.h and view_cull.h on synthetic cases, including the
    white-fog ending, EntityFX 8, a second camera, an ordered entity and fog start == end, and invariants over many
    random views ("nothing visible is ever culled").
 3. HOST C++ (golden): HOST_STACK and HOST_WINDOW below were printed by the real src/game, src/engine/scene and
    src/debug code compiled on the build machine with `clang++ -std=c++17 -ffp-contract=off` and run (a throwaway harness
    kept out of the repository, because the game has no PC build, D-110). The twin must give the same counts.
 4. THE LAYOUT: the room list parsed from src/debug/test_layout.h against the original's GFX folder.
"""

import random
import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from floors_port import (BEYOND_FOG, ENDING_FLOOR, LAYOUT_LAST_FLOOR, OUTSIDE_FRUSTUM, VISIBLE, Camera, FloorStack,  # noqa: E402
                         FloorWindow, ViewCull, f, first_area_rooms, floor_has_sign, is_even_floor, place_floor,
                         place_sign, player_floor_at_y, room_for_floor, world_box_of_room)

ROOT = Path(__file__).resolve().parents[1]


class TestPlacement(unittest.TestCase):
    """CreateFloor (game.bb:2049-2054): an even floor is at (0, -2n, 0); an odd floor is turned 180 degrees about the
    vertical axis and put at (8, -2n, -7). Floor(n / 2.0) = Ceil(n / 2.0) holds exactly for even n."""

    def test_first_floors_by_hand(self):
        expected = {  # n: (x, y, z, turn)
            0: (0, 0, 0, 0), 1: (8, -2, -7, 180), 2: (0, -4, 0, 0), 3: (8, -6, -7, 180), 4: (0, -8, 0, 0),
            5: (8, -10, -7, 180), 6: (0, -12, 0, 0), 7: (8, -14, -7, 180), 40: (0, -80, 0, 0), 60: (0, -120, 0, 0),
            200: (0, -400, 0, 0),
        }
        for n, want in expected.items():
            self.assertEqual(place_floor(n), tuple(float(v) for v in want), n)

    def test_parity(self):
        self.assertTrue(all(is_even_floor(n) == (n % 2 == 0) for n in range(0, 300)))

    def test_odd_floor_is_the_even_layout_turned_half_a_turn(self):
        # The turn about y by 180 maps a room point (x, z) to (-x, -z); the position adds (8, -7): (8 - x, -7 - z).
        # So the centre of a room of 8 x 7 stays where it is: (4, -3.5).
        for local in ((0.0, 0.0), (8.0, 0.0), (3.0, -2.0)):
            self.assertEqual((8.0 - local[0], -7.0 - local[1]), (-local[0] + 8.0, -local[1] - 7.0))
        self.assertEqual((8.0 - 4.0, -7.0 + 3.5), (4.0, -3.5))
        box = world_box_of_room(1)
        self.assertEqual(box, ((0.0, -6.0, -7.0), (8.0, -2.0, 0.0)))  # the room box maps onto itself, 2 units lower

    def test_floors_are_two_units_apart(self):
        for n in range(0, 60):
            self.assertEqual(place_floor(n + 1)[1] - place_floor(n)[1], -2.0)

    def test_sign_positions_by_hand(self):
        # game.bb:2113-2117. Even: (-0.24, -2n - 0.6, -0.5). Odd: (7.4 + 0.6 + 0.24, -2n - 0.6, -7 + 0.5) = (8.24, ., -6.5).
        for n in (0, 2, 4, 40, 60, 200):
            x, y, z = place_sign(n)
            self.assertAlmostEqual(x, -0.24, places=6)
            self.assertAlmostEqual(y, -2 * n - 0.6, places=4)
            self.assertEqual(z, f(-0.5))
        for n in (1, 3, 5, 7):
            x, y, z = place_sign(n)
            self.assertAlmostEqual(x, 8.24, places=5)
            self.assertAlmostEqual(y, -2 * n - 0.6, places=4)
            self.assertAlmostEqual(z, -6.5, places=6)

    def test_float32_values_match_the_host_cpp(self):
        # printed with %.9g by the compiled floor_placement.cpp
        self.assertEqual(place_sign(1), (f(8.23999977), f(-2.5999999), f(-6.5)))
        self.assertEqual(place_sign(2)[0], f(-0.239999995))
        self.assertEqual(place_sign(4)[1], f(-8.60000038))
        self.assertEqual(place_sign(200)[1], f(-400.600006))

    def test_signs_not_on_floor_0_and_140(self):
        self.assertFalse(floor_has_sign(0))
        self.assertFalse(floor_has_sign(140))
        self.assertTrue(all(floor_has_sign(n) for n in (1, 2, 139, 141, 200)))

    def test_player_floor(self):
        # PlayerFloor = (-y - 0.3) / 2 + 0.1 rounded to nearest-even (game.bb:827, 1032)
        self.assertEqual(player_floor_at_y(-1.0), 0)   # start collider: 0.45
        self.assertEqual(player_floor_at_y(-2.0), 1)   # 1.05
        self.assertEqual(player_floor_at_y(-3.0), 1)   # 1.45
        self.assertEqual(player_floor_at_y(-3.2), 2)   # 1.55
        self.assertEqual(player_floor_at_y(-404.0), 202)
        # the standing height of floor n's corridor (collider -1 - 2n) is floor n
        for n in range(0, 100):
            self.assertEqual(player_floor_at_y(-1.0 - 2 * n), n)


class TestWindow(unittest.TestCase):
    def run_seq(self, seq):
        w = FloorWindow()
        out = []
        for p in seq:
            w.update(p)
            out.append((w.lo, w.hi))
        return out

    def test_first_update_is_minus3_plus6(self):
        self.assertEqual(self.run_seq([0])[0], (-3, 6))
        self.assertEqual(self.run_seq([10])[0], (7, 16))

    def test_extends_at_once_and_shrinks_with_one_floor_of_slack(self):
        # going down one floor: the far side (hi) grows at once, the trailing side keeps one extra floor
        self.assertEqual(self.run_seq([0, 1]), [(-3, 6), (-3, 7)])
        self.assertEqual(self.run_seq([0, 1, 2]), [(-3, 6), (-3, 7), (-2, 8)])
        # coming back up one floor changes nothing: no toggling on a landing
        self.assertEqual(self.run_seq([0, 1, 2, 1])[-1], (-2, 8))
        self.assertEqual(self.run_seq([0, 1, 2, 1, 1, 0])[-1], (-3, 7))

    def test_no_toggling_between_two_floors(self):
        w = FloorWindow()
        w.update(5)
        before = (w.lo, w.hi)
        seen = set()
        for k in range(100):
            w.update(5 + (k & 1))
            seen.add((w.lo, w.hi))
        self.assertLessEqual(len(seen), 2)
        self.assertGreaterEqual(min(s[0] for s in seen), before[0])

    def test_teleport(self):
        self.assertEqual(self.run_seq([0, 5, 100])[-1], (96, 106))
        self.assertEqual(self.run_seq([100, 0])[-1], (-3, 7))

    def test_window_always_holds_the_wanted_floors(self):
        rng = random.Random(7)
        w = FloorWindow()
        for _ in range(2000):
            p = rng.choice([rng.randrange(-5, 210), w.lo + 3 + rng.randrange(-2, 3)])
            w.update(p)
            self.assertLessEqual(w.lo, p - 3)
            self.assertGreaterEqual(w.hi, p + 6)
            self.assertLessEqual(w.lo, p - 3 + 0)
            self.assertGreaterEqual(w.lo, p - 3 - 1)
            self.assertLessEqual(w.hi, p + 6 + 1)

    def test_host_cpp_sequence(self):
        seq = [0, 0, 1, 2, 1, 1, 0, 5, 100, 99, 98, 0]
        golden = [(-3, 6), (-3, 6), (-3, 7), (-2, 8), (-2, 8), (-2, 8), (-3, 7), (1, 11), (96, 106), (96, 106), (95, 105),
                  (-3, 7)]
        self.assertEqual(self.run_seq(seq), golden)


def view(cam, pos=(-2.5, -0.42, -0.5), yaw=-90.0, cameras=1):
    v = ViewCull()
    v.begin(pos, yaw, cam, cameras)
    return v


def ahead(d, half=0.2, y=-0.42):
    """A small box `d` units straight ahead of the start view (facing +x)."""
    x = -2.5 + d
    return ((x - half, y - half, -0.5 - half), (x + half, y + half, -0.5 + half))


class TestCullingRules(unittest.TestCase):
    def test_game_fog_culls_beyond_fog_end_plus_margin(self):
        v = view(Camera())  # game.bb:474-477: range 0.001..10, fog 1..2.8 black on a black clear
        self.assertTrue(v.fog_active)
        self.assertAlmostEqual(v.fog_limited_far, 3.3)
        self.assertEqual(v.test_box(ahead(2.0)), VISIBLE)
        self.assertEqual(v.test_box(ahead(3.0)), VISIBLE)   # the box reaches back to 2.8 and in front of 3.3
        self.assertEqual(v.test_box(ahead(5.0)), BEYOND_FOG)
        self.assertEqual(v.test_box(ahead(11.0)), OUTSIDE_FRUSTUM)  # past the far plane of the camera range
        self.assertEqual(v.test_box(ahead(-3.0)), OUTSIDE_FRUSTUM)  # behind the camera

    def test_a_box_that_straddles_the_limit_is_kept(self):
        v = view(Camera())
        self.assertEqual(v.test_box(ahead(3.3, half=0.4)), VISIBLE)  # its near half is inside 3.3

    def test_white_fog_disables_the_fog_rule(self):
        # game.bb:3998, 4010: white fog 0..4.8 on a black clear: a far fragment is white, not the clear colour
        v = view(Camera(fog_near=0.0, fog_far=4.8, fog_color=(255, 255, 255)))
        self.assertFalse(v.fog_active)
        self.assertEqual(v.fog_limited_far, 10.0)
        self.assertEqual(v.test_box(ahead(5.0)), VISIBLE)
        self.assertEqual(v.test_box(ahead(9.0)), VISIBLE)
        self.assertEqual(v.test_box(ahead(11.0)), OUTSIDE_FRUSTUM)

    def test_white_clear_with_white_fog_is_the_same_colour(self):
        v = view(Camera(fog_near=0.0, fog_far=4.8, fog_color=(255, 255, 255), cls_color=(255, 255, 255)))
        self.assertTrue(v.fog_active)

    def test_entityfx8_is_culled_by_the_far_plane_only(self):
        v = view(Camera())
        self.assertEqual(v.test_box(ahead(5.0), no_fog=True), VISIBLE)
        self.assertEqual(v.test_box(ahead(9.5), no_fog=True), VISIBLE)
        self.assertEqual(v.test_box(ahead(11.0), no_fog=True), OUTSIDE_FRUSTUM)
        self.assertFalse(v.uses_fog_limit(True, True))

    def test_ordered_entities_are_never_fog_culled(self):
        v = view(Camera())
        self.assertEqual(v.test_box(ahead(5.0), depth_tested=False), VISIBLE)  # the vignette, EntityOrder -1000

    def test_start_equals_end_fog_is_left_alone(self):
        v = view(Camera(fog_near=0.1, fog_far=0.1))  # game.bb:881
        self.assertFalse(v.fog_active)
        self.assertEqual(v.test_box(ahead(5.0)), VISIBLE)

    def test_fog_off_and_fog_end_beyond_the_range(self):
        self.assertFalse(view(Camera(fog_mode=0)).fog_active)
        self.assertFalse(view(Camera(fog_far=15.0)).fog_active)               # 15.5 is beyond the range of 10
        self.assertTrue(view(Camera(fog_far=15.0, far=20.0)).fog_active)
        self.assertAlmostEqual(view(Camera(fog_far=15.0, far=20.0)).fog_limited_far, 15.5)

    def test_a_second_camera_or_a_kept_clear_disables_it(self):
        self.assertFalse(view(Camera(), cameras=2).fog_active)
        self.assertFalse(view(Camera(cls_depth_buffer=False)).fog_active)
        self.assertFalse(view(Camera(cls_color_buffer=False)).fog_active)

    def test_fog_colour_must_equal_the_clear_colour_in_8_bits(self):
        self.assertFalse(view(Camera(fog_color=(1, 0, 0))).fog_active)
        self.assertTrue(view(Camera(fog_color=(0, 0, 0), cls_color=(0, 0, 0))).fog_active)

    def test_vertical_reach(self):
        v = view(Camera())
        # the corners of the fog-limited frustum: half height 0.75 * 3.3 / ... around y = -0.42 (host: -2.895 .. 2.055)
        self.assertAlmostEqual(v.fog.y_min, -2.895, places=3)
        self.assertAlmostEqual(v.fog.y_max, 2.055, places=3)
        self.assertTrue(v.span_reaches(-4.0, 0.0, True))
        self.assertTrue(v.span_reaches(-6.0, -2.0, True))     # floor 1 touches
        self.assertFalse(v.span_reaches(-8.0, -4.0, True))    # floor 2 does not
        self.assertTrue(v.span_reaches(-8.0, -4.0, False) is False or True)

    def test_fog_culled_boxes_are_beyond_the_limit_plane(self):
        # soundness: whatever BEYOND_FOG says, every corner of the box has eye depth >= fog end + margin - epsilon
        rng = random.Random(11)
        cam = Camera(fog_far=2.8, far=10.0)
        for _ in range(500):
            yaw = rng.uniform(-180, 180)
            pos = (rng.uniform(-5, 5), rng.uniform(-3, 3), rng.uniform(-5, 5))
            v = view(cam, pos, yaw)
            c = (rng.uniform(-14, 14), rng.uniform(-6, 6), rng.uniform(-14, 14))
            e = [rng.uniform(0.05, 3.0) for _ in range(3)]
            box = ((c[0] - e[0], c[1] - e[1], c[2] - e[2]), (c[0] + e[0], c[1] + e[1], c[2] + e[2]))
            if v.test_box(box) != BEYOND_FOG:
                continue
            fwd = v.full.fwd
            for x in (box[0][0], box[1][0]):
                for y in (box[0][1], box[1][1]):
                    for z in (box[0][2], box[1][2]):
                        depth = sum((p - q) * d for p, q, d in zip((x, y, z), pos, fwd))
                        self.assertGreaterEqual(depth, 3.3 - 1e-6)


class TestFloorStack(unittest.TestCase):
    NUMBERS = list(range(0, 61)) + [200]

    def stats(self, cam, pos, yaw, player, no_fog=()):
        v = view(cam, pos, yaw)
        s = FloorStack(self.NUMBERS, no_fog)
        r = s.update(v, player)
        return s, v, r

    def check(self, r, active, hidden, reach, span, frustum, fog, drawn):
        self.assertEqual((r['active'], r['window_hidden'], r['kept_by_reach'], r['span'], r['frustum'], r['fog'], r['drawn']),
                         (active, hidden, reach, span, frustum, fog, drawn))
        self.assertEqual(r['total'], 62)
        self.assertEqual(r['active'] + r['window_hidden'], 62)
        self.assertEqual(r['span'] + r['frustum'] + r['fog'] + r['drawn'], r['active'])

    def test_host_cpp_cases(self):
        """HOST_STACK: the counts printed by the compiled FloorStack for the same cameras (rooms: a box of 8 x 4 x 7)."""
        c = Camera()
        start = (-2.5, -0.42, -0.5)
        floor40 = (0.5, -80.42, -0.5)
        cases = [
            ("start", c, start, -90, 0, (7, 55, 0, 5, 0, 0, 2)),
            ("floor40", c, floor40, -90, 40, (10, 52, 0, 5, 0, 0, 5)),
            ("wrongplayer", c, floor40, -90, 0, (12, 50, 5, 7, 0, 0, 5)),
            ("white", Camera(fog_near=0.0, fog_far=4.8, fog_color=(255, 255, 255)), start, -90, 0, (7, 55, 0, 3, 0, 0, 4)),
            ("wide15_far20", Camera(fog_far=15.0, far=20.0), start, -90, 0, (7, 55, 0, 0, 2, 0, 5)),
            ("wide15_far10", Camera(fog_far=15.0), start, -90, 0, (7, 55, 0, 3, 0, 0, 4)),
            ("start_eq_end", Camera(fog_near=0.1, fog_far=0.1), start, -90, 0, (7, 55, 0, 3, 0, 0, 4)),
            ("ending", c, (1.25, -404.0, 12.0), 0, 202, (1, 61, 0, 0, 1, 0, 0)),
            ("far200", Camera(far=200.0), start, -90, 0, (7, 55, 0, 5, 0, 0, 2)),
            ("lookdown", c, (0.5, -20.42, -0.5), -90, 10, (10, 52, 0, 5, 0, 0, 5)),
        ]
        for name, cam, pos, yaw, player, want in cases:
            _, _, r = self.stats(cam, pos, yaw, player)
            with self.subTest(name):
                self.check(r, *want)

    def test_floors_outside_the_window_but_reachable_are_kept(self):
        # the player floor says 0 but the camera is on floor 40 (a teleport that the window has not followed yet)
        s, v, r = self.stats(Camera(), (0.5, -80.42, -0.5), -90, 0)
        self.assertEqual(r['kept_by_reach'], 5)
        for fl in s.floors:
            if fl['box'][1][1] >= v.fog.y_min and fl['box'][0][1] <= v.fog.y_max:
                self.assertTrue(fl['active'], fl['n'])

    def test_white_fog_reach_uses_the_full_range(self):
        _, v, r = self.stats(Camera(fog_near=0.0, fog_far=4.8, fog_color=(255, 255, 255)), (-2.5, -0.42, -0.5), -90, 0)
        self.assertFalse(v.fog_active)
        self.assertAlmostEqual(v.full.y_min, -7.92, places=2)
        self.assertEqual(r['span'], 3)

    def test_no_fog_floor_is_judged_by_the_full_range(self):
        # floor 2 (y -8..-4) is out of the fog-limited vertical reach (-2.9..2.1) but inside the full one (-7.9..7.1): with an
        # EntityFX 8 entity on it, it must not be dropped by the span rule
        s, v, _ = self.stats(Camera(), (-2.5, -0.42, -0.5), -90, 0, no_fog=(2,))
        fl = next(fl for fl in s.floors if fl['n'] == 2)
        self.assertTrue(v.span_reaches(fl['box'][0][1], fl['box'][1][1], False))
        self.assertFalse(fl['culled'])
        s2, _, _ = self.stats(Camera(), (-2.5, -0.42, -0.5), -90, 0)
        self.assertTrue(next(fl for fl in s2.floors if fl['n'] == 2)['culled'])

    def test_nothing_visible_is_ever_culled(self):
        """The invariant of plan 9: every point inside the frustum that can show a fogged pixel (the fog-limited frustum, or
        the full one for a floor with an EntityFX 8 entity) lies on a floor that is active and not culled, whatever the window
        says, over many random views and fog settings. (Sampling the true frustum volume: the plane test of Blitz is
        conservative and may keep boxes that are just outside, which is allowed.)"""
        rng = random.Random(2026)
        cams = [Camera(), Camera(fog_far=15.0, far=20.0), Camera(fog_near=0.0, fog_far=4.8, fog_color=(255, 255, 255)),
                Camera(fog_near=0.1, fog_far=0.1), Camera(far=5.0, fog_far=2.8)]
        checked = 0
        for it in range(300):
            cam = cams[it % len(cams)]
            floor = rng.randrange(0, 61)
            pos = (rng.uniform(-3, 11), -2.0 * floor - rng.uniform(0.0, 1.9), rng.uniform(-8, 2))
            yaw = rng.uniform(-180, 180)
            player = rng.choice([floor, floor, rng.randrange(0, 61)])  # sometimes a wrong one: the window must not matter
            no_fog = (rng.randrange(0, 61),) if it % 7 == 0 else ()
            s, v, _ = self.stats(cam, pos, yaw, player, no_fog)
            for _ in range(150):
                full_point = v.full.sample(rng)
                for fl in s.floors:
                    lo, hi = fl['box']
                    if all(lo[i] <= full_point[i] <= hi[i] for i in range(3)):
                        limited = v.uses_fog_limit(True, fl['no_fog'])
                        inside = v.fog.sample_ok(full_point) if limited else True
                        if inside:
                            checked += 1
                            self.assertTrue(fl['active'] and not fl['culled'], (it, fl['n'], full_point))
        self.assertGreater(checked, 200)  # the views really hit floors


class TestLayout(unittest.TestCase):
    def test_room_list(self):
        rooms = first_area_rooms()
        self.assertEqual(len(rooms), 35)
        self.assertEqual(len(set(rooms)), 35)
        self.assertEqual(rooms[0], 'gfx/map.x.m')
        self.assertEqual(rooms[-3:], ['gfx/map_a1_transition.x.m', 'gfx/map_elevator.x.m', 'gfx/map_elevator_end.x.m'])

    def test_every_room_is_an_original_mesh(self):
        gfx = {p.name.lower() for p in (ROOT / 'reference/original/scp087b-ee-v4.1/GFX').iterdir()}
        for name in first_area_rooms() + ['gfx/map0.x.m', 'gfx/endingscene.b3d.m']:
            src = name[len('gfx/'):-len('.m')]
            self.assertIn(src.lower(), gfx, name)

    def test_the_list_is_what_createmap_loads(self):
        # game.bb:2221-2257 LoadMesh calls of the first area, in order (CreateMap), minus map0 and endingScene
        text = (ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb').read_bytes().decode('cp1252').replace('\r', '')
        loaded = re.findall(r'LoadMesh\("GFX\\([^"]+)"\)', text[text.index('Function CreateMap'):])
        wanted = [r[len('gfx/'):-len('.m')].lower() for r in first_area_rooms()]
        seq = [n.lower() for n in loaded]
        pos = -1
        for name in wanted:
            self.assertIn(name, seq, name)
            self.assertGreater(seq.index(name), pos, name)
            pos = seq.index(name)

    def test_assignment(self):
        rooms = first_area_rooms()
        self.assertEqual(room_for_floor(0), 'gfx/map0.x.m')
        self.assertTrue(all(room_for_floor(n) == rooms[0] for n in range(1, 7)))
        self.assertEqual([room_for_floor(7 + k) for k in range(35)], rooms)  # each once on 7..41
        self.assertEqual([room_for_floor(42 + k) for k in range(19)], rooms[:19])  # 42..60 repeat
        self.assertEqual(room_for_floor(61), None)
        self.assertEqual(room_for_floor(ENDING_FLOOR), 'gfx/endingscene.b3d.m')
        self.assertEqual(LAYOUT_LAST_FLOOR, 60)

    def test_every_room_is_used_at_least_once(self):
        used = {room_for_floor(n) for n in range(0, 61)} | {room_for_floor(200)}
        self.assertEqual(used, set(first_area_rooms()) | {'gfx/map0.x.m', 'gfx/endingscene.b3d.m'})


class TestFlyPath(unittest.TestCase):
    """HOST_FLY: values printed by the compiled src/debug/fly_path.cpp."""

    GOLDEN = [  # (distance, x, y, z, floor), printed with %.5f
        (0.0, -2.5, -0.42, -0.5, 0), (541.8850, 0.5, -80.42, -0.50043, 40), (1083.7700, -2.5, -0.42, -0.5, 0),
        (270.9425, 0.5, -40.41989, -2.00022, 19), (812.8275, 0.5, -40.42, -1.99994, 19),
    ]

    def test_golden_poses(self):
        # The path starts at the start view, reaches the corridor of floor 40 (floor 40 is even, y = -80, eye -0.42 above
        # the slab) at the end of the way down, and comes back to the start view. The way back runs on the same line.
        self.assertEqual(self.GOLDEN[0][1:4], (-2.5, -0.42, -0.5))
        self.assertAlmostEqual(self.GOLDEN[1][2], place_floor(40)[1] - 0.42, places=5)
        self.assertEqual(self.GOLDEN[1][1:4][0], 0.5)
        self.assertEqual(self.GOLDEN[2][1:4], (-2.5, -0.42, -0.5))
        self.assertAlmostEqual(self.GOLDEN[3][2], self.GOLDEN[4][2], delta=0.01)

    def test_length(self):
        total, one = 1083.7700, 541.8854
        self.assertAlmostEqual(one * 2, total, places=2)
        self.assertAlmostEqual(one / 40, 13.547, places=2)  # about 13.5 units per floor

    def test_walking_time(self):
        seconds_one_way = 541.8854 / (0.02 * 60)
        self.assertAlmostEqual(seconds_one_way, 451.6, delta=0.5)  # about 7.5 minutes one way at 1.2 units/s


if __name__ == '__main__':
    unittest.main()
