"""Host Python twin of the floor code of M3 step 3.4 (src/game/floor_placement.cpp, floor_window.h, floor_stack.cpp,
src/engine/scene/view_cull.cpp, src/debug/test_layout.h). Standard library only; test code, the game is not built for
a PC (D-110). Placement values are float32 as in the C++; the culling twin works in double precision with the same rules
(its tests compare the rules and the invariants, not bit patterns).
"""

import math
import re
from pathlib import Path

from b3d_math_port import f, pack_rgb, render_frustum_size

ROOT = Path(__file__).resolve().parents[1]

# --- placement: game.bb:2042-2054 (CreateFloor), 2113-2117 (sign), 827 / 1032 (PlayerFloor) -------------------------

FLOOR_STEP = 2


def is_even_floor(n):  # game.bb:2049: Floor(n / 2.0) = Ceil(n / 2.0)
    half = f(n / 2.0)
    return math.floor(half) == math.ceil(half)


def place_floor(n):
    """(x, y, z, turn_yaw)."""
    y = f(-n * FLOOR_STEP)
    if is_even_floor(n):
        return (0.0, y, 0.0, 0.0)  # game.bb:2050
    return (8.0, y, -7.0, 180.0)  # game.bb:2052-2053


def floor_has_sign(n):  # game.bb:2056
    return not (n == 0 or n == 140)


def place_sign(n):
    y = f(f(-n * FLOOR_STEP) - f(0.6))
    if is_even_floor(n):
        return (f(-0.24), y, f(-0.5))  # game.bb:2114
    return (f(f(f(7.4) + f(0.6)) + f(0.24)), y, f(f(-7.0) + f(0.5)))  # game.bb:2116


def round_half_even(x):
    return int(round(x))  # Python's round() is nearest-even like Blitz's float to int


def player_floor_at_y(collider_y):  # game.bb:827, 1032
    return round_half_even(f(f(f(f(-collider_y) - f(0.3)) / f(2.0)) + f(0.1)))


# --- the floor window (floor_window.h) ----------------------------------------------------------------------------

FLOORS_ABOVE, FLOORS_BELOW, HYSTERESIS = 3, 6, 1


class FloorWindow:
    def __init__(self):
        self.valid = False
        self.lo = self.hi = 0

    def update(self, player, above=FLOORS_ABOVE, below=FLOORS_BELOW):
        want_lo, want_hi = player - above, player + below
        if not self.valid:
            self.lo, self.hi, self.valid = want_lo, want_hi, True
            return
        if self.lo > want_lo:
            self.lo = want_lo
        elif self.lo < want_lo - HYSTERESIS:
            self.lo = want_lo - HYSTERESIS
        if self.hi < want_hi:
            self.hi = want_hi
        elif self.hi > want_hi + HYSTERESIS:
            self.hi = want_hi + HYSTERESIS

    def contains(self, n):
        return self.valid and self.lo <= n <= self.hi


# --- the test layout (parsed from the header so that the two cannot drift) -----------------------------------------


def layout_header():
    return (ROOT / 'src/debug/test_layout.h').read_text(encoding='utf-8')


def first_area_rooms():
    text = layout_header()
    block = text[text.index('kFirstAreaRooms[]'):]
    block = block[:block.index('};')]
    return re.findall(r'"([^"]+)"', block)


LAYOUT_LAST_FLOOR = 60
ENDING_FLOOR = 200


def room_for_floor(n):
    rooms = first_area_rooms()
    if n == 0:
        return 'gfx/map0.x.m'
    if n == ENDING_FLOOR:
        return 'gfx/endingscene.b3d.m'
    if n < 0 or n > LAYOUT_LAST_FLOOR:
        return None
    if n < 7:
        return rooms[0]
    return rooms[(n - 7) % len(rooms)]


# --- the view: frustum and the rules of view_cull.h ---------------------------------------------------------------


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


class Camera:
    """CameraSettings of a Blitz camera (camera.h defaults)."""

    def __init__(self, zoom=1.0, near=0.001, far=10.0, fog_mode=1, fog_near=1.0, fog_far=2.8, fog_color=(0, 0, 0),
                 cls_color=(0, 0, 0), cls_color_buffer=True, cls_depth_buffer=True):
        self.zoom, self.near, self.far = zoom, near, far
        self.fog_mode, self.fog_near, self.fog_far = fog_mode, fog_near, fog_far
        self.fog_color, self.cls_color = fog_color, cls_color  # 0..255
        self.cls_color_buffer, self.cls_depth_buffer = cls_color_buffer, cls_depth_buffer


def _packed(rgb255):
    return pack_rgb(*(f(c / 255.0) for c in rgb255)) & 0xFFFFFF


class Frustum:
    """World-space frustum of a camera at `pos` with `yaw` degrees (pitch 0, roll 0), far plane at `far`."""

    def __init__(self, pos, yaw, near, far, w, h):
        yr = math.radians(yaw)
        fwd = (-math.sin(yr), 0.0, math.cos(yr))  # Blitz: yaw 90 faces -X
        right = (math.cos(yr), 0.0, math.sin(yr))
        up = (0.0, 1.0, 0.0)
        self.pos, self.fwd = pos, fwd

        def corner(dist, sx, sy):
            k = dist / near
            return tuple(pos[i] + fwd[i] * dist + right[i] * (sx * w / 2 * k) + up[i] * (sy * h / 2 * k) for i in range(3))
        self.corners = [corner(near, -1, 1), corner(near, 1, 1), corner(near, 1, -1), corner(near, -1, -1),
                        corner(far, -1, 1), corner(far, 1, 1), corner(far, 1, -1), corner(far, -1, -1)]
        eye = pos
        c = self.corners
        tri = [(eye, c[5], c[4]), (eye, c[4], c[7]), (eye, c[7], c[6]), (eye, c[6], c[5]), (c[1], c[0], c[3]),
               (c[4], c[5], c[6])]
        centre = tuple(sum(p[i] for p in c) / 8 for i in range(3))
        self.planes = []
        for a, b, d in tri:
            n = _cross(_sub(b, a), _sub(d, a))
            length = math.sqrt(_dot(n, n))
            n = (n[0] / length, n[1] / length, n[2] / length)
            dd = -_dot(n, a)
            if _dot(n, centre) + dd < 0:
                n, dd = (-n[0], -n[1], -n[2]), -dd
            self.planes.append((n, dd))
        ys = [p[1] for p in self.corners]
        self.y_min, self.y_max = min(ys), max(ys)

    def sample(self, rng, near_mul=1.0):
        """A random point inside the frustum (between the near and the far plane)."""
        c = self.corners
        t = rng.uniform(0.0, 1.0)
        d = rng.uniform(0.0, 1.0)
        e = rng.uniform(0.0, 1.0)
        depth = rng.uniform(0.0, 1.0)
        # bilinear across the near/far quads, linear in depth between them
        def quad(base):
            tl, tr, br, bl = c[base], c[base + 1], c[base + 2], c[base + 3]
            top = tuple(tl[i] + (tr[i] - tl[i]) * d for i in range(3))
            bot = tuple(bl[i] + (br[i] - bl[i]) * d for i in range(3))
            return tuple(top[i] + (bot[i] - top[i]) * e for i in range(3))
        n, fr = quad(0), quad(4)
        return tuple(n[i] + (fr[i] - n[i]) * depth for i in range(3))

    def sample_ok(self, point):
        """True if the point is inside all six planes."""
        return all(_dot(n, point) + d >= 0 for n, d in self.planes)

    def cull(self, box):
        """True if the box may be visible (frustum.cpp:29-42): false when all corners lie outside one plane."""
        pts = [(x, y, z) for x in (box[0][0], box[1][0]) for y in (box[0][1], box[1][1]) for z in (box[0][2], box[1][2])]
        for n, d in self.planes:
            if all(_dot(n, p) + d < 0 for p in pts):
                return False
        return True


VISIBLE, OUTSIDE_FRUSTUM, BEYOND_FOG = 'visible', 'outside_frustum', 'beyond_fog'
FOG_MARGIN = 0.5


class ViewCull:
    def begin(self, pos, yaw, cam, camera_count=1):
        self.cam = cam
        fog = (cam.fog_mode == 1 and cam.fog_far > cam.fog_near and camera_count == 1 and cam.cls_color_buffer and
               cam.cls_depth_buffer and _packed(cam.fog_color) == _packed(cam.cls_color))
        self.fog_limited_far = cam.far
        if fog:
            limit = cam.fog_far + FOG_MARGIN
            fog = cam.near < limit < cam.far
            if fog:
                self.fog_limited_far = limit
        self.fog_active = fog
        w, h = render_frustum_size(cam.zoom, cam.near)
        self.full = Frustum(pos, yaw, cam.near, cam.far, w, h)
        self.fog = Frustum(pos, yaw, cam.near, self.fog_limited_far, w, h) if fog else self.full

    def uses_fog_limit(self, depth_tested=True, no_fog=False):
        return self.fog_active and depth_tested and not no_fog

    def span_reaches(self, y_low, y_high, fog_limited):
        fr = self.fog if fog_limited else self.full
        return y_high >= fr.y_min and y_low <= fr.y_max

    def test_box(self, box, depth_tested=True, no_fog=False):
        if not self.full.cull(box):
            return OUTSIDE_FRUSTUM
        if self.uses_fog_limit(depth_tested, no_fog) and not self.fog.cull(box):
            return BEYOND_FOG
        return VISIBLE


# --- the floor stack (floor_stack.cpp) -----------------------------------------------------------------------------


def world_box_of_room(n, local=((0.0, -4.0, -7.0), (8.0, 0.0, 0.0))):
    """World AABB of a room box under CreateFloor's placement (the half turn maps x -> 8 - x, z -> -7 - z)."""
    x, y, z, yaw = place_floor(n)
    pts = []
    for cx in (local[0][0], local[1][0]):
        for cy in (local[0][1], local[1][1]):
            for cz in (local[0][2], local[1][2]):
                if yaw == 180.0:
                    px, pz = 8.0 - cx, -7.0 - cz  # about (4, -3.5) as the turn + position do for rooms of 8 x 7
                    px, pz = px, pz
                else:
                    px, pz = cx, cz
                pts.append((px, cy + y, pz))
    lo = tuple(min(p[i] for p in pts) for i in range(3))
    hi = tuple(max(p[i] for p in pts) for i in range(3))
    return (lo, hi)


class FloorStack:
    def __init__(self, numbers, no_fog=()):
        self.floors = [dict(n=n, box=world_box_of_room(n), no_fog=n in no_fog, active=True, culled=False) for n in numbers]
        self.window = FloorWindow()

    def update(self, view, player_floor):
        self.window.update(player_floor)
        s = dict(total=len(self.floors), active=0, window_hidden=0, kept_by_reach=0, span=0, frustum=0, fog=0, drawn=0)
        for fl in self.floors:
            fog_limited = view.uses_fog_limit(True, fl['no_fog'])
            reaches = view.span_reaches(fl['box'][0][1], fl['box'][1][1], fog_limited)
            in_window = self.window.contains(fl['n'])
            fl['active'] = in_window or reaches
            fl['culled'] = False
            if not fl['active']:
                s['window_hidden'] += 1
                continue
            s['active'] += 1
            if not in_window:
                s['kept_by_reach'] += 1
            if not reaches:
                s['span'] += 1
                fl['culled'] = True
                continue
            r = view.test_box(fl['box'], True, fl['no_fog'])
            if r == OUTSIDE_FRUSTUM:
                s['frustum'] += 1
                fl['culled'] = True
            elif r == BEYOND_FOG:
                s['fog'] += 1
                fl['culled'] = True
            else:
                s['drawn'] += 1
        return s
