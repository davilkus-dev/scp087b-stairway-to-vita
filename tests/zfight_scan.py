#!/usr/bin/env python3
"""Z-fighting scan of the game's geometry (post-port item "texture corruption (A2) + z-fighting"): the computation.

A report tool, not a unit test (it converts every mesh of reference/original with the asset tools, like
tests/pick_cost_53.py and tests/los_limit_63.py): `python3 tests/zfight_scan.py [--fast] [--json PATH]`. The unit test
tests/test_zfight_scan.py pins the geometry predicates and the depth model. The findings, ranked, are in
docs/ZFIGHT_SCAN.md. Pure Python (standard library only); host numbers only; nothing here ran on a Vita.

QUESTION. Which triangles of the game can z-fight: two front-facing triangles of the same plane (or nearly) that
overlap on the screen, so that the depth test cannot tell which is in front and the pixel flickers from frame to frame?

DEPTH MODEL (what the depth test can separate)
  * Camera: CameraRange 0.001, 10 (game.bb:474; 20 at game.bb:3997, 30 at game.bb:4210 in the ending). The near plane is
    1 mm, the worst case for depth precision: depth(z) = f / (f - n) * (1 - n / z) is 0.5 at z = 2 n and 0.99 at 10 cm.
  * Vita (port): vitaGL's depth/stencil surface for the framebuffer is `SCE_GXM_DEPTH_STENCIL_FORMAT_DF32M` (32-bit
    FLOAT depth; third_party/vitaGL/source/gxm.c, init_depth_stencil_buffer, line 551; found by reading the build we
    link, D-101 / D-158 item 4). The projection is the standard one (core::PerspectiveLH, glDepthRange 0..1, LEQUAL), so
    stored depth is in [0.5, 1) over the whole visible range, where a float has a spacing of 2^-24: a "32-bit float"
    buffer is NOT better than a 24-bit integer one here. The smallest separation that changes the stored value at eye
    distance z is  step(z) = 2^-24 / (d depth / dz) = 2^-24 * (f - n) * z^2 / (f * n)  = 6.0e-5 * z^2 metres.
  * Original (Blitz3D, D3D7, gxgraphics.cpp:391-401, 520-531): the Z-buffer format is the one whose bit depth equals the
    primary surface's (32 on the PC: D24S8 or D32), else the largest below it (24, 16); a W-buffer only if the device
    can W and the Z-buffer is 16 bit (gxscene.cpp:61). So on a desktop the original most likely has 24-bit integer Z
    with the same n, f: the same step to within a factor of 1. In 16-bit mode (not the usual case) 256 times coarser.
  * A pair is judged by its separation s (metres) along the normal in the overlap, against `units` steps (default 2:
    interpolated depth of two differently triangulated faces differs by one to a few ulp even when the planes are
    equal): it fights from the distance z where units * step(z) >= s (`fight_range`). Fog (CameraFogRange 1, 2.8 black
    in the normal game, game.bb:476) hides everything beyond 2.8 m; white fog and the ending have longer ranges.

PLACEMENT (CreateFloor, game.bb:2042-2054; src/game/floor_placement.cpp)
  Even floor n: y - 2 n. Odd floor: x -> 8 - x, z -> -7 - z (a half turn about (4, y, -3.5)), y - 2 n. Floors are 2 m
  apart and the rooms are 4 m tall (y -4..0), so each room overlaps the next in height: the scan places every room as
  every floor parity, with every other room one, two and three floors away (the same relative frames as the game:
  floor n+k is at dy = -2 k), and the sign cube (game.bb:2100-2117), door and label cubes (game.bb:2272-2287) with them.
  Visible faces: Blitz draws front faces only (clockwise from the front, D3DCULL_CCW; the port: glFrontFace GL_CW,
  glCullFace GL_BACK, scene_renderer.cpp:649). Back-to-back or face-to-face coplanar pairs are never both visible from
  one side, so only SAME-FACING pairs are findings (opposite-facing ones are not scanned).

OUTPUT: clusters of overlapping same-facing triangles per (model, model, placement, plane), with area, separation,
bounding box, the free line of sight in front of them (a proxy for "the player can see it"), and how often the pair
occurs in generated maps (tests/generation_twin.py over several seeds and the three sections).
"""
import argparse
import bisect
import collections
import itertools
import json
import math
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

# ---------------------------------------------------------------------------------------------------------------------
# Depth model

NEAR, FAR = 0.001, 10.0          # game.bb:474
FOG_END = 2.8                    # game.bb:476
FLOAT_MANTISSA_BITS = 24         # DF32M: IEEE float, 23 stored bits + the implicit one


def depth01(z, near=NEAR, far=FAR):
    """Stored depth (0..1, glDepthRange 0..1) of eye distance z for the standard perspective projection."""
    return far / (far - near) * (1.0 - near / z)


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def depth_step(z, bits=None, near=NEAR, far=FAR):
    """Smallest change of eye distance at z that changes the stored depth. bits None: float32 depth (spacing of a
    float at that depth); bits N: N-bit unsigned-normalised integer depth."""
    slope = far * near / ((far - near) * z * z)            # d depth / dz
    if bits:
        spacing = 1.0 / ((1 << bits) - 1)
    else:
        d = depth01(z, near, far)
        spacing = 2.0 ** (math.floor(math.log2(d)) - (FLOAT_MANTISSA_BITS - 1))
    return spacing / slope


def fight_range(separation, units=2.0, bits=None, near=NEAR, far=FAR):
    """The eye distance from which two faces `separation` metres apart (along the view) are no more than `units`
    depth steps apart: 0 for coplanar faces, inf when they stay apart up to the far plane."""
    if separation <= 1e-9:
        return 0.0
    lo, hi = 2 * near, far
    if units * depth_step(hi, bits, near, far) < separation:
        return math.inf
    for _ in range(60):
        mid = 0.5 * (lo + hi)
        if units * depth_step(mid, bits, near, far) >= separation:
            hi = mid
        else:
            lo = mid
    return hi


def same_float_depth(z, separation, near=NEAR, far=FAR):
    """True when float32 depth cannot tell the faces at z and z + separation apart (rounded as the GPU stores them)."""
    return f32(depth01(z, near, far)) == f32(depth01(z + separation, near, far))


# ---------------------------------------------------------------------------------------------------------------------
# Geometry predicates (pure; pinned by tests/test_zfight_scan.py)

def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def tri_normal(a, b, c):
    """(unit FRONT normal, area) of triangle a, b, c; None when degenerate. Blitz front faces are clockwise from the
    front in its left-handed frame; with the plain cross product (b - a) x (c - a) of the stored coordinates that is
    the front normal (checked against CreateCube's table and the floors of the rooms)."""
    cr = cross(sub(b, a), sub(c, a))
    ln = math.sqrt(dot(cr, cr))
    if ln < 1e-12:
        return None
    return (cr[0] / ln, cr[1] / ln, cr[2] / ln), 0.5 * ln


def _signed_area2(poly):
    return 0.5 * sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1]
                     for i in range(len(poly)))


def clip_convex(subject, clip):
    """Sutherland-Hodgman: the part of convex polygon `subject` inside convex polygon `clip` (both counter-clockwise
    lists of (u, v))."""
    out = list(subject)
    n = len(clip)
    for i in range(n):
        if not out:
            break
        a, b = clip[i], clip[(i + 1) % n]
        ex, ey = b[0] - a[0], b[1] - a[1]
        inp, out = out, []
        for j in range(len(inp)):
            p, q = inp[j], inp[(j + 1) % len(inp)]
            sp = ex * (p[1] - a[1]) - ey * (p[0] - a[0])
            sq = ex * (q[1] - a[1]) - ey * (q[0] - a[0])
            if sp >= 0:
                out.append(p)
            if (sp >= 0) != (sq >= 0):
                t = sp / (sp - sq)
                out.append((p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])))
    return out


COPLANAR_EPS = 1e-4     # 0.1 mm: below this two planes are the same plane (vertex data is float32 from a .x file)


def _bary(p, t):
    """Barycentric coordinates of 2-D point p in 2-D triangle t (any winding)."""
    (x0, y0), (x1, y1), (x2, y2) = t
    den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
    if abs(den) < 1e-18:
        return None
    l0 = ((y1 - y2) * (p[0] - x2) + (x2 - x1) * (p[1] - y2)) / den
    l1 = ((y2 - y0) * (p[0] - x2) + (x0 - x2) * (p[1] - y2)) / den
    return l0, l1, 1.0 - l0 - l1


def overlap_info(ta, na, tb, nb, uva=None, uvb=None):
    """Overlap of two near-parallel same-facing triangles (3-D vertex triples, front normals). Returns None when the
    projections do not overlap in area, or when the planes cross inside the overlap (an intersection is a clean line,
    not z-fighting); otherwise {'area', 'smin', 'smax', 'front', 'poly'}: true overlap area, the smallest and largest
    |distance| from the overlap (lifted into A's plane) to B's plane, +1 when A is in front of B (on the side B's
    normal points to) or -1 when behind, and the overlap polygon in 3-D."""
    drop = max(range(3), key=lambda i: abs(na[i]))
    iu, iv = [i for i in range(3) if i != drop]
    pa = [(p[iu], p[iv]) for p in ta]
    pb = [(p[iu], p[iv]) for p in tb]
    ra, rb = list(pa), list(pb)          # the projected triangles in vertex order, for the texture coordinates
    if _signed_area2(pa) < 0:
        pa.reverse()
    if _signed_area2(pb) < 0:
        pb.reverse()
    poly = clip_convex(pa, pb)
    if len(poly) < 3:
        return None
    a2 = abs(_signed_area2(poly))
    if a2 <= 0.0:
        return None
    area = a2 / abs(na[drop])
    da, db = dot(na, ta[0]), dot(nb, tb[0])
    ds, pts = [], []
    for (u, v) in poly:
        w = (da - na[iu] * u - na[iv] * v) / na[drop]
        p = [0.0, 0.0, 0.0]
        p[iu], p[iv], p[drop] = u, v, w
        ds.append(dot(nb, p) - db)
        pts.append(tuple(p))
    lo, hi = min(ds), max(ds)
    if lo < -COPLANAR_EPS and hi > COPLANAR_EPS:
        return None
    mean = sum(ds) / len(ds)
    uvd = None
    if uva is not None and uvb is not None:
        uvd = 0.0
        for q in poly:
            la, lb = _bary(q, ra), _bary(q, rb)
            if la is None or lb is None:
                continue
            ua = [sum(la[k] * uva[k][c] for k in range(3)) for c in range(2)]
            ub = [sum(lb[k] * uvb[k][c] for k in range(3)) for c in range(2)]
            uvd = max(uvd, abs(ua[0] - ub[0]), abs(ua[1] - ub[1]))
    return {'uvd': uvd, 'area': area, 'smin': min(abs(s) for s in ds), 'smax': max(abs(s) for s in ds),
            'front': 1 if mean > 0 else (-1 if mean < 0 else 0), 'poly': pts}


def same_triangle(ta, tb, eps=1e-4):
    """True when both triangles have the same three vertices (any order, within eps): their interpolated depths are
    then equal to the last bit and the later-drawn one wins every pixel, deterministically (LEQUAL)."""
    key = lambda t: sorted(tuple(round(c / eps) for c in p) for p in t)   # noqa: E731
    return key(ta) == key(tb)


def ray_triangle(o, d, a, b, c, tmax):
    """Moeller-Trumbore, both sides; distance along the unit ray, or None."""
    e1, e2 = sub(b, a), sub(c, a)
    p = cross(d, e2)
    det = dot(e1, p)
    if abs(det) < 1e-12:
        return None
    inv = 1.0 / det
    t_ = sub(o, a)
    u = dot(t_, p) * inv
    if u < 0 or u > 1:
        return None
    q = cross(t_, e1)
    v = dot(d, q) * inv
    if v < 0 or u + v > 1:
        return None
    t = dot(e2, q) * inv
    return t if 1e-6 < t < tmax else None


def cube_triangles():
    """CreateCube's 12 triangles in the local box -1..1 (reference/blitz3d/blitz3d/meshutil.cpp:4-33; same tables as
    src/core/blitz_cube.h, written out again): list of (a, b, c) vertex triples, wound as the game's cube."""
    verts = [2, 3, 1, 0, 3, 7, 5, 1, 7, 6, 4, 5, 6, 2, 0, 4, 6, 7, 3, 2, 0, 1, 5, 4]

    def corner(n):
        return tuple((1.0 if (n >> axis) & 1 else -1.0) for axis in range(3))
    tris = []
    for face in range(6):
        v = [corner(verts[face * 4 + j]) for j in range(4)]
        tris.append((v[0], v[1], v[2]))
        tris.append((v[0], v[2], v[3]))
    return tris


# CreateFloor / CreateMap objects, as (centre, half size) of the CreateCube they make (cube is -1..1, ScaleEntity s):
def sign_box(floor):
    """game.bb:2100-2117."""
    if floor % 2 == 0:
        return (-0.24, -floor * 2 - 0.6, -0.5), (0.25, 0.25, 0.25)
    return (7.4 + 0.6 + 0.24, -floor * 2 - 0.6, -7 + 0.5), (0.25, 0.25, 0.25)


DOOR_BOX = ((-3.5, -1.0, -0.5), (0.5, 1.0, 0.5))      # game.bb:2272-2276
LABEL_BOX = ((0.34, -0.7, -1.49), (0.35, 0.35, 0.35))  # game.bb:2281-2285


# Event objects (CreateObject = CreateCube, then ScaleEntity and PositionEntity; game.bb:2121-2125). FloorY of an event
# on player floor p is -1 - (p - 1) * 2 = the middle of the storey of the room on floor p - 1 (game.bb:2893), so a
# position (x, FloorY + dy, z) is (x, -1 + dy, z) in that room's own floor frame. The code picks the branch by the
# parity of p ("parillinen" = p even), and the room of floor p - 1 has the OTHER parity: p even <-> odd room (rotated
# frame, FloorZ -6.75, StartX 7.5, EndX 0.5), p odd <-> even room (FloorZ -0.25, StartX 0.5, EndX 7.5).
def _sx(odd):
    return 7.5 if odd else 0.5


def _ex(odd):
    return 0.5 if odd else 7.5


def _fz(odd):
    return -6.75 if odd else -0.25


# (label, ACT_ code, game.bb line, half size, f(room is odd) -> (x, dy, z), rooms the act is bound to in CreateMap)
EVENT_OBJECTS = [
    ('lock door', 13, 4816, (1, 1, 1), lambda o: (6.0, 0, -0.5), ['gfx/map.x']),
    ('lock wall', 13, 4825, (.5, 1, 1), lambda o: (_sx(o) - .5 if o else _sx(o) + .5, 0, _fz(o)), ['gfx/map.x']),
    ('trap block', 9, 4972, (.5, 1, .5), lambda o: (_ex(o) + .5 if o else _ex(o) - .5, 0, _fz(o)), ['gfx/map.x']),
    ('wait block', 22, 5014, (.5, .5, .1), lambda o: ((_sx(o) - .5, -.5, _fz(o) - 1.6) if o else
                                                      (_sx(o) + .5, -.5, _fz(o) + 1.6)), ['gfx/map11.x']),
    ('elevator wall', 27, 5236, (.5, 1, .5), lambda o: (3.5, 0, -7.5) if o else (4.5, 0, 0.5), ['gfx/elevator.x']),
    ('173_2 door', 30, 4624, (1, 1, 1), lambda o: (0, 0, -9) if o else (8, 0, 2), ['gfx/map22.x']),
    ('173_2 button', 30, 4635, (.1, .1, .1), lambda o: (2.5, .3, -14.9) if o else (5.2, .3, 7.9), ['gfx/map22.x']),
    ('bigstairs door', 31, 3456, (1, 1, 1), lambda o: (0, 1, -19) if o else (8, 0, 2), ['gfx/map16.x']),
    ('bigstairs button', 31, 3467, (.1, .1, .1), lambda o: (-1.95, 1, -11.8) if o else (5.2, .3, 7.9),
     ['gfx/map16.x']),
    ('transition button', 43, 3621, (.1, .1, .1), lambda o: (9.0, .1, -12.9), ['gfx/map_a1_transition.x']),
    ('elevator-start door 1', 45, 2913, (.5, 1, .1), lambda o: (6.3, 0, -7.2), ['gfx/map_elevator.x']),
    ('elevator-start door 2', 45, 2919, (.5, 1, .1), lambda o: (4.3, 0, -7.2), ['gfx/map_elevator.x']),
    ('elevator-end door 1', 45, 2969, (.5, 1, .1), lambda o: (6.3 - 0.4995, 0.1, -7.2), ['gfx/map_elevator_end.x']),
    ('elevator-end door 2', 45, 2975, (.5, 1, .1), lambda o: (4.3 + 0.4995, 0.1, -7.2), ['gfx/map_elevator_end.x']),
    ('trick3 door', 41, 4929, (1, 1, 1), lambda o: (3.001, 0, 1.5), ['gfx/map2_a2.x']),
    ('ending platform 1', 25, 3835, (1, .2, 1), lambda o: (-7.7, -2.0, 12), ['gfx/mapending.x']),
    ('ending platform 2', 25, 3841, (.5, 2.2, .5), lambda o: (7.5, -2.9, 15.5), ['gfx/mapending.x']),
    ('ending button 1', 25, 3847, (.1, .1, .1), lambda o: (12, -2.4, 7.5), ['gfx/mapending.x']),
    ('ending button 2', 25, 3853, (.1, .1, .1), lambda o: (-5.9, -1.0, 10), ['gfx/mapending.x']),
    ('ending button 3', 25, 3859, (.1, .1, .1), lambda o: (-2.8, -2.0, 12.8), ['gfx/mapending.x']),
    ('ending button 4', 25, 3865, (.1, .1, .1), lambda o: (-5.95, -.75, 15.5), ['gfx/mapending.x']),
    ('ending button 5', 25, 3871, (.1, .1, .1), lambda o: (7.5, .3, 2.1), ['gfx/mapending.x']),
    ('ending-2 door', 42, 4104, (.5, 1, .5), lambda o: (.2, -4.0, 17.45), ['gfx/mapending_a2.x']),
    ('ending-2 button 1', 42, 4110, (.1, .1, .1), lambda o: (-1.5, -1.6, 7.9), ['gfx/mapending_a2.x']),
    ('ending-2 button 2', 42, 4116, (.1, .1, .1), lambda o: (1.5, -1.6, 7.9), ['gfx/mapending_a2.x']),
    ('ending-2 wall', 42, 4122, (1, 1, 1), lambda o: (0, -4.0, 9.5), ['gfx/mapending_a2.x']),
]


def _path(start, end, n):
    return [tuple(start[i] + (end[i] - start[i]) * k / n for i in range(3)) for k in range(n + 1)]


def _moved(label, path):
    """(label, f(room is odd) -> [(x, dy, z)]): where the event's later lines take that object."""
    def positions(odd):
        x, dy, z = next(e for e in EVENT_OBJECTS if e[0] == label)[4](odd)
        return path(odd, x, dy, z)
    return (label, positions)


# The positions the events move their cubes to (MoveEntity / PositionEntity; game.bb lines), sampled along the way. A
# cube teleported away (the trick3 door and the ending-2 wall to y 20, the elevator's wall to y 10) is not listed. The
# ACT_DARKNESS walls (5117, 5127) are multiplayer only: solo never sets that act and the port does not make them.
EVENT_MOVES = [
    _moved('lock door', lambda o, x, dy, z: _path((x, dy, z), (x, dy + 0.007 * 247, z), 40)),          # 4843
    _moved('wait block', lambda o, x, dy, z: _path((x, dy, z), (x, dy - 1.5, z), 30)),                 # 5007
    _moved('173_2 door', lambda o, x, dy, z: _path((x, dy, z), (x, dy + 2.2, z), 40)),                 # 4669
    _moved('bigstairs door', lambda o, x, dy, z: [(x, dy + 1.6, z)]),                                  # 3478
    _moved('elevator wall', lambda o, x, dy, z: [(3.7, dy, z) if o else (4.3, dy, z)]),                # 5248, 5254
    _moved('elevator-start door 1', lambda o, x, dy, z: _path((x, dy, z), (x - 0.0185 * 27, dy, z), 27)),   # 2935
    _moved('elevator-start door 2', lambda o, x, dy, z: _path((x, dy, z), (x + 0.0185 * 27, dy, z), 27)),   # 2936
    _moved('elevator-end door 1', lambda o, x, dy, z: _path((x, dy, z), (6.3, dy, z), 56)),            # 2990
    _moved('elevator-end door 2', lambda o, x, dy, z: _path((x, dy, z), (4.3, dy, z), 56)),            # 2991
]


# ---------------------------------------------------------------------------------------------------------------------
# Instances: a model placed as an even or an odd floor, and the pair scan

SCAN_W = 0.05          # report pairs closer than this (m): 5 cm is > 4 steps at z = 10 (step 6 mm)
NORMAL_BIN = 20        # normals are binned at 1/20; neighbouring bins are looked at too (angle tolerance ~3 degrees)
MIN_AREA = 1e-6        # m^2: smaller overlaps are edge noise
PARALLEL_COS = 0.9995  # 1.8 degrees: nearer-parallel pairs only


def place_point(p, odd):
    return (8.0 - p[0], p[1], -7.0 - p[2]) if odd else p


class Inst:
    """A triangle soup placed at floor parity `odd` (y offset 0), with the data the pair scan needs."""

    def __init__(self, name, tris, odd, tri_ids=None, tri_tex=None, tri_uv=None):
        self.name, self.odd = name, odd
        self.tris, self.nrm, self.area, self.ids, self.lo, self.hi, self.d = [], [], [], [], [], [], []
        self.tex = []
        self.uv = []
        self.degenerate = 0
        for k, t in enumerate(tris):
            q = tuple(place_point(p, odd) for p in t)
            r = tri_normal(*q)
            if r is None:
                self.degenerate += 1
                continue
            n, a = r
            self.tris.append(q)
            self.nrm.append(n)
            self.area.append(a)
            self.ids.append(tri_ids[k] if tri_ids else k)
            self.tex.append(tri_tex[k] if tri_tex else name)
            self.uv.append(tri_uv[k] if tri_uv else None)
            self.lo.append(tuple(min(p[i] for p in q) for i in range(3)))
            self.hi.append(tuple(max(p[i] for p in q) for i in range(3)))
            self.d.append(dot(n, q[0]))
        self.bins = collections.defaultdict(list)
        for i, n in enumerate(self.nrm):
            self.bins[tuple(round(c * NORMAL_BIN) for c in n)].append((self.d[i], i))
        for lst in self.bins.values():
            lst.sort()
        self.box_lo = tuple(min((l[i] for l in self.lo), default=0.0) for i in range(3))
        self.box_hi = tuple(max((h[i] for h in self.hi), default=0.0) for i in range(3))


def shifted(tri, dy):
    return tuple((p[0], p[1] + dy, p[2]) for p in tri)


def scan_pair(a, b, dy, same=False, window=SCAN_W):
    """All same-facing near-coplanar overlapping triangle pairs between instance `a` and instance `b` moved by dy in y.
    `same`: a is b (a model against itself: each unordered pair once). Returns the list of overlap records."""
    out = []
    if not a.tris or not b.tris:
        return out
    if (a.box_lo[1] > b.box_hi[1] + dy + window or b.box_lo[1] + dy > a.box_hi[1] + window
            or a.box_lo[0] > b.box_hi[0] + window or b.box_lo[0] > a.box_hi[0] + window
            or a.box_lo[2] > b.box_hi[2] + window or b.box_lo[2] > a.box_hi[2] + window):
        return out
    pre = window + 0.30          # the bins are sorted by d without the shift: slack for n.y * dy of tilted normals
    nb_keys = set(b.bins)
    for ka, lst in a.bins.items():
        keys = [k for k in itertools.product((ka[0] - 1, ka[0], ka[0] + 1), (ka[1] - 1, ka[1], ka[1] + 1),
                                             (ka[2] - 1, ka[2], ka[2] + 1)) if k in nb_keys]
        for (_da, i) in lst:
            na, ta = a.nrm[i], a.tris[i]
            lo_a, hi_a = a.lo[i], a.hi[i]
            for kb in keys:
                blst = b.bins[kb]
                # d of b's triangle in a's frame: nb . (p + dy) = db + nb.y * dy; sorted by db: widen by slack
                centre = a.d[i]
                ref_ny = kb[1] / NORMAL_BIN
                i0 = bisect.bisect_left(blst, (centre - ref_ny * dy - pre,))
                i1 = bisect.bisect_right(blst, (centre - ref_ny * dy + pre, 1 << 30))
                for (_db, j) in blst[i0:i1]:
                    if same and j <= i:
                        continue
                    nb = b.nrm[j]
                    c = dot(na, nb)
                    if c < PARALLEL_COS:
                        continue
                    lo_b, hi_b = b.lo[j], b.hi[j]
                    if (lo_b[0] > hi_a[0] + window or lo_a[0] > hi_b[0] + window or lo_b[2] > hi_a[2] + window
                            or lo_a[2] > hi_b[2] + window or lo_b[1] + dy > hi_a[1] + window
                            or lo_a[1] > hi_b[1] + dy + window):
                        continue
                    tb = shifted(b.tris[j], dy) if dy else b.tris[j]
                    r = overlap_info(ta, na, tb, nb, a.uv[i], b.uv[j])
                    if r is None or r['area'] < MIN_AREA or r['smin'] > window:
                        continue
                    r['ta'], r['tb'] = a.ids[i], b.ids[j]
                    r['xa'], r['xb'] = a.tex[i], b.tex[j]
                    r['ident'] = same_triangle(ta, tb)
                    out.append(r)
    return out


# ---------------------------------------------------------------------------------------------------------------------
# Clusters

class DSU:
    def __init__(self, n):
        self.p = list(range(n))

    def find(self, x):
        while self.p[x] != x:
            self.p[x] = self.p[self.p[x]]
            x = self.p[x]
        return x

    def union(self, x, y):
        self.p[self.find(x)] = self.find(y)


def cluster(records):
    """Group overlap records of one placement into patches: same plane (normal bin, offset within 2 cm) and touching
    overlap polygons. Each cluster: area, smin, smax, box (of the overlap polygons), tri id sets, biggest record."""
    n = len(records)
    for r in records:
        pts = r['poly']
        r['box'] = (tuple(min(p[i] for p in pts) for i in range(3)), tuple(max(p[i] for p in pts) for i in range(3)))
    dsu = DSU(n)
    # plane signature from the polygon itself: normal of the (first three points) is unstable; use the A triangle's.
    for i in range(n):
        for j in range(i + 1, n):
            ri, rj = records[i], records[j]
            if ri['pkey'] != rj['pkey'] or abs(ri['pd'] - rj['pd']) > 0.02:
                continue
            bi, bj = ri['box'], rj['box']
            if all(bi[0][k] <= bj[1][k] + 0.01 and bj[0][k] <= bi[1][k] + 0.01 for k in range(3)):
                dsu.union(i, j)
    groups = collections.defaultdict(list)
    for i in range(n):
        groups[dsu.find(i)].append(records[i])
    out = []
    for g in groups.values():
        big = max(g, key=lambda r: r['area'])
        lo = tuple(min(r['box'][0][k] for r in g) for k in range(3))
        hi = tuple(max(r['box'][1][k] for r in g) for k in range(3))
        out.append({'area': sum(r['area'] for r in g), 'smin': min(r['smin'] for r in g),
                    'smax': max(r['smax'] for r in g), 'box': (lo, hi), 'pairs': len(g),
                    'ta': sorted({r['ta'] for r in g}), 'tb': sorted({r['tb'] for r in g}), 'big': big,
                    'front': collections.Counter(r['front'] for r in g).most_common(1)[0][0],
                    'normal': big['n'], 'ident': all(r['ident'] for r in g),
                    'same_tex': all(r['xa'] == r['xb'] for r in g),
                    'uvd': (None if any(r['uvd'] is None for r in g) else max(r['uvd'] for r in g)),
                    'tex': sorted({(r['xa'], r['xb']) for r in g})[:3]})
    return out


# ---------------------------------------------------------------------------------------------------------------------
# Rooms

def load_meshes():
    """{entry name: {'surfaces': [(tex names, positions, indices)], ...}} for every static mesh, converted by the asset
    tools exactly as tests/pick_cost_53.py dump_rooms does (same calls, nothing written)."""
    from assets import cli, plan, uses
    import mesh_reader
    items, report = plan.build_plan()
    textures = {uses.entry_path(u.file, u.kind, u.flags) for found in report['uses'].values() for u in found
                if u.kind == 'texture'}
    todo = [i for i in items if plan.pack_type(i.path) == 'mesh']
    results = cli._convert_meshes(todo, report, textures, 1, cli._media_files(plan.GAME_DIR))
    meshes = {}
    for it in todo:
        (e,) = results[(it.pack, it.path)]
        m = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), textures)
        if m['load'] != 0 or not m['surfaces']:
            continue
        meshes[it.path] = [{'tex': [t[1] for t in s['textures']], 'fx': s['fx'], 'blend': s['blend'],
                            'pos': [tuple(float(c) for c in p) for p in s['positions']],
                            'uv': [tuple(float(c) for c in p) for p in s['uv0']] if s.get('uv0') else None,
                            'uv1': [tuple(float(c) for c in p) for p in s['uv1']] if s.get('uv1') else None,  # lightmaps
                            'idx': [tuple(int(i) for i in t) for t in s['indices']]} for s in m['surfaces']]
    return meshes


def mesh_triangles(surfaces, with_tex=False):
    tris, ids, tex, uvs = [], [], [], []
    for si, s in enumerate(surfaces):
        for ti, (a, b, c) in enumerate(s['idx']):
            tris.append((s['pos'][a], s['pos'][b], s['pos'][c]))
            ids.append((si, ti))
            tex.append('+'.join(t.rsplit('/', 1)[-1].split('.')[0] for t in s['tex']) or 'none')
            uvs.append(tuple(s['uv'][i] for i in (a, b, c)) if s['uv'] else None)
    return (tris, ids, tex, uvs) if with_tex else (tris, ids)


def box_triangles(centre, half):
    out = []
    for (a, b, c) in cube_triangles():
        out.append(tuple((centre[0] + p[0] * half[0], centre[1] + p[1] * half[1], centre[2] + p[2] * half[2])
                         for p in (a, b, c)))
    return out


def room_names(meshes):
    return sorted(n for n in meshes if n != 'gfx/map/radio.x')


def map_frequencies(seeds):
    """From tests/generation_twin.py: how often each room is on a floor, and each ordered (room n, room n+1) pair
    with the parity of n, over `seeds` seeds and the three sections (game.bb CreateMap: the real choices)."""
    import generation_twin as gt
    rooms = collections.Counter()
    joints = collections.Counter()
    acts = collections.Counter()
    floors = joints_total = 0
    for section in ('upper', 'lower', 'second'):
        for seed in range(1, seeds + 1):
            text = gt.generate(seed, section)
            by = {}
            for line in text.splitlines():
                if line.startswith('act '):
                    _, _i, code, _t = line.split(' ')
                    acts[int(code)] += 1
                elif line.startswith('floor '):
                    _, n, room, _sign = line.split(' ', 3)
                    by[int(n)] = room
            for n, room in by.items():
                rooms[room] += 1
                floors += 1
                if n + 1 in by:
                    joints[(by[n], by[n + 1], n % 2)] += 1
                    joints_total += 1
    map_frequencies.acts = acts
    return rooms, floors, joints, joints_total


# ---------------------------------------------------------------------------------------------------------------------
# The scan

def tag_records(records, inst_a, idmap):
    for r in records:
        i = idmap[r['ta']]
        n = inst_a.nrm[i]
        r['n'] = n
        r['pkey'] = tuple(round(c * 10) for c in n)
        r['pd'] = inst_a.d[i]
    return records


def free_path(clu, a, b, dy, cap=10.0):
    """Longest unobstructed line from just in front of the cluster, over a few directions (the normal and four
    tilted 45 degrees): a proxy for 'something can look at this'. A pocket < 0.25 m deep is treated as hidden."""
    big = clu['big']
    pts = big['poly']
    c = tuple(sum(p[k] for p in pts) / len(pts) for k in range(3))
    n = clu['normal']
    # tangent frame
    t1 = cross(n, (0, 1, 0) if abs(n[1]) < 0.9 else (1, 0, 0))
    l1 = math.sqrt(dot(t1, t1))
    t1 = (t1[0] / l1, t1[1] / l1, t1[2] / l1)
    t2 = cross(n, t1)
    o = tuple(c[k] + n[k] * (clu['smax'] + 0.01) for k in range(3))
    dirs = [n]
    s = math.sqrt(0.5)
    for (ca, cb) in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        dirs.append(tuple(n[k] * s + (ca * t1[k] + cb * t2[k]) * s for k in range(3)))
    # the geometry that can block: both instances
    soups = [(a.tris, 0.0), (b.tris, dy)]
    best = 0.0
    for d in dirs:
        tmax = cap
        end = tuple(o[k] + d[k] * cap for k in range(3))
        lo = tuple(min(o[k], end[k]) for k in range(3))
        hi = tuple(max(o[k], end[k]) for k in range(3))
        for tris, off in soups:
            for q in tris:
                ys = (q[0][1] + off, q[1][1] + off, q[2][1] + off)
                if (max(p[0] for p in q) < lo[0] or min(p[0] for p in q) > hi[0] or max(ys) < lo[1]
                        or min(ys) > hi[1] or max(p[2] for p in q) < lo[2] or min(p[2] for p in q) > hi[2]):
                    continue
                qq = shifted(q, off) if off else q
                t = ray_triangle(o, d, qq[0], qq[1], qq[2], tmax)
                if t is not None:
                    tmax = t
        best = max(best, tmax)
    return best


def canon(c):
    """The cluster's box and normal in the frame of an even top floor (a half turn about (4, y, -3.5) undoes the odd
    parity of A: the whole scene turned is the same scene), so the same place found with A even and A odd merges."""
    lo, hi = c['box']
    n = c['normal']
    if c.get('pa'):
        x0, x1 = 8.0 - hi[0], 8.0 - lo[0]
        z0, z1 = -7.0 - hi[2], -7.0 - lo[2]
        return (x0, lo[1], z0), (x1, hi[1], z1), (-n[0], n[1], -n[2])
    return lo, hi, n


def spot_key(c):
    lo, hi, n = canon(c)
    r = lambda v, f: f(v * 2.0) / 2.0   # noqa: E731
    return (c['kind'], c['k'], c['a'] if c['kind'] in ('self', 'sign', 'door', 'label', 'event') else '*',
            c['b'] if c['kind'] in ('sign', 'door', 'label', 'event') else '*',
            tuple(r(v, math.floor) for v in lo), tuple(r(v, math.ceil) for v in hi), tuple(round(x * 4) / 4 for x in n))


SEP_TABLE_MM = (0.1, 0.2, 0.5, 1, 2, 5, 10, 20, 50)
PER = 100   # floors a weight is counted over: "per 100 floors" (a normal run has about 135)


def classify(spot):
    """CRITICAL / MAJOR / MINOR for a place (docs/ZFIGHT_SCAN.md, "Ranking"): `visible` = something can look at it
    (a free line of at least 0.25 m in front); `onset` = distance from which it fights (24-bit-class depth, 2 steps);
    `per100` = expected number of floors out of 100 that have it."""
    if spot['free'] < 0.25:
        return 'MINOR', 'hidden (no free line of sight in front)'
    if spot['onset'] > FAR:
        return 'MINOR', 'separation above the depth step up to the far plane'
    if spot['onset'] > FOG_END:
        return 'MINOR', f"fights only beyond {FOG_END} m (fogged out in the normal game)"
    if spot['area'] < 0.02:
        return 'MINOR', 'tiny (< 0.02 m2)'
    if spot['ident'] and spot['same_tex'] and spot['smax'] < COPLANAR_EPS:
        return 'MINOR', 'same triangles and same texture: equal depths, the later-drawn wins, nothing to see'
    if spot['same_tex'] and spot['uvd'] is not None and spot['uvd'] < 0.02:
        return 'MINOR', 'same texture and same texture coordinates: a flicker would show the same picture'
    if spot['onset'] <= 1.0 and spot['area'] >= 0.25 and spot['per100'] >= 1.0:
        return 'CRITICAL', 'large, fights at once, on 1 floor in 100 or more'
    if spot['per100'] >= 0.1 or spot['kind'] in ('door', 'label', 'event') and spot['per100'] > 0:
        return 'MAJOR', 'visible, fights inside the fog range, 1 floor in 1000 or more'
    return 'MINOR', 'visible but rare (< 1 floor in 1000)'


def run(args):
    t0 = time.time()
    print('converting the meshes ...', flush=True)
    meshes = load_meshes()
    rooms = room_names(meshes)
    print(f'{len(meshes)} static meshes, {len(rooms)} rooms/models  ({time.time() - t0:.1f} s)', flush=True)

    # winding self-check: CreateCube's faces must come out with the table's normals; the landing of
    # map.x (y -2, 8 m2) must face up.
    want = {(0, 0, -1), (1, 0, 0), (0, 0, 1), (-1, 0, 0), (0, 1, 0), (0, -1, 0)}
    got = {tuple(round(c) for c in tri_normal(*t)[0]) for t in cube_triangles()}
    assert got == want, got
    mt, _ = mesh_triangles(meshes['gfx/map.x'])
    floor_up = sum(tri_normal(*t)[1] for t in mt if tri_normal(*t) and tri_normal(*t)[0][1] > 0.99
                   and abs(t[0][1] - -2.0) < 1e-3)
    assert abs(floor_up - 8.0) < 1e-3, floor_up
    print(f'winding check: cube faces match CreateCube; map.x landing floor (y -2) faces up, {floor_up:.1f} m2')

    freq_rooms, floors_n, freq_joints, joints_n = map_frequencies(args.seeds)
    print(f'map frequencies: {floors_n} floors, {joints_n} joints over {args.seeds} seeds x 3 sections', flush=True)

    # instances: each room as even and odd; cubes
    insts = {}
    idmaps = {}
    for name in rooms:
        tris, ids, tex, uvs = mesh_triangles(meshes[name], True)
        for odd in (0, 1):
            ins = Inst(name, tris, odd, ids, tex, uvs)
            insts[(name, odd)] = ins
            idmaps[(name, odd)] = {tid: i for i, tid in enumerate(ins.ids)}
    for odd in (0, 1):
        c, h = sign_box(odd)           # sign of floor 0 (even) / floor 1 (odd), placed at its own floor
        c = (c[0], c[1] + 2.0 * odd, c[2])   # floor-relative y (the scan applies -2 k for the floors below)
        tr = box_triangles(c, h)
        ins = Inst('sign', tr, 0)      # the sign's coordinates are already the placed ones (CreateFloor, game.bb:2113-2117)
        insts[('sign', odd)] = ins
        idmaps[('sign', odd)] = {i: i for i in range(len(ins.ids))}
    for nm, box in (('door', DOOR_BOX), ('label', LABEL_BOX)):
        ins = Inst(nm, box_triangles(*box), 0)
        insts[(nm, 0)] = ins
        idmaps[(nm, 0)] = {i: i for i in range(len(ins.ids))}

    for (lbl, _act, _line, half, fn, _rooms) in EVENT_OBJECTS:
        for odd in (0, 1):
            x, dy, z = fn(odd)
            ins = Inst(lbl, box_triangles((x, -1.0 + dy, z), half), 0)
            insts[(lbl, odd)] = ins
            idmaps[(lbl, odd)] = {i: i for i in range(len(ins.ids))}

    findings = []
    stats = {'pairs': 0, 'degenerate': sum(i.degenerate for i in insts.values())}

    def add(kind, an, bn, pa, pb, k, same, inst=None):
        """Scan instance A (parity pa, at floor f) against B (parity pb) k floors below it (dy = -2 k)."""
        a, b = inst or insts[(an, pa)], insts[(bn, pb)]
        dy = -2.0 * k
        recs = scan_pair(a, b, dy, same=same)
        stats['pairs'] += 1
        if not recs:
            return
        tag_records(recs, a, {tid: i for i, tid in enumerate(a.ids)} if inst else idmaps[(an, pa)])
        for c in cluster(recs):
            c.update(kind=kind, a=an, b=bn, pa=pa, pb=pb, k=k, dy=dy, inst_a=a, inst_b=b)
            c['free'] = free_path(c, a, b, dy)
            findings.append(c)

    run.insts, run.meshes = insts, meshes
    # 1. every model alone (even placement; the odd one is the same picture turned)
    print('scanning each model alone ...', flush=True)
    for name in rooms:
        add('self', name, name, 0, 0, 0, True)

    # 2. room against room at the floor joints: B is k floors below A (k = 1, 2, 3), all parities
    print('scanning rooms against rooms ...', flush=True)
    done = 0
    for an in rooms:
        for bn in rooms:
            for pa in (0, 1):
                for k in (1, 2, 3):
                    pb = (pa + k) % 2
                    add('joint', an, bn, pa, pb, k, False)
            done += 1
        print(f'  {an} done ({done}/{len(rooms)} rows, {time.time() - t0:.0f} s)', flush=True) if done % 10 == 0 else None

    # 3. cubes against rooms: a sign of floor p (parity p) against rooms 0..3 floors around it, the door and label
    #    (floor 0 only, even) against rooms on floors 0..3 around
    print('scanning signs, door and label against rooms ...', flush=True)
    for rn in rooms:
        for p in (0, 1):
            for k in (-3, -2, -1, 0, 1, 2, 3):
                # the room is k floors below the sign's floor: room parity (p + k) % 2; scan the sign as A
                add('sign', 'sign', rn, p, (p + k) % 2, k, False)
        for nm in ('door', 'label'):
            for k in (-3, -2, -1, 0, 1, 2, 3):
                add(nm, nm, rn, 0, (k) % 2, k, False)

    # 4. event objects, where they are made and where they are moved to, against the room of their act (k = 0) and the
    #    plain stairwell one floor above and below it, both parities
    print('scanning event objects against their rooms ...', flush=True)
    moves = dict(EVENT_MOVES)
    for (lbl, act, line, half, fn, rrooms) in EVENT_OBJECTS:
        for odd in (0, 1):
            positions = [fn(odd)] + (moves[lbl](odd) if lbl in moves else [])
            for (x, dy, z) in positions:
                ins = Inst(lbl, box_triangles((x, -1.0 + dy, z), half), 0)
                for rn in rrooms:
                    add('event', lbl, rn, odd, odd, 0, False, ins)
                for k in (-1, 1):
                    add('event', lbl, 'gfx/map.x', odd, (odd + k) % 2, k, False, ins)
    for c in findings:
        if c['kind'] == 'event':
            c['act'] = next(e[1] for e in EVENT_OBJECTS if e[0] == c['a'])
            c['line'] = next(e[2] for e in EVENT_OBJECTS if e[0] == c['a'])
    return findings, stats, freq_rooms, floors_n, freq_joints, joints_n, meshes, rooms, t0


def weight_of(c, freq_rooms, floors_n, freq_joints, joints_n):
    """Probability that this cluster is on screen's floor: room share of the floors (self), ordered joint share
    (joint), or the room's share for the cubes (a sign is on every floor but two: the room's share)."""
    if c['kind'] == 'self':
        return freq_rooms.get(c['a'], 0) / max(1, floors_n)
    if c['kind'] == 'joint':
        # room A on a floor of parity pa with room B k floors below it: k = 1 from the generated joints
        if c['k'] == 1:
            return freq_joints.get((c['a'], c['b'], c['pa']), 0) / max(1, joints_n)
        # two and three floors apart: the rooms of the two floors are drawn independently (approximation)
        return (freq_rooms.get(c['a'], 0) / max(1, floors_n)) * (freq_rooms.get(c['b'], 0) / max(1, floors_n))
    if c['kind'] == 'event':
        # floors that carry the act, per generated floor; the two parities are the two placements of the object (half
        # of the floors each)
        return 0.5 * map_frequencies.acts.get(c['act'], 0) / max(1, floors_n)
    if c['kind'] == 'sign' and c['k'] == 0 and c['b'] in ('gfx/map0.x', 'gfx/map0_a2.x'):
        return 0.0                      # floors 0 and 140 have no sign (game.bb:2056)
    if c['kind'] in ('door', 'label'):
        # CreateMap makes them once, at floor 0 (game.bb:2272-2287): with map0.x there and map.x on floors 1-6 (upper
        # sector, every normal game starts there; game.bb:2557-2559); no other room is ever beside them
        return 1.0 if (c['k'] == 0 and c['b'] == 'gfx/map0.x') or (c['k'] in (1, 2, 3) and c['b'] == 'gfx/map.x') \
            else 0.0
    # a sign is on every floor but two: the room of the floor k below it
    return freq_rooms.get(c['b'], 0) / max(1, floors_n)


def fmt_box(box):
    return '(' + ', '.join(f'{v:.2f}' for v in box[0]) + ')..(' + ', '.join(f'{v:.2f}' for v in box[1]) + ')'


def make_spots(findings, freq_rooms, floors_n, freq_joints, joints_n):
    spots = {}
    for c in findings:
        c['weight'] = weight_of(c, freq_rooms, floors_n, freq_joints, joints_n)
        c['onset'] = fight_range(c['smin'], 2.0)
        key = spot_key(c)
        sp = spots.get(key)
        if sp is None:
            sp = spots[key] = {'kind': c['kind'], 'k': c['k'], 'key': key, 'weight': 0.0, 'pairs': 0, 'area': 0.0,
                               'free': 0.0, 'smin': math.inf, 'smax': 0.0, 'examples': [], 'tris': 0,
                               'box': canon(c)[:2], 'normal': canon(c)[2], 'a': c['a'], 'b': c['b']}
        sp['weight'] += c['weight']
        sp['pairs'] += 1
        sp['area'] = max(sp['area'], c['area'])
        sp['ident'] = sp.get('ident', True) and c['ident']
        sp['same_tex'] = sp.get('same_tex', True) and c['same_tex']
        sp['uvd'] = None if (c['uvd'] is None or sp.get('uvd', 0.0) is None) else max(sp.get('uvd', 0.0), c['uvd'])
        sp.setdefault('tex', [])
        for t in c['tex']:
            if t not in sp['tex'] and len(sp['tex']) < 3:
                sp['tex'].append(t)
        sp['free'] = max(sp['free'], c['free'])
        sp['smin'] = min(sp['smin'], c['smin'])
        sp['smax'] = max(sp['smax'], c['smax'])
        sp['tris'] = max(sp['tris'], len(c['ta']) + len(c['tb']))
        sp['examples'].append((c['weight'], c['a'], c['pa'], c['b'], c['pb'], c['ta'][:4], c['tb'][:4]))
        sp.setdefault('a_models', {}).setdefault(c['a'], 0.0)
        sp['a_models'][c['a']] += c['weight']
        sp.setdefault('b_models', {}).setdefault(c['b'], 0.0)
        sp['b_models'][c['b']] += c['weight']
    out = []
    for sp in spots.values():
        sp['weight'] = min(1.0, sp['weight'])
        sp['per100'] = sp['weight'] * PER
        sp['onset'] = fight_range(sp['smin'], 2.0)
        sp['onset16'] = fight_range(sp['smin'], 2.0, bits=16)
        sp['sev'], sp['why'] = classify(sp)
        sp['examples'].sort(key=lambda e: -e[0])
        out.append(sp)
    order = {'CRITICAL': 0, 'MAJOR': 1, 'MINOR': 2}
    out.sort(key=lambda sp: (order[sp['sev']], -sp['per100'] * min(sp['area'], 4.0), -sp['area']))
    return out


def short(n):
    return n[4:] if n.startswith('gfx/') else n


def report(findings, stats, freq_rooms, floors_n, freq_joints, joints_n, meshes, rooms, t0, top):
    spots = make_spots(findings, freq_rooms, floors_n, freq_joints, joints_n)
    cnt = collections.Counter(sp['sev'] for sp in spots)
    print()
    print(f"RESULT  places: {len(spots)} (CRITICAL {cnt['CRITICAL']}, MAJOR {cnt['MAJOR']}, MINOR {cnt['MINOR']}) from "
          f"{len(findings)} clusters;  pair scans {stats['pairs']}, zero-area triangles skipped "
          f"{stats['degenerate']};  {time.time() - t0:.0f} s")
    print()
    cols = (0.5, 1, 2, 2.8, 5, 10)
    print('DEPTH STEP, mm at eye distance (m)                   ' + ' '.join(f'{z:6g}' for z in cols))
    print('  float32 DF32M, near 0.001 far 10 (the Vita)         ' + ' '.join(f'{depth_step(z) * 1000:6.2f}' for z in cols))
    print('  24-bit integer Z (the original on a 32-bit PC)      ' + ' '.join(f'{depth_step(z, 24) * 1000:6.2f}' for z in cols))
    print('  16-bit integer Z (the original in a 16-bit mode)    ' + ' '.join(f'{depth_step(z, 16) * 1000:6.1f}' for z in cols))
    print()
    print('SEPARATION -> fights from (eye distance, m; "2 steps" rule)    ' + ' '.join(f'{v:7g}' for v in SEP_TABLE_MM) + '  mm')
    for label, bits in (('float32 DF32M (the Vita)', None), ('24-bit integer Z', 24), ('16-bit integer Z', 16)):
        print(f'  {label:56s}' + ' '.join(f"{fight_range(v / 1000.0, 2.0, bits):7.2f}" if fight_range(v / 1000.0, 2.0, bits) < math.inf
                                          else '    never' for v in SEP_TABLE_MM))
    bias = 2.0 * 9.5367431640625e-07           # kSignDepthBias (scene_renderer.cpp:174), clip-z units = NDC
    ulps = (bias / 2.0) / 2.0 ** -24
    print(f'  floor-sign glyph bias (D-138 item 8): {bias:.3g} NDC = {bias / 2.0:.3g} of depth = {ulps:.0f} float steps; as a '
          'separation: ' + ', '.join(f"{(bias / 2.0) / (FAR * NEAR / ((FAR - NEAR) * z * z)) * 1000:.2f} mm at {z} m"
                                     for z in (1, 2.8, 10)))
    print()
    for sev in ('CRITICAL', 'MAJOR', 'MINOR'):
        rows = [sp for sp in spots if sp['sev'] == sev]
        if not rows:
            continue
        print(f'== {sev} ({len(rows)})')
        for sp in rows[:top]:
            lo, hi = sp['box']
            who = {'self': short(sp['a']), 'joint': f"room above x room {sp['k']} floor(s) below ({sp['pairs']} pairs)",
                   'sign': f"sign x {short(sp['b'])} ({sp['k']:+d})", 'door': f"door x {short(sp['b'])} ({sp['k']:+d})",
                   'label': f"label x {short(sp['b'])} ({sp['k']:+d})",
                   'event': f"event object '{sp['a']}' x {short(sp['b'])}"}[sp['kind']]
            print(f"  {sp['kind']:5s} {who}")
            print(f"        area {sp['area']:.3f} m2  sep {sp['smin'] * 1000:.2f}..{sp['smax'] * 1000:.2f} mm  fights from "
                  f"{sp['onset']:.2f} m (16-bit Z: {sp['onset16']:.2f} m)  free line {sp['free']:.2f} m  "
                  f"per 100 floors {sp['per100']:.2f}  normal ({sp['normal'][0]:+.2f}, {sp['normal'][1]:+.2f}, "
                  f"{sp['normal'][2]:+.2f})")
            print(f"        box {fmt_box((lo, hi))}   {sp['why']}")
            uvtxt = 'n/a' if sp['uvd'] is None else f"{sp['uvd']:.3f}"
            print(f"        identical triangles: {'yes' if sp['ident'] else 'no'};  textures: "
                  + ', '.join(f'{a}/{b}' for a, b in sp['tex']) + f";  max UV difference {uvtxt}")
            if sp['kind'] == 'joint':
                am = sorted(sp['a_models'].items(), key=lambda kv: -kv[1])
                bm = sorted(sp['b_models'].items(), key=lambda kv: -kv[1])
                print(f"        upper rooms ({len(am)}): " + ', '.join(short(n) for n, _ in am[:8]) + (' ...' if len(am) > 8 else '')
                      + f";  lower rooms ({len(bm)}): " + ', '.join(short(n) for n, _ in bm[:8]) + (' ...' if len(bm) > 8 else ''))
                e = sp['examples'][0]
                print(f"        e.g. {short(e[1])}[{'odd' if e[2] else 'even'}] over {short(e[3])}[{'odd' if e[4] else 'even'}] "
                      f"({e[0] * 100:.2f}% of joints), tris A {e[5]} B {e[6]}")
    return spots


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--fast', action='store_true', help='3 seeds instead of 25 for the map frequencies')
    ap.add_argument('--seeds', type=int, default=None)
    ap.add_argument('--top', type=int, default=25, help='clusters printed per severity')
    ap.add_argument('--json', help='write every place (ranked) to this file')
    ap.add_argument('--at', nargs=3, type=float, metavar=('X', 'Y', 'Z'),
                    help="list the places within --radius of a point in a floor's own frame (y relative to the floor's "
                         "y = -2 n, so a player on the landing is at about y = -2 + 1.3; x, z as in the world for an "
                         "even floor)")
    ap.add_argument('--odd', action='store_true', help='with --at: the floor is odd (the point is in the world frame '
                                                      'of that floor; it is turned to the even frame first)')
    ap.add_argument('--radius', type=float, default=1.5, help='with --at (m)')
    args = ap.parse_args(argv)
    if args.seeds is None:
        args.seeds = 3 if args.fast else 25
    findings, stats, fr, fn, fj, jn, meshes, rooms, t0 = run(args)
    spots = report(findings, stats, fr, fn, fj, jn, meshes, rooms, t0, args.top)
    if args.at:
        x, y, zc = args.at
        if args.odd:
            x, zc = 8.0 - x, -7.0 - zc
        print(f'\nPLACES within {args.radius} m of ({x:.2f}, {y:.2f}, {zc:.2f}) in the even frame of the upper floor:')
        for sp in spots:
            lo, hi = sp['box']
            d = math.sqrt(sum(max(lo[i] - c, 0.0, c - hi[i]) ** 2 for i, c in enumerate((x, y, zc))))
            if d <= args.radius:
                print(f"  {sp['sev']:8s} {sp['kind']:5s} {short(sp['a']) if sp['kind'] != 'joint' else 'room above'} / "
                      f"{short(sp['b']) if sp['kind'] != 'joint' else 'room ' + str(sp['k']) + ' below'}  box "
                      f"{fmt_box((lo, hi))}  area {sp['area']:.2f}  sep {sp['smin'] * 1000:.1f} mm  {d:.2f} m away")
    if args.json:
        slim = [{k: (list(v) if isinstance(v, tuple) else v) for k, v in sp.items() if k != 'key'} for sp in spots]
        Path(args.json).write_text(json.dumps(slim, indent=1,
                                              default=lambda o: None if o == math.inf else str(o)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
