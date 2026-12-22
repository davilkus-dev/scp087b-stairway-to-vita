"""Host Python twin of the collision code of M4 step 4.1 (src/engine/collision/*, src/core/b3d_geom.h). Standard library
only; test code, the game is not built for a PC (D-110).

It is written from the Blitz3D sources, not from the C++ of the game: reference/blitz3d/blitz3d/collision.cpp ("NEW
VERSION"), meshcollider.cpp, world.cpp (collide 145-282, traceRay 121-139, checkLOS 99-119), geom.h and
reference/blitz3d/bbruntime/bbblitz3d.cpp (bbEntityInView 1009-1023). Every float operation rounds to 32 bits in the same
order as the C source (the game is built with -ffp-contract=off): + - * / and sqrt of float operands computed in double
and rounded once are exactly the IEEE single-precision results, so the twin is bit for bit the C++ on the same operations.

Vectors are tuples (x, y, z); a transform is (i, j, k, v) with i, j, k the matrix rows of geom.h and v the translation.

The one deliberate difference from the Blitz source is the same as in the C++ (DEVIATION D-139): a triangle whose plane
normal is NaN (zero area) is skipped, see ``triangle_collide``.
"""

import ctypes
import math

INF = float('inf')
EPSILON = 0.000001
COLLISION_EPSILON = 0.001
MAX_COLL_TRIS = 16
MAX_HITS = 10
BROAD_MARGIN = 0.05


def f(x):
    return ctypes.c_float(x).value


EPSILON = f(EPSILON)
COLLISION_EPSILON = f(COLLISION_EPSILON)
BROAD_MARGIN = f(BROAD_MARGIN)


def sqrtf(x):
    return f(math.sqrt(x)) if x >= 0 else float('nan')


# --- vectors (geom.h:56-135) ---------------------------------------------------------------------------------------

def vadd(a, b):
    return (f(a[0] + b[0]), f(a[1] + b[1]), f(a[2] + b[2]))


def vsub(a, b):
    return (f(a[0] - b[0]), f(a[1] - b[1]), f(a[2] - b[2]))


def vmul(a, s):
    return (f(a[0] * s), f(a[1] * s), f(a[2] * s))


def vdiv(a, s):
    return (f(a[0] / s) if s else _div0(a[0]), f(a[1] / s) if s else _div0(a[1]), f(a[2] / s) if s else _div0(a[2]))


def _div0(x):  # IEEE x / 0
    if x == 0 or x != x:
        return float('nan')
    return math.copysign(INF, x)


def vneg(a):
    return (-a[0], -a[1], -a[2])


def dot(a, b):
    return f(f(f(a[0] * b[0]) + f(a[1] * b[1])) + f(a[2] * b[2]))


def cross(a, b):
    return (f(f(a[1] * b[2]) - f(a[2] * b[1])), f(f(a[2] * b[0]) - f(a[0] * b[2])), f(f(a[0] * b[1]) - f(a[1] * b[0])))


def length(a):
    return sqrtf(dot(a, a))


def normalized(a):
    n = length(a)
    return vdiv(a, n)


def distance(a, b):
    d = vsub(a, b)
    return sqrtf(dot(d, d))


def fdiv(a, b):  # a / b with IEEE division by zero
    if b == 0:
        if a == 0 or a != a:
            return float('nan')
        return math.copysign(INF, a) * math.copysign(1.0, b)
    return f(a / b)


# --- lines and planes (geom.h:137-200) ------------------------------------------------------------------------------

class Line:
    __slots__ = ('o', 'd')

    def __init__(self, o, d):
        self.o, self.d = o, d

    def at(self, t):  # Line * float
        return vadd(self.o, vmul(self.d, t))

    def nearest(self, q):
        return vadd(self.o, vmul(self.d, fdiv(dot(self.d, vsub(q, self.o)), dot(self.d, self.d))))


class Plane:
    __slots__ = ('n', 'd')

    def __init__(self, n, d):
        self.n, self.d = n, d

    @staticmethod
    def from_point(p, n):  # Plane(point, normal)
        return Plane(n, f(-dot(n, p)))

    @staticmethod
    def from_tri(v0, v1, v2):
        n = normalized(cross(vsub(v1, v0), vsub(v2, v0)))
        return Plane(n, f(-dot(n, v0)))

    def distance(self, q):
        return f(dot(self.n, q) + self.d)

    def t_intersect(self, line):
        return fdiv(f(-self.distance(line.o)), dot(self.n, line.d))

    def intersect_line(self, line):
        return line.at(self.t_intersect(line))

    def intersect_plane(self, q):
        lv = normalized(cross(self.n, q.n))
        return Line(q.intersect_line(Line(self.nearest(vmul(self.n, f(-self.d))), cross(self.n, lv))), lv)

    def nearest(self, q):
        return vsub(q, vmul(self.n, self.distance(q)))


# --- boxes (geom.h:340-420) ----------------------------------------------------------------------------------------

class Box:
    __slots__ = ('a', 'b')

    def __init__(self, a=None, b=None):
        self.a = (INF, INF, INF) if a is None else a
        self.b = (-INF, -INF, -INF) if b is None else b

    @staticmethod
    def from_line(line):
        box = Box(line.o, line.o)
        box.update(vadd(line.o, line.d))
        return box

    def empty(self):
        return self.b[0] < self.a[0] or self.b[1] < self.a[1] or self.b[2] < self.a[2]

    def corner(self, n):
        return ((self.b if n & 1 else self.a)[0], (self.b if n & 2 else self.a)[1], (self.b if n & 4 else self.a)[2])

    def update(self, q):
        self.a = (q[0] if q[0] < self.a[0] else self.a[0], q[1] if q[1] < self.a[1] else self.a[1],
                  q[2] if q[2] < self.a[2] else self.a[2])
        self.b = (q[0] if q[0] > self.b[0] else self.b[0], q[1] if q[1] > self.b[1] else self.b[1],
                  q[2] if q[2] > self.b[2] else self.b[2])

    def overlaps(self, q):
        return (min(self.b[0], q.b[0]) >= max(self.a[0], q.a[0]) and min(self.b[1], q.b[1]) >= max(self.a[1], q.a[1])
                and min(self.b[2], q.b[2]) >= max(self.a[2], q.a[2]))

    def expand(self, n):
        self.a = (f(self.a[0] - n), f(self.a[1] - n), f(self.a[2] - n))
        self.b = (f(self.b[0] + n), f(self.b[1] + n), f(self.b[2] + n))


# --- matrices and transforms (geom.h:262-340, 425-470) -------------------------------------------------------------

IDENTITY = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (0.0, 0.0, 0.0))


def m_apply(i, j, k, q):  # Matrix * Vector
    return (f(f(f(i[0] * q[0]) + f(j[0] * q[1])) + f(k[0] * q[2])),
            f(f(f(i[1] * q[0]) + f(j[1] * q[1])) + f(k[1] * q[2])),
            f(f(f(i[2] * q[0]) + f(j[2] * q[1])) + f(k[2] * q[2])))


def m_mul(a, b):  # Matrix * Matrix, the rows of the result
    ai, aj, ak = a
    bi, bj, bk = b

    def row(q):
        return (f(f(f(ai[0] * q[0]) + f(aj[0] * q[1])) + f(ak[0] * q[2])),
                f(f(f(ai[1] * q[0]) + f(aj[1] * q[1])) + f(ak[1] * q[2])),
                f(f(f(ai[2] * q[0]) + f(aj[2] * q[1])) + f(ak[2] * q[2])))
    return (row(bi), row(bj), row(bk))


def m_transpose(i, j, k):  # ~Matrix
    return ((i[0], j[0], k[0]), (i[1], j[1], k[1]), (i[2], j[2], k[2]))


def m_inverse(i, j, k):  # -Matrix
    det = f(f(f(i[0] * f(f(j[1] * k[2]) - f(j[2] * k[1]))) - f(i[1] * f(f(j[0] * k[2]) - f(j[2] * k[0]))))
            + f(i[2] * f(f(j[0] * k[1]) - f(j[1] * k[0]))))
    t = fdiv(1.0, det)
    return ((f(t * f(f(j[1] * k[2]) - f(j[2] * k[1]))), f(-t * f(f(i[1] * k[2]) - f(i[2] * k[1]))),
             f(t * f(f(i[1] * j[2]) - f(i[2] * j[1])))),
            (f(-t * f(f(j[0] * k[2]) - f(j[2] * k[0]))), f(t * f(f(i[0] * k[2]) - f(i[2] * k[0]))),
             f(-t * f(f(i[0] * j[2]) - f(i[2] * j[0])))),
            (f(t * f(f(j[0] * k[1]) - f(j[1] * k[0]))), f(-t * f(f(i[0] * k[1]) - f(i[1] * k[0]))),
             f(t * f(f(i[0] * j[1]) - f(i[1] * j[0])))))


def t_apply(t, q):  # Transform * Vector
    return vadd(m_apply(t[0], t[1], t[2], q), t[3])


def t_inverse(t):  # -Transform: m = -m, v = m * -v
    i, j, k = m_inverse(t[0], t[1], t[2])
    return (i, j, k, m_apply(i, j, k, vneg(t[3])))


def t_mul(a, b):  # Transform * Transform
    i, j, k = m_mul((a[0], a[1], a[2]), (b[0], b[1], b[2]))
    return (i, j, k, vadd(m_apply(a[0], a[1], a[2], b[3]), a[3]))


def t_box(t, box):  # Transform * Box
    out = Box(t_apply(t, box.corner(0)), t_apply(t, box.corner(0)))
    for n in range(1, 8):
        out.update(t_apply(t, box.corner(n)))
    return out


def translation(x, y, z):
    return (IDENTITY[0], IDENTITY[1], IDENTITY[2], (f(x), f(y), f(z)))


# --- Collision (collision.cpp "NEW VERSION") --------------------------------------------------------------------------

class Collision:
    __slots__ = ('time', 'normal', 'surface', 'index')

    def __init__(self):
        self.time = 1.0
        self.normal = (0.0, 0.0, 0.0)
        self.surface = -1
        self.index = -1

    def update(self, line, t, n):
        if t > self.time:
            return False
        p = Plane.from_point(line.at(t), n)
        if dot(p.n, line.d) >= 0:
            return False
        if p.distance(line.o) < -COLLISION_EPSILON:
            return False
        self.time = t
        self.normal = n
        return True

    def sphere_collide(self, line, radius, dest, dest_radius):
        radius = f(radius + dest_radius)
        lo = vsub(line.o, dest)
        ld = line.d
        a = dot(ld, ld)
        if not a:
            return False
        b = f(dot(lo, ld) * 2)
        c = f(dot(lo, lo) - f(radius * radius))
        d = f(f(b * b) - f(f(4 * a) * c))
        if d < 0:
            return False
        t1 = fdiv(f(-b + sqrtf(d)), f(2 * a))
        t2 = fdiv(f(-b - sqrtf(d)), f(2 * a))
        t = t1 if t1 < t2 else t2
        if t > self.time:
            return False
        return self.update(line, t, normalized(vadd(lo, vmul(ld, t))))

    def triangle_collide(self, line, radius, v0, v1, v2):
        p = Plane.from_tri(v0, v1, v2)
        # DEVIATION(D-139): `not (x < 0)` instead of `x >= 0`: a NaN normal (zero-area triangle) is skipped.
        if not (dot(p.n, line.d) < 0):
            return False
        p.d = f(p.d - radius)
        t = p.t_intersect(line)
        if t > self.time:
            return False
        p0 = Plane.from_tri(vadd(v0, p.n), v1, v0)
        p1 = Plane.from_tri(vadd(v1, p.n), v2, v1)
        p2 = Plane.from_tri(vadd(v2, p.n), v0, v2)
        i = line.at(t)
        if p0.distance(i) >= 0 and p1.distance(i) >= 0 and p2.distance(i) >= 0:
            return self.update(line, t, p.n)
        if radius <= 0:
            return False
        e0 = self.edge_test(v0, v1, p.n, p0.n, line, radius)
        e1 = self.edge_test(v1, v2, p.n, p1.n, line, radius)
        e2 = self.edge_test(v2, v0, p.n, p2.n, line, radius)
        return e0 or e1 or e2

    def edge_test(self, v0, v1, pn, en, line, radius):
        tm = m_transpose(en, normalized(vsub(v1, v0)), pn)  # ~Matrix(en, (v1-v0).normalized(), pn)
        sv = m_apply(tm[0], tm[1], tm[2], vsub(line.o, v0))
        dv = m_apply(tm[0], tm[1], tm[2], vsub(vadd(line.o, line.d), v0))
        lo, ld = sv, vsub(dv, sv)
        a = f(f(ld[0] * ld[0]) + f(ld[2] * ld[2]))
        if not a:
            return False
        b = f(f(f(lo[0] * ld[0]) + f(lo[2] * ld[2])) * 2)
        c = f(f(f(lo[0] * lo[0]) + f(lo[2] * lo[2])) - f(radius * radius))
        d = f(f(b * b) - f(f(4 * a) * c))
        if d < 0:
            return False
        t1 = fdiv(f(-b + sqrtf(d)), f(2 * a))
        t2 = fdiv(f(-b - sqrtf(d)), f(2 * a))
        t = t1 if t1 < t2 else t2
        if t > self.time:
            return False
        i = vadd(lo, vmul(ld, t))
        p = (0.0, 0.0, 0.0)
        if i[1] > distance(v0, v1):
            return False
        if i[1] >= 0:
            p = (0.0, i[1], 0.0)
        else:
            a = dot(ld, ld)
            if not a:
                return False
            b = f(dot(lo, ld) * 2)
            c = f(dot(lo, lo) - f(radius * radius))
            d = f(f(b * b) - f(f(4 * a) * c))
            if d < 0:
                return False
            t1 = fdiv(f(-b + sqrtf(d)), f(2 * a))
            t2 = fdiv(f(-b - sqrtf(d)), f(2 * a))
            t = t1 if t1 < t2 else t2
            if t > self.time:
                return False
            i = vadd(lo, vmul(ld, t))
        inv = m_transpose(tm[0], tm[1], tm[2])  # ~tm
        n = normalized(m_apply(inv[0], inv[1], inv[2], vsub(i, p)))
        return self.update(line, t, n)


# --- MeshCollider (meshcollider.cpp) ---------------------------------------------------------------------------------

class MeshCollider:
    """surfaces: list of (positions [(x, y, z)...], triangles [(a, b, c)...])."""

    class Node:
        __slots__ = ('box', 'left', 'right', 'tris')

    def __init__(self, surfaces):
        self.verts = []
        self.tris = []  # (v0, v1, v2, surface, index)
        for s, (pos, tri) in enumerate(surfaces):
            base = len(self.verts)
            for j, t in enumerate(tri):
                self.tris.append((t[0] + base, t[1] + base, t[2] + base, s, j))
            self.verts.extend(pos)
        self.centres = []
        for t in self.tris:
            v0, v1, v2 = self.verts[t[0]], self.verts[t[1]], self.verts[t[2]]
            self.centres.append(vdiv(vadd(vadd(v0, v1), v2), 3.0))
        self.tree = self._create_node(list(range(len(self.tris)))) if self.tris else None
        self.vertex_box = Box()
        for v in self.verts:
            self.vertex_box.update(v)

    def _node_box(self, tris):
        box = Box()
        for k in tris:
            for j in range(3):
                box.update(self.verts[self.tris[k][j]])
        return box

    def _create_node(self, tris):
        n = MeshCollider.Node()
        n.left = n.right = None
        n.box = self._node_box(tris)
        if len(tris) <= MAX_COLL_TRIS:
            n.tris = tris
            return n
        n.tris = []
        w, h, d = f(n.box.b[0] - n.box.a[0]), f(n.box.b[1] - n.box.a[1]), f(n.box.b[2] - n.box.a[2])
        longest = w
        if h > longest:
            longest = h
        if d > longest:
            longest = d
        axis = 0
        if longest == h:
            axis = 1
        elif longest == d:
            axis = 2
        order = sorted(tris, key=lambda k: self.centres[k][axis])  # stable, like multimap insertion order
        half = len(order) // 2
        n.left = self._create_node(order[:half])
        n.right = self._create_node(order[half:])
        return n

    def collide(self, line, radius, curr, tform):
        if self.tree is None:
            return False
        box = Box.from_line(line)
        box.expand(radius)
        local = t_box(t_inverse(tform), box)
        return self._collide(local, line, radius, tform, curr, self.tree)

    def _collide(self, line_box, line, radius, tform, curr, node):
        if not line_box.overlaps(node.box):
            return False
        hit = False
        if not node.tris:
            if node.left:
                hit |= self._collide(line_box, line, radius, tform, curr, node.left)
            if node.right:
                hit |= self._collide(line_box, line, radius, tform, curr, node.right)
            return hit
        for k in node.tris:
            t = self.tris[k]
            v0, v1, v2 = self.verts[t[0]], self.verts[t[1]], self.verts[t[2]]
            tb = Box(v0, v0)
            tb.update(v1)
            tb.update(v2)
            if not tb.overlaps(line_box):
                continue
            if not curr.triangle_collide(line, radius, t_apply(tform, v0), t_apply(tform, v1), t_apply(tform, v2)):
                continue
            curr.surface = t[3]
            curr.index = t[4]
            hit = True
        return hit

    def tree_box(self):
        return self.tree.box if self.tree else Box()


# --- World ------------------------------------------------------------------------------------------------------------

SLIDE, SLIDE_XZ = 2, 3
SPHERE, POLYGON = 1, 2


def axis_aligned(t):
    """True if every column of the matrix points along a world axis up to 1e-4 (world.cpp of the game, AxisAligned)."""
    for c in range(3):
        v = t[c]
        ax, ay, az = abs(v[0]), abs(v[1]), abs(v[2])
        big = max(ax, ay, az)
        energy = f(f(ax * ax) + f(ay * ay)) + f(az * az)
        if not (f(big * big) >= f(energy * f(1 - 1e-8))):
            return False
    return True


def broad_accepts(tform, collider, sweep_box):
    """The broad phase of D-139: reject a mesh only if Blitz's root box test would reject it too."""
    tb = collider.tree_box()
    if tb.empty():
        return False
    if not axis_aligned(tform):
        return True
    return sweep_box.overlaps(t_box(tform, tb))


def collide(sv, dv, radii, response, objs, broad=False, stats=None):
    """world.cpp:145-282 for one mover against `objs`, a list of (old transform, MeshCollider) in creation order, with
    one polygon rule. Returns (final position or None when nothing was hit, number of hits, records)."""
    panic = sv
    y_tform = IDENTITY
    radius = radii[0]
    y_scale = inv_y_scale = 1.0
    if radii[0] != radii[1]:
        y_scale = f(radius / radii[1])
        y_tform = (IDENTITY[0], (0.0, y_scale, 0.0), IDENTITY[2], IDENTITY[3])
        inv_y_scale = f(1 / y_scale)
        sv = (sv[0], f(sv[1] * y_scale), sv[2])
        dv = (dv[0], f(dv[1] * y_scale), dv[2])
    n_hit = 0
    planes = [None, None]
    coll_line = Line(sv, vsub(dv, sv))
    direction = coll_line.d
    td = length(coll_line.d)
    td_xz = length((coll_line.d[0], 0.0, coll_line.d[2]))
    hits = 0
    records = []
    while True:
        coll = Collision()
        found = False
        sweep = Box.from_line(coll_line)
        sweep.expand(f(radius + BROAD_MARGIN))
        for tf, collider in objs:
            tform = tf if y_scale == 1 else t_mul(y_tform, tf)
            if broad and not broad_accepts(tform, collider, sweep):
                if stats is not None:
                    stats['rejected'] = stats.get('rejected', 0) + 1
                continue
            if collider.collide(coll_line, radius, coll, tform):
                found = True
        if not found:
            break
        hits += 1
        if hits == MAX_HITS:
            break
        coords = vsub(coll_line.at(coll.time), vmul(coll.normal, radius))
        records.append((coords[0], f(coords[1] * inv_y_scale), coords[2], coll.normal, coll.time))
        coll_plane = Plane.from_point(coll_line.at(coll.time), coll.normal)
        coll_plane.d = f(coll_plane.d - COLLISION_EPSILON)
        coll.time = fdiv(f(-coll_plane.distance(coll_line.o)), dot(coll_plane.n, coll_line.d))
        if coll.time > 0:
            sv = coll_line.at(coll.time)
            td = f(td * f(1 - coll.time))
            td_xz = f(td_xz * f(1 - coll.time))
        nv = coll_plane.nearest(dv)
        if n_hit == 0:
            dv = nv
        elif n_hit == 1:
            if planes[0].distance(nv) >= 0:
                dv = nv
                n_hit = 0
            elif abs(dot(planes[0].n, coll_plane.n)) < f(1 - EPSILON):
                dv = coll_plane.intersect_plane(planes[0]).nearest(dv)
            else:
                hits = MAX_HITS
                break
        elif planes[0].distance(nv) >= 0 and planes[1].distance(nv) >= 0:
            dv = nv
            n_hit = 0
        else:
            dv = sv
            break
        dd = vsub(dv, sv)
        if dot(dd, direction) <= 0:
            dv = sv
            break
        if response == SLIDE:
            d = length(dd)
            if d <= EPSILON:
                dv = sv
                break
            if d > td:
                dd = vmul(dd, f(td / d))
        elif response == SLIDE_XZ:
            d = length((dd[0], 0.0, dd[2]))
            if d <= EPSILON:
                dv = sv
                break
            if d > td_xz:
                dd = vmul(dd, f(td_xz / d))
        coll_line = Line(sv, dd)
        dv = vadd(sv, dd)
        planes[n_hit] = coll_plane
        n_hit += 1
    if hits:
        if hits < MAX_HITS:
            return (dv[0], f(dv[1] * inv_y_scale), dv[2]), hits, records
        return panic, hits, records
    return None, 0, records


def line_pick(objs, origin, direction, radius=0.0):
    """bbLinePick over (transform, collider) with polygon pick mode: (index of the hit object or -1, point, normal, time)."""
    line = Line(origin, direction)
    coll = Collision()
    hit = -1
    for n, (tf, collider) in enumerate(objs):
        if collider.collide(line, radius, coll, tf):
            hit = n
    if hit < 0:
        return -1, None, None, 1.0
    return hit, vsub(line.at(coll.time), vmul(coll.normal, radius)), coll.normal, coll.time


def entity_visible(src, dest, obscurers):
    """world.cpp:99-119: no obscuring (transform, collider) is hit by the segment between the two positions."""
    line = Line(src, vsub(dest, src))
    coll = Collision()
    for tf, collider in obscurers:
        if collider.collide(line, 0.0, coll, tf):
            return False
    return True


def view_frustum(zoom, near, far):
    """The camera-space frustum EntityInView tests, as six planes (frustum.cpp:5-54): the 16:9 picture the player sees, with
    the vertical field of view of the original's 800 x 600 (D-117; DEVIATION(D-182, OB-012): the original tests its 4:3 one)."""
    ar = f(f(3.0) / f(4.0))
    h = f(f(f(near * 2) / zoom) * ar)
    w = f(h * f(960.0 / 544.0))
    v = {}
    v['tl'] = (f(w * -.5), f(h * .5), near)
    v['tr'] = (f(w * .5), f(h * .5), near)
    v['br'] = (f(w * .5), f(h * -.5), near)
    v['bl'] = (f(w * -.5), f(h * -.5), near)
    t = f(far / near)
    far_v = {k: vmul(v[k], t) for k in v}
    eye = (0.0, 0.0, 0.0)
    planes = [Plane.from_tri(eye, far_v['tr'], far_v['tl']), Plane.from_tri(eye, far_v['tl'], far_v['bl']),
              Plane.from_tri(eye, far_v['bl'], far_v['br']), Plane.from_tri(eye, far_v['br'], far_v['tr']),
              Plane.from_tri(v['tr'], v['tl'], v['bl']), Plane.from_tri(far_v['tl'], far_v['tr'], far_v['br'])]
    if planes[4].distance(eye) > 0:
        planes = [Plane((-p.n[0], -p.n[1], -p.n[2]), -p.d) for p in planes]
    return planes


def frustum_cull(planes, points):
    """False if every point is outside one plane (frustum.cpp:29-36)."""
    for p in planes:
        if all(p.distance(q) < 0 for q in points):
            return False
    return True


def entity_in_view(ent_tform, rest_box, cam_tform, zoom=1.0, near=0.001, far=10.0):
    """bbEntityInView for a mesh with a rest box: the eight corners through -camWorld * entWorld against the frustum."""
    t = t_mul(t_inverse(cam_tform), ent_tform)
    pts = [t_apply(t, rest_box.corner(k)) for k in range(8)]
    return frustum_cull(view_frustum(f(zoom), f(near), f(far)), pts)
