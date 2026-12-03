#pragma once

// Blitz3D vector, quaternion, matrix and transform maths, ported from reference/blitz3d/blitz3d/geom.h and
// geom.cpp (M3 step 3.3, D-126: logic exact). Plain C++17, 32-bit floats, the same operation order as the
// original (the build uses -ffp-contract=off, so no fused multiply-add changes a result).
//
// Blitz conventions that differ from textbook maths and are kept on purpose:
//  - Matrix columns i, j, k are the images of the unit x, y, z axes; `m * v` = i * v.x + j * v.y + k * v.z.
//  - Quat::operator* has the cross product the other way round: (w1, v1) * (w2, v2) =
//    (w1 w2 - v1 . v2, v2 x v1 + v2 w1 + v1 w2) (geom.h:197-199). pitchQuat / rollQuat use a negated angle
//    (geom.h:486-496), rotationQuat = yaw * pitch * roll (geom.cpp:8-10).
//  - Pitch, yaw and roll are read back with atan2f / asin through Vector::pitch / yaw (geom.h:108-113).
//
// M4 step 4.1 added what the collision system needs (geom.h:48-129 Line, 130-185 Plane::t_intersect / intersect /
// nearest, 349-407 Box, 421-435 Transform * Line and * Box). Not ported: Quat::slerpTo, Matrix(angle, axis), the
// Matrix::operator~ / cofactor temporaries.

#include <cmath>

namespace core::b3d {

constexpr float kPi = 3.14159265359f;                              // geom.h:13
constexpr float kEpsilon = 0.000001f;                              // geom.h:17
constexpr float kDegToRad = 0.0174532925199432957692369076848861f; // bbblitz3d.cpp:45 (dtor)
constexpr float kRadToDeg = 1 / kDegToRad;                         // bbblitz3d.cpp:46 (rtod)
constexpr float kColorToFloat = 1.0f / 255.0f;                     // bbblitz3d.cpp:42 (ctof)
constexpr float kBlitzInfinity = 10000000.0f;                      // geom.h:18 (INFINITY, a big value, not IEEE inf)

struct Vec3 {
    float x = 0, y = 0, z = 0;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    float &operator[](int n) { return (&x)[n]; }
    float operator[](int n) const { return (&x)[n]; }
    Vec3 operator-() const { return Vec3(-x, -y, -z); }
    Vec3 operator*(float scale) const { return Vec3(x * scale, y * scale, z * scale); }
    Vec3 operator*(const Vec3 &q) const { return Vec3(x * q.x, y * q.y, z * q.z); }
    Vec3 operator/(float scale) const { return Vec3(x / scale, y / scale, z / scale); }
    Vec3 operator/(const Vec3 &q) const { return Vec3(x / q.x, y / q.y, z / q.z); }
    Vec3 operator+(const Vec3 &q) const { return Vec3(x + q.x, y + q.y, z + q.z); }
    Vec3 operator-(const Vec3 &q) const { return Vec3(x - q.x, y - q.y, z - q.z); }
    Vec3 &operator*=(float scale) {
        x *= scale;
        y *= scale;
        z *= scale;
        return *this;
    }
    float dot(const Vec3 &q) const { return x * q.x + y * q.y + z * q.z; }
    Vec3 cross(const Vec3 &q) const { return Vec3(y * q.z - z * q.y, z * q.x - x * q.z, x * q.y - y * q.x); }
    float length() const { return sqrtf(x * x + y * y + z * z); }
    float distance(const Vec3 &q) const {
        float dx = x - q.x, dy = y - q.y, dz = z - q.z;
        return sqrtf(dx * dx + dy * dy + dz * dz);
    }
    Vec3 normalized() const {
        float l = length();
        return Vec3(x / l, y / l, z / l);
    }
    float yaw() const { return -atan2f(x, z); }                      // geom.h:108-110
    float pitch() const { return -atan2f(y, sqrtf(x * x + z * z)); } // geom.h:111-113
};

// geom.h:88-104.
struct Line {
    Vec3 o, d;

    Line() = default;
    Line(const Vec3 &oo, const Vec3 &dd) : o(oo), d(dd) {}
    Vec3 operator*(float q) const { return o + d * q; } // the point at time q
    // The point of the infinite line nearest to q.
    Vec3 nearest(const Vec3 &q) const { return o + d * (d.dot(q - o) / d.dot(d)); }
};

// Axis-aligned box, geom.h:349-407. The default box is empty (a at +kBlitzInfinity, b at -kBlitzInfinity), so the
// first update() makes it a point.
struct Box {
    Vec3 a{kBlitzInfinity, kBlitzInfinity, kBlitzInfinity}, b{-kBlitzInfinity, -kBlitzInfinity, -kBlitzInfinity};

    Box() = default;
    explicit Box(const Vec3 &q) : a(q), b(q) {}
    Box(const Vec3 &aa, const Vec3 &bb) : a(aa), b(bb) {}
    explicit Box(const Line &l) : a(l.o), b(l.o) { update(l.o + l.d); }
    void clear() {
        a = Vec3(kBlitzInfinity, kBlitzInfinity, kBlitzInfinity);
        b = Vec3(-kBlitzInfinity, -kBlitzInfinity, -kBlitzInfinity);
    }
    bool empty() const { return b.x < a.x || b.y < a.y || b.z < a.z; }
    // Corner n has x from b if bit 0 is set, y from b if bit 1, z from b if bit 2 (geom.h:361-363).
    Vec3 corner(int n) const { return Vec3(((n & 1) ? b : a).x, ((n & 2) ? b : a).y, ((n & 4) ? b : a).z); }
    void update(const Vec3 &q) {
        if (q.x < a.x) {
            a.x = q.x;
        }
        if (q.y < a.y) {
            a.y = q.y;
        }
        if (q.z < a.z) {
            a.z = q.z;
        }
        if (q.x > b.x) {
            b.x = q.x;
        }
        if (q.y > b.y) {
            b.y = q.y;
        }
        if (q.z > b.z) {
            b.z = q.z;
        }
    }
    // geom.h:381-386: touching boxes overlap (>=).
    bool overlaps(const Box &q) const {
        return (b.x < q.b.x ? b.x : q.b.x) >= (a.x > q.a.x ? a.x : q.a.x) &&
               (b.y < q.b.y ? b.y : q.b.y) >= (a.y > q.a.y ? a.y : q.a.y) &&
               (b.z < q.b.z ? b.z : q.b.z) >= (a.z > q.a.z ? a.z : q.a.z);
    }
    void expand(float n) {
        a.x -= n;
        a.y -= n;
        a.z -= n;
        b.x += n;
        b.y += n;
        b.z += n;
    }
    float width() const { return b.x - a.x; }
    float height() const { return b.y - a.y; }
    float depth() const { return b.z - a.z; }
};

struct Plane {
    Vec3 n;
    float d = 0;

    Plane() = default;
    Plane(const Vec3 &nn, float dd) : n(nn), d(dd) {}
    // Plane from three points (geom.h:154-156).
    Plane(const Vec3 &v0, const Vec3 &v1, const Vec3 &v2) {
        n = (v1 - v0).cross(v2 - v0).normalized();
        d = -n.dot(v0);
    }
    // Point / normal form (geom.h:150-152).
    Plane(const Vec3 &p, const Vec3 &nn) : n(nn), d(-nn.dot(p)) {}
    Plane operator-() const { return Plane(-n, -d); }
    float distance(const Vec3 &q) const { return n.dot(q) + d; } // geom.h:176-178
    // geom.h:162-164: the time at which the line meets the plane (infinite or NaN when parallel).
    float t_intersect(const Line &q) const { return -distance(q.o) / n.dot(q.d); }
    // geom.h:165-167.
    Vec3 intersect(const Line &q) const { return q * t_intersect(q); }
    // geom.h:168-171: the line where the two planes meet.
    Line intersect(const Plane &q) const {
        const Vec3 lv = n.cross(q.n).normalized();
        return Line(q.intersect(Line(nearest(n * -d), n.cross(lv))), lv);
    }
    // geom.h:172-174: the point of the plane nearest to q.
    Vec3 nearest(const Vec3 &q) const { return q - n * distance(q); }
};

struct Quat {
    float w = 1;
    Vec3 v;

    Quat() = default;
    Quat(float ww, const Vec3 &vv) : w(ww), v(vv) {}
    Quat operator-() const { return Quat(w, -v); }
    Quat operator*(const Quat &q) const { return Quat(w * q.w - v.dot(q.v), q.v.cross(v) + q.v * w + v * q.w); }
    Vec3 operator*(const Vec3 &q) const { return (*this * Quat(0, q) * -*this).v; }
    Quat operator/(float q) const { return Quat(w / q, v / q); }
    float dot(const Quat &q) const { return v.x * q.v.x + v.y * q.v.y + v.z * q.v.z + w * q.w; }
    float length() const { return sqrtf(w * w + v.x * v.x + v.y * v.y + v.z * v.z); }
    Quat normalized() const { return *this / length(); }
    // Rows of the rotation matrix (geom.h:233-250); k() is the forward axis used by pitch and yaw.
    Vec3 i() const {
        float xz = v.x * v.z, wy = w * v.y;
        float xy = v.x * v.y, wz = w * v.z;
        float yy = v.y * v.y, zz = v.z * v.z;
        return Vec3(1 - 2 * (yy + zz), 2 * (xy - wz), 2 * (xz + wy));
    }
    Vec3 j() const {
        float yz = v.y * v.z, wx = w * v.x;
        float xy = v.x * v.y, wz = w * v.z;
        float xx = v.x * v.x, zz = v.z * v.z;
        return Vec3(2 * (xy + wz), 1 - 2 * (xx + zz), 2 * (yz - wx));
    }
    Vec3 k() const {
        float xz = v.x * v.z, wy = w * v.y;
        float yz = v.y * v.z, wx = w * v.x;
        float xx = v.x * v.x, yy = v.y * v.y;
        return Vec3(2 * (xz - wy), 2 * (yz + wx), 1 - 2 * (xx + yy));
    }
};

struct Matrix {
    Vec3 i{1, 0, 0}, j{0, 1, 0}, k{0, 0, 1};

    Matrix() = default;
    Matrix(const Vec3 &ii, const Vec3 &jj, const Vec3 &kk) : i(ii), j(jj), k(kk) {}
    // Matrix from a quaternion (geom.h:264-271).
    explicit Matrix(const Quat &q) {
        float xx = q.v.x * q.v.x, yy = q.v.y * q.v.y, zz = q.v.z * q.v.z;
        float xy = q.v.x * q.v.y, xz = q.v.x * q.v.z, yz = q.v.y * q.v.z;
        float wx = q.w * q.v.x, wy = q.w * q.v.y, wz = q.w * q.v.z;
        i = Vec3(1 - 2 * (yy + zz), 2 * (xy - wz), 2 * (xz + wy));
        j = Vec3(2 * (xy + wz), 1 - 2 * (xx + zz), 2 * (yz - wx));
        k = Vec3(2 * (xz - wy), 2 * (yz + wx), 1 - 2 * (xx + yy));
    }

    Vec3 &operator[](int n) { return (&i)[n]; }
    const Vec3 &operator[](int n) const { return (&i)[n]; }

    // Transpose (operator~, geom.h:286-292).
    Matrix transposed() const {
        Matrix m;
        m.i.x = i.x;
        m.i.y = j.x;
        m.i.z = k.x;
        m.j.x = i.y;
        m.j.y = j.y;
        m.j.z = k.y;
        m.k.x = i.z;
        m.k.y = j.z;
        m.k.z = k.z;
        return m;
    }
    float determinant() const {
        return i.x * (j.y * k.z - j.z * k.y) - i.y * (j.x * k.z - j.z * k.x) + i.z * (j.x * k.y - j.y * k.x);
    }
    // Inverse (operator-, geom.h:296-303).
    Matrix inverse() const {
        Matrix m;
        float t = 1.0f / determinant();
        m.i.x = t * (j.y * k.z - j.z * k.y);
        m.i.y = -t * (i.y * k.z - i.z * k.y);
        m.i.z = t * (i.y * j.z - i.z * j.y);
        m.j.x = -t * (j.x * k.z - j.z * k.x);
        m.j.y = t * (i.x * k.z - i.z * k.x);
        m.j.z = -t * (i.x * j.z - i.z * j.x);
        m.k.x = t * (j.x * k.y - j.y * k.x);
        m.k.y = -t * (i.x * k.y - i.y * k.x);
        m.k.z = t * (i.x * j.y - i.y * j.x);
        return m;
    }
    Vec3 operator*(const Vec3 &q) const {
        return Vec3(i.x * q.x + j.x * q.y + k.x * q.z, i.y * q.x + j.y * q.y + k.y * q.z,
                    i.z * q.x + j.z * q.y + k.z * q.z);
    }
    // Matrix product (geom.h:320-326).
    Matrix operator*(const Matrix &q) const {
        Matrix m;
        m.i.x = i.x * q.i.x + j.x * q.i.y + k.x * q.i.z;
        m.i.y = i.y * q.i.x + j.y * q.i.y + k.y * q.i.z;
        m.i.z = i.z * q.i.x + j.z * q.i.y + k.z * q.i.z;
        m.j.x = i.x * q.j.x + j.x * q.j.y + k.x * q.j.z;
        m.j.y = i.y * q.j.x + j.y * q.j.y + k.y * q.j.z;
        m.j.z = i.z * q.j.x + j.z * q.j.y + k.z * q.j.z;
        m.k.x = i.x * q.k.x + j.x * q.k.y + k.x * q.k.z;
        m.k.y = i.y * q.k.x + j.y * q.k.y + k.y * q.k.z;
        m.k.z = i.z * q.k.x + j.z * q.k.y + k.z * q.k.z;
        return m;
    }
    void orthogonalize() { // geom.h:327-331
        k = k.normalized();
        i = j.cross(k).normalized();
        j = k.cross(i);
    }
};

struct Transform {
    Matrix m;
    Vec3 v;

    Transform() = default;
    explicit Transform(const Matrix &mm) : m(mm) {}
    Transform(const Matrix &mm, const Vec3 &vv) : m(mm), v(vv) {}

    // Inverse (operator-, geom.h:410-414): inverse matrix, then the inverse matrix applied to -v.
    Transform inverse() const {
        Transform t;
        t.m = m.inverse();
        t.v = t.m * -v;
        return t;
    }
    Vec3 operator*(const Vec3 &q) const { return m * q + v; }
    // geom.h:421-424.
    Line operator*(const Line &q) const {
        const Vec3 t = (*this) * q.o;
        return Line(t, (*this) * (q.o + q.d) - t);
    }
    // geom.h:425-428: the box of the eight transformed corners.
    Box operator*(const Box &q) const {
        Box t(*this * q.corner(0));
        for (int k = 1; k < 8; ++k) {
            t.update(*this * q.corner(k));
        }
        return t;
    }
    Transform operator*(const Transform &q) const { return Transform(m * q.m, m * q.v + v); }
};

inline Matrix pitchMatrix(float q) { // geom.h:450-452
    return Matrix(Vec3(1, 0, 0), Vec3(0, cosf(q), sinf(q)), Vec3(0, -sinf(q), cosf(q)));
}
inline Matrix yawMatrix(float q) { // geom.h:454-456
    return Matrix(Vec3(cosf(q), 0, sinf(q)), Vec3(0, 1, 0), Vec3(-sinf(q), 0, cosf(q)));
}
inline Matrix rollMatrix(float q) { // geom.h:458-460
    return Matrix(Vec3(cosf(q), sinf(q), 0), Vec3(-sinf(q), cosf(q), 0), Vec3(0, 0, 1));
}
inline Matrix scaleMatrix(float x, float y, float z) { // geom.h:478-480
    return Matrix(Vec3(x, 0, 0), Vec3(0, y, 0), Vec3(0, 0, z));
}

inline float matrixYaw(const Matrix &m) {
    return m.k.yaw();
} // geom.h:467-469
inline float matrixRoll(const Matrix &m) {
    return atan2f(m.i.y, m.j.y);
} // geom.h:472-474

inline Quat pitchQuat(float p) {
    return Quat(cosf(p / -2), Vec3(sinf(p / -2), 0, 0));
} // geom.h:486-488
inline Quat yawQuat(float y) {
    return Quat(cosf(y / 2), Vec3(0, sinf(y / 2), 0));
} // geom.h:490-492
inline Quat rollQuat(float r) {
    return Quat(cosf(r / -2), Vec3(0, 0, sinf(r / -2)));
} // geom.h:494-496
// geom.cpp:8-10
inline Quat rotationQuat(float p, float y, float r) {
    return yawQuat(y) * pitchQuat(p) * rollQuat(r);
}
inline float quatPitch(const Quat &q) {
    return q.k().pitch();
} // geom.h:512-514
inline float quatYaw(const Quat &q) {
    return q.k().yaw();
} // geom.h:516-518
inline float quatRoll(const Quat &q) {
    return matrixRoll(Matrix(q));
} // geom.h:520-524 (via the matrix)

// geom.h:526-557
inline Quat matrixQuat(const Matrix &p) {
    Matrix m = p;
    m.orthogonalize();
    float t = m.i.x + m.j.y + m.k.z, w, x, y, z;
    if (t > kEpsilon) {
        t = sqrtf(t + 1) * 2;
        x = (m.k.y - m.j.z) / t;
        y = (m.i.z - m.k.x) / t;
        z = (m.j.x - m.i.y) / t;
        w = t / 4;
    } else if (m.i.x > m.j.y && m.i.x > m.k.z) {
        t = sqrtf(m.i.x - m.j.y - m.k.z + 1) * 2;
        x = t / 4;
        y = (m.j.x + m.i.y) / t;
        z = (m.i.z + m.k.x) / t;
        w = (m.k.y - m.j.z) / t;
    } else if (m.j.y > m.k.z) {
        t = sqrtf(m.j.y - m.k.z - m.i.x + 1) * 2;
        x = (m.j.x + m.i.y) / t;
        y = t / 4;
        z = (m.k.y + m.j.z) / t;
        w = (m.i.z - m.k.x) / t;
    } else {
        t = sqrtf(m.k.z - m.j.y - m.i.x + 1) * 2;
        x = (m.i.z + m.k.x) / t;
        y = (m.k.y + m.j.z) / t;
        z = t / 4;
        w = (m.j.x - m.i.y) / t;
    }
    return Quat(w, Vec3(x, y, z));
}

} // namespace core::b3d
