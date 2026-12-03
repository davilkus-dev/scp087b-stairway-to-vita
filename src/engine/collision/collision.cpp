#include "engine/collision/collision.h"

#include <cmath>

namespace collision {

using core::b3d::Line;
using core::b3d::Matrix;
using core::b3d::Plane;
using core::b3d::Vec3;

// collision.cpp:146-156
bool Collision::Update(const Line &line, float t, const Vec3 &n) {
    // collision.cpp:149: `if( t<0 || t>time ) return false;` is commented out: a contact slightly behind the start
    // (a sphere that already overlaps the surface) is still a hit, as long as the test below accepts it.
    if (t > time) {
        return false;
    }
    const Plane p(line * t, n); // point / normal form (geom.h:150-152)
    if (p.n.dot(line.d) >= 0) {
        return false; // moving away from, or along, the surface
    }
    if (p.distance(line.o) < -kCollisionEpsilon) {
        return false; // the start is already more than 1 mm behind the contact plane
    }
    time = t;
    normal = n;
    return true;
}

// collision.cpp:162-180
bool Collision::SphereCollide(const Line &line, float radius, const Vec3 &dest, float destRadius) {
    radius += destRadius;
    const Line l(line.o - dest, line.d);

    const float a = l.d.dot(l.d);
    if (!a) {
        return false;
    }
    const float b = l.o.dot(l.d) * 2;
    const float c = l.o.dot(l.o) - radius * radius;
    const float d = b * b - 4 * a * c;
    if (d < 0) {
        return false;
    }

    const float t1 = (-b + sqrtf(d)) / (2 * a);
    const float t2 = (-b - sqrtf(d)) / (2 * a);

    const float t = t1 < t2 ? t1 : t2;

    if (t > time) {
        return false;
    }

    return Update(line, t, (l * t).normalized());
}

// collision.cpp:187-232. v0, v1 = edge vertices; pn = polygon normal; en = edge normal.
static bool EdgeTest(const Vec3 &v0, const Vec3 &v1, const Vec3 &pn, const Vec3 &en, const Line &line, float radius,
                     Collision *currColl) {
    const Matrix tm = Matrix(en, (v1 - v0).normalized(), pn).transposed(); // ~Matrix( en,(v1-v0).normalized(),pn )
    const Vec3 sv = tm * (line.o - v0), dv = tm * (line.o + line.d - v0);
    const Line l(sv, dv - sv);
    // do cylinder test...
    float a, b, c, d, t1, t2, t;
    a = (l.d.x * l.d.x + l.d.z * l.d.z);
    if (!a) {
        return false; // ray parallel to cylinder
    }
    b = (l.o.x * l.d.x + l.o.z * l.d.z) * 2;
    c = (l.o.x * l.o.x + l.o.z * l.o.z) - radius * radius;
    d = b * b - 4 * a * c;
    if (d < 0) {
        return false; // ray misses cylinder
    }
    t1 = (-b + sqrtf(d)) / (2 * a);
    t2 = (-b - sqrtf(d)) / (2 * a);
    t = t1 < t2 ? t1 : t2;
    if (t > currColl->time) {
        return false; // intersects too far away
    }
    Vec3 i = l * t, p;
    if (i.y > v0.distance(v1)) {
        return false; // intersection above cylinder
    }
    if (i.y >= 0) {
        p.y = i.y;
    } else {
        // below bottom of cylinder...do sphere test...
        a = l.d.dot(l.d);
        if (!a) {
            return false; // ray parallel to sphere
        }
        b = l.o.dot(l.d) * 2;
        c = l.o.dot(l.o) - radius * radius;
        d = b * b - 4 * a * c;
        if (d < 0) {
            return false; // ray misses sphere
        }
        t1 = (-b + sqrtf(d)) / (2 * a);
        t2 = (-b - sqrtf(d)) / (2 * a);
        t = t1 < t2 ? t1 : t2;
        if (t > currColl->time) {
            return false;
        }
        i = l * t;
    }

    return currColl->Update(line, t, (tm.transposed() * (i - p)).normalized()); // (~tm*(i-p)).normalized()
}

// collision.cpp:259-292
bool Collision::TriangleCollide(const Line &line, float radius, const Vec3 &v0, const Vec3 &v1, const Vec3 &v2) {
    // triangle plane
    Plane p(v0, v1, v2);
    // DEVIATION(D-139): `!(x < 0)` instead of `x >= 0`. A zero-area triangle (about 10% of the triangles of the rooms:
    // 3020 of 30046 in the test layout) has no plane: its normal is 0/0 = NaN. With IEEE-754 (this build) `NaN >= 0` is
    // false and the NaN would go on to a "hit" with a NaN time and normal, and a NaN position for the player. The
    // shipped game, which has the same triangles, does not do that; its x87 build is taken to answer `NaN >= 0` with
    // true here (the way MSVC compiles a >= for the x87 flags), so the triangle is skipped. The change is the same for
    // every other value.
    if (!(p.n.dot(line.d) < 0)) {
        return false;
    }

    // move plane out
    p.d -= radius;
    const float t = -p.distance(line.o) / p.n.dot(line.d); // Plane::t_intersect
    if (t > time) {
        return false;
    }

    // edge planes
    const Plane p0(v0 + p.n, v1, v0), p1(v1 + p.n, v2, v1), p2(v2 + p.n, v0, v2);

    // intersects triangle?
    const Vec3 i = line * t;
    if (p0.distance(i) >= 0 && p1.distance(i) >= 0 && p2.distance(i) >= 0) {
        return Update(line, t, p.n);
    }

    if (radius <= 0) {
        return false;
    }

    // `|` and not `||`: all three edges are always tested (collision.cpp:288-291).
    const bool e0 = EdgeTest(v0, v1, p.n, p0.n, line, radius, this);
    const bool e1 = EdgeTest(v1, v2, p.n, p1.n, line, radius, this);
    const bool e2 = EdgeTest(v2, v0, p.n, p2.n, line, radius, this);
    return e0 | e1 | e2;
}

} // namespace collision
