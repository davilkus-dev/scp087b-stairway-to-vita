"""Host Python port of the Blitz3D scene maths of M3 step 3.3 (src/core/b3d_geom.h, src/engine/scene/scene.cpp,
camera.cpp, brush.cpp). Standard library only.

Every operation rounds to a 32-bit float (ctypes.c_float) in the same order as the C++ source, which is built with
-ffp-contract=off, so the port reproduces the float arithmetic of the game. sinf / cosf / atan2f / sqrtf are the double
precision functions of Python rounded to float: within one ulp of a C library's, which is the accuracy sinf has (the
tests compare with a tolerance, never bit for bit). This is test code: the game is not built for a PC (D-110).
"""

import ctypes
import math


def f(x):
    return ctypes.c_float(x).value


kEpsilon = f(0.000001)
kDegToRad = f(0.0174532925199432957692369076848861)
kRadToDeg = f(1 / kDegToRad)
kColorToFloat = f(f(1.0) / f(255.0))


def sinf(x):
    return f(math.sin(x))


def cosf(x):
    return f(math.cos(x))


def sqrtf(x):
    return f(math.sqrt(x))


def atan2f(y, x):
    return f(math.atan2(y, x))


class Vec3:
    __slots__ = ('x', 'y', 'z')

    def __init__(self, x=0.0, y=0.0, z=0.0):
        self.x, self.y, self.z = f(x), f(y), f(z)

    def t(self):
        return (self.x, self.y, self.z)

    def __neg__(self):
        return Vec3(-self.x, -self.y, -self.z)

    def scale(self, s):
        return Vec3(f(self.x * s), f(self.y * s), f(self.z * s))

    def mul(self, q):  # component-wise
        return Vec3(f(self.x * q.x), f(self.y * q.y), f(self.z * q.z))

    def div(self, q):
        return Vec3(f(self.x / q.x), f(self.y / q.y), f(self.z / q.z))

    def __add__(self, q):
        return Vec3(f(self.x + q.x), f(self.y + q.y), f(self.z + q.z))

    def __sub__(self, q):
        return Vec3(f(self.x - q.x), f(self.y - q.y), f(self.z - q.z))

    def dot(self, q):
        return f(f(f(self.x * q.x) + f(self.y * q.y)) + f(self.z * q.z))

    def cross(self, q):
        return Vec3(f(f(self.y * q.z) - f(self.z * q.y)), f(f(self.z * q.x) - f(self.x * q.z)),
                    f(f(self.x * q.y) - f(self.y * q.x)))

    def length(self):
        return sqrtf(f(f(f(self.x * self.x) + f(self.y * self.y)) + f(self.z * self.z)))

    def normalized(self):
        ln = self.length()
        return Vec3(f(self.x / ln), f(self.y / ln), f(self.z / ln))

    def yaw(self):
        return f(-atan2f(self.x, self.z))

    def pitch(self):
        return f(-atan2f(self.y, sqrtf(f(f(self.x * self.x) + f(self.z * self.z)))))


class Quat:
    __slots__ = ('w', 'v')

    def __init__(self, w=1.0, v=None):
        self.w = f(w)
        self.v = v if v is not None else Vec3()

    def neg(self):
        return Quat(self.w, -self.v)

    def __mul__(self, q):
        if isinstance(q, Vec3):
            return (self * Quat(0, q) * self.neg()).v
        return Quat(f(f(self.w * q.w) - self.v.dot(q.v)), q.v.cross(self.v) + q.v.scale(self.w) + self.v.scale(q.w))

    def length(self):
        v = self.v
        return sqrtf(f(f(f(f(self.w * self.w) + f(v.x * v.x)) + f(v.y * v.y)) + f(v.z * v.z)))

    def normalized(self):
        ln = self.length()
        return Quat(f(self.w / ln), Vec3(f(self.v.x / ln), f(self.v.y / ln), f(self.v.z / ln)))

    def k(self):
        w, v = self.w, self.v
        xz, wy = f(v.x * v.z), f(w * v.y)
        yz, wx = f(v.y * v.z), f(w * v.x)
        xx, yy = f(v.x * v.x), f(v.y * v.y)
        return Vec3(f(2 * f(xz - wy)), f(2 * f(yz + wx)), f(1 - f(2 * f(xx + yy))))


class Matrix:
    __slots__ = ('i', 'j', 'k')

    def __init__(self, i=None, j=None, k=None):
        self.i = i if i is not None else Vec3(1, 0, 0)
        self.j = j if j is not None else Vec3(0, 1, 0)
        self.k = k if k is not None else Vec3(0, 0, 1)

    @staticmethod
    def from_quat(q):
        v, w = q.v, q.w
        xx, yy, zz = f(v.x * v.x), f(v.y * v.y), f(v.z * v.z)
        xy, xz, yz = f(v.x * v.y), f(v.x * v.z), f(v.y * v.z)
        wx, wy, wz = f(w * v.x), f(w * v.y), f(w * v.z)
        return Matrix(
            Vec3(f(1 - f(2 * f(yy + zz))), f(2 * f(xy - wz)), f(2 * f(xz + wy))),
            Vec3(f(2 * f(xy + wz)), f(1 - f(2 * f(xx + zz))), f(2 * f(yz - wx))),
            Vec3(f(2 * f(xz - wy)), f(2 * f(yz + wx)), f(1 - f(2 * f(xx + yy)))))

    def determinant(self):
        i, j, k = self.i, self.j, self.k
        a = f(i.x * f(f(j.y * k.z) - f(j.z * k.y)))
        b = f(i.y * f(f(j.x * k.z) - f(j.z * k.x)))
        c = f(i.z * f(f(j.x * k.y) - f(j.y * k.x)))
        return f(f(a - b) + c)

    def inverse(self):
        i, j, k = self.i, self.j, self.k
        t = f(f(1.0) / self.determinant())

        def m2(a, b, c, d):
            return f(f(a * b) - f(c * d))
        return Matrix(
            Vec3(f(t * m2(j.y, k.z, j.z, k.y)), f(-t * m2(i.y, k.z, i.z, k.y)), f(t * m2(i.y, j.z, i.z, j.y))),
            Vec3(f(-t * m2(j.x, k.z, j.z, k.x)), f(t * m2(i.x, k.z, i.z, k.x)), f(-t * m2(i.x, j.z, i.z, j.x))),
            Vec3(f(t * m2(j.x, k.y, j.y, k.x)), f(-t * m2(i.x, k.y, i.y, k.x)), f(t * m2(i.x, j.y, i.y, j.x))))

    def apply(self, q):  # Matrix * Vec3
        i, j, k = self.i, self.j, self.k

        def row(a, b, c):
            return f(f(f(a * q.x) + f(b * q.y)) + f(c * q.z))
        return Vec3(row(i.x, j.x, k.x), row(i.y, j.y, k.y), row(i.z, j.z, k.z))

    def mul(self, q):  # Matrix * Matrix
        return Matrix(self.apply(q.i), self.apply(q.j), self.apply(q.k))

    def orthogonalize(self):
        self.k = self.k.normalized()
        self.i = self.j.cross(self.k).normalized()
        self.j = self.k.cross(self.i)


class Transform:
    __slots__ = ('m', 'v')

    def __init__(self, m=None, v=None):
        self.m = m if m is not None else Matrix()
        self.v = v if v is not None else Vec3()

    def inverse(self):
        m = self.m.inverse()
        return Transform(m, m.apply(-self.v))

    def apply(self, q):
        return self.m.apply(q) + self.v

    def mul(self, q):
        return Transform(self.m.mul(q.m), self.m.apply(q.v) + self.v)


def pitch_quat(p):
    return Quat(cosf(f(p / -2)), Vec3(sinf(f(p / -2)), 0, 0))


def yaw_quat(y):
    return Quat(cosf(f(y / 2)), Vec3(0, sinf(f(y / 2)), 0))


def roll_quat(r):
    return Quat(cosf(f(r / -2)), Vec3(0, 0, sinf(f(r / -2))))


def rotation_quat(p, y, r):
    return yaw_quat(y) * pitch_quat(p) * roll_quat(r)


def quat_pitch(q):
    return q.k().pitch()


def quat_yaw(q):
    return q.k().yaw()


def quat_roll(q):
    m = Matrix.from_quat(q)
    return atan2f(m.i.y, m.j.y)


def matrix_quat(p):
    m = Matrix(p.i, p.j, p.k)
    m.orthogonalize()
    t = f(f(m.i.x + m.j.y) + m.k.z)
    if t > kEpsilon:
        t = f(sqrtf(f(t + 1)) * 2)
        x = f(f(m.k.y - m.j.z) / t)
        y = f(f(m.i.z - m.k.x) / t)
        z = f(f(m.j.x - m.i.y) / t)
        w = f(t / 4)
    elif m.i.x > m.j.y and m.i.x > m.k.z:
        t = f(sqrtf(f(f(f(m.i.x - m.j.y) - m.k.z) + 1)) * 2)
        x = f(t / 4)
        y = f(f(m.j.x + m.i.y) / t)
        z = f(f(m.i.z + m.k.x) / t)
        w = f(f(m.k.y - m.j.z) / t)
    elif m.j.y > m.k.z:
        t = f(sqrtf(f(f(f(m.j.y - m.k.z) - m.i.x) + 1)) * 2)
        x = f(f(m.j.x + m.i.y) / t)
        y = f(t / 4)
        z = f(f(m.k.y + m.j.z) / t)
        w = f(f(m.i.z - m.k.x) / t)
    else:
        t = f(sqrtf(f(f(f(m.k.z - m.j.y) - m.i.x) + 1)) * 2)
        x = f(f(m.i.z + m.k.x) / t)
        y = f(f(m.k.y + m.j.z) / t)
        z = f(t / 4)
        w = f(f(m.j.x - m.i.y) / t)
    return Quat(w, Vec3(x, y, z))


class Entity:
    """The transform part of scene::Scene (no caching: every world transform is computed from the parents)."""

    def __init__(self, parent=None):
        self.parent = parent
        self.pos = Vec3()
        self.scl = Vec3(1, 1, 1)
        self.rot = Quat()

    def local(self):
        m = Matrix.from_quat(self.rot)
        m.i = m.i.scale(self.scl.x)
        m.j = m.j.scale(self.scl.y)
        m.k = m.k.scale(self.scl.z)
        return Transform(m, self.pos)

    def world(self):
        return self.parent.world().mul(self.local()) if self.parent else self.local()

    def world_scale(self):
        return self.parent.world_scale().mul(self.scl) if self.parent else self.scl

    def world_rotation(self):
        return self.parent.world_rotation() * self.rot if self.parent else self.rot

    # --- setters (scene.cpp:285-328)
    def set_local_rotation(self, q):
        self.rot = q.normalized()

    def set_local_tform(self, t):
        self.pos = t.v
        self.scl = Vec3(t.m.i.length(), t.m.j.length(), t.m.k.length())
        self.rot = matrix_quat(t.m)

    def set_world_position(self, v):
        self.pos = self.parent.world().inverse().apply(v) if self.parent else v

    def set_world_scale(self, v):
        self.scl = v.div(self.parent.world_scale()) if self.parent else v

    def set_world_rotation(self, q):
        self.set_local_rotation(self.parent.world_rotation().neg() * q if self.parent else q)

    # --- commands (scene.cpp:330-400)
    def position(self, x, y, z, glob=False):
        if glob:
            self.set_world_position(Vec3(x, y, z))
        else:
            self.pos = Vec3(x, y, z)

    def move(self, x, y, z):
        self.pos = self.pos + self.rot * Vec3(x, y, z)

    def translate(self, x, y, z, glob=False):
        if glob:
            self.set_world_position(self.world().v + Vec3(x, y, z))
        else:
            self.pos = self.pos + Vec3(x, y, z)

    def turn(self, p, y, r, glob=False):
        q = rotation_quat(f(f(p) * kDegToRad), f(f(y) * kDegToRad), f(f(r) * kDegToRad))
        if glob:
            self.set_world_rotation(q * self.world_rotation())
        else:
            self.set_local_rotation(self.rot * q)

    def rotate(self, p, y, r, glob=False):
        q = rotation_quat(f(f(p) * kDegToRad), f(f(y) * kDegToRad), f(f(r) * kDegToRad))
        if glob:
            self.set_world_rotation(q)
        else:
            self.set_local_rotation(q)

    def scale(self, x, y, z, glob=False):
        if glob:
            self.set_world_scale(Vec3(x, y, z))
        else:
            self.scl = Vec3(x, y, z)

    def point(self, target, roll=0.0):
        v = target.world().v - self.world().v
        self.set_world_rotation(rotation_quat(v.pitch(), v.yaw(), f(f(roll) * kDegToRad)))

    def set_parent(self, parent, glob=True):
        if parent is self.parent:
            return
        if glob:
            t = self.world()
            self.parent = parent
            self.set_local_tform(parent.world().inverse().mul(t) if parent else t)
        else:
            self.parent = parent

    def x(self, glob=False):
        return self.world().v.x if glob else self.pos.x

    def y(self, glob=False):
        return self.world().v.y if glob else self.pos.y

    def z(self, glob=False):
        return self.world().v.z if glob else self.pos.z

    def pitch(self, glob=False):
        return f(quat_pitch(self.world_rotation() if glob else self.rot) * kRadToDeg)

    def yaw(self, glob=False):
        return f(quat_yaw(self.world_rotation() if glob else self.rot) * kRadToDeg)

    def roll(self, glob=False):
        return f(quat_roll(self.world_rotation() if glob else self.rot) * kRadToDeg)


# --- camera (camera.cpp:58-67, gxscene.cpp:338-351) and the two frusta of D-117 ------------------------------------

kScreenWidth, kScreenHeight = 960, 544
kLogicWidth, kLogicHeight = 800, 600


def logic_frustum_size(zoom, near):
    ar = f(f(kLogicHeight) / f(kLogicWidth))
    w = f(f(near * 2) / zoom)
    h = f(f(f(near * 2) / zoom) * ar)
    return w, h


def render_frustum_size(zoom, near):
    w, h = logic_frustum_size(zoom, near)
    aspect = f(f(kScreenWidth) / f(kScreenHeight))
    return f(h * aspect), h


def perspective_projection(nr, fr, w, h):
    """The column-major Mat4 of scene::PerspectiveProjection (16 floats)."""
    m = [f(0.0)] * 16
    m[0] = f(f(2 * nr) / w)
    m[5] = f(f(2 * nr) / h)
    m[10] = f(f(fr + nr) / f(fr - nr))
    m[11] = f(1.0)
    m[14] = f(f(f(-2.0 * fr) * nr) / f(fr - nr))
    return m


def project(m, p):
    """Mat4 * (x, y, z, 1) in double precision; returns (clip x, y, z, w)."""
    x, y, z = p
    return tuple(m[0 * 4 + r] * x + m[1 * 4 + r] * y + m[2 * 4 + r] * z + m[3 * 4 + r] for r in range(4))


# --- ambient, fog and clear colour packing (gxscene.cpp:307-310, 353-354; bbblitz3d.cpp:259) ---------------------------


def trunc_to_int(x):
    if not x > -2147483648.0:
        return -2147483648
    if x >= 2147483648.0:
        return 2147483647
    return int(x)  # truncation toward zero


def pack_rgb(r, g, b):
    ur = trunc_to_int(f(r * f(255.0))) & 0xFFFFFFFF
    ug = trunc_to_int(f(g * f(255.0))) & 0xFFFFFFFF
    ub = trunc_to_int(f(b * f(255.0))) & 0xFFFFFFFF
    return ((ur << 16) | (ug << 8) | ub) & 0xFFFFFFFF


def ambient_light(r, g, b):
    """Scene::AmbientLight: values 0..255 as the game passes them."""
    return pack_rgb(f(r * kColorToFloat), f(g * kColorToFloat), f(b * kColorToFloat))
