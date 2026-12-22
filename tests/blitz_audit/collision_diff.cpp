// Throwaway host differential test for docs/BLITZ_RUNTIME_AUDIT.md: the UNMODIFIED Blitz3D engine sources (geom.h,
// collision.cpp, meshcollider.cpp, entity.cpp, object.cpp, animator.cpp, animation.cpp, frustum.cpp and the collision
// part of world.cpp, copied by run_collision_audit.py) against the port (src/engine/collision, src/engine/scene,
// src/core/b3d_geom.h). The same random scenes and moves go to both; every number is compared bit for bit.
// Float arithmetic on the host is SSE single precision; the original ran x87 with the precision control at 24 bits
// (bbruntime_dll.cpp:99), which rounds every add, multiply, divide and sqrt to a float: the same results.
#include "std.h"

#include "geom.h"

#include "frustum.h"
#include "meshcollider.h"
#include "object.h"
#include "world_decl.h"

#include "core/b3d_geom.h"
#include "engine/collision/collision.h"
#include "engine/collision/mesh_collider.h"
#include "engine/collision/world.h"
#include "engine/scene/camera.h"
#include "engine/scene/scene.h"
#include "game/collision_types.h"

#include <array>
#include <memory>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

namespace {

using std::uint32_t;
std::mt19937 rng_;
float U(float lo, float hi) { return lo + (hi - lo) * (float)((rng_() >> 8) * (1.0 / 16777216.0)); }
int RI(int lo, int hi) { return lo + (int)(rng_() % (unsigned)(hi - lo + 1)); }
bool Chance(int percent) { return (int)(rng_() % 100) < percent; }

uint32_t Bits(float f) {
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
bool SameF(float a, float b) { return Bits(a) == Bits(b) || (a != a && b != b); }

struct Tally {
    const char *name;
    long checked = 0, bad = 0;
    std::string first;
    void Add(bool same, const std::string &what) {
        ++checked;
        if (!same) {
            ++bad;
            if (first.empty()) first = what;
        }
    }
    void Print() const {
        std::printf("%s %-52s checked=%ld mismatches=%ld%s%s\n", bad ? "DIFF" : "PASS", name, checked, bad,
                    first.empty() ? "" : "  first: ", first.c_str());
    }
};

// ---- geometry generators --------------------------------------------------------------------------------------------
struct Soup {
    std::vector<std::array<float, 3>> pos;
    std::vector<std::array<int, 3>> tri;
};

void Quad(Soup &s, std::array<float, 3> a, std::array<float, 3> b, std::array<float, 3> c, std::array<float, 3> d) {
    const int base = (int)s.pos.size();
    s.pos.push_back(a), s.pos.push_back(b), s.pos.push_back(c), s.pos.push_back(d);
    s.tri.push_back({base, base + 1, base + 2});
    s.tri.push_back({base, base + 2, base + 3});
}

// A room as the game's meshes are built: a floor, a ceiling and four walls (normals inwards), a few steps.
Soup Room(float w, float h, float d, int steps) {
    Soup s;
    Quad(s, {-w, 0, -d}, {-w, 0, d}, {w, 0, d}, {w, 0, -d});             // floor (normal +y)
    Quad(s, {-w, h, -d}, {w, h, -d}, {w, h, d}, {-w, h, d});             // ceiling (normal -y)
    Quad(s, {-w, 0, -d}, {-w, h, -d}, {-w, h, d}, {-w, 0, d});           // wall x = -w (normal +x)
    Quad(s, {w, 0, -d}, {w, 0, d}, {w, h, d}, {w, h, -d});               // wall x = +w (normal -x)
    Quad(s, {-w, 0, -d}, {w, 0, -d}, {w, h, -d}, {-w, h, -d});           // wall z = -d (normal +z)
    Quad(s, {-w, 0, d}, {-w, h, d}, {w, h, d}, {w, 0, d});               // wall z = +d (normal -z)
    for (int k = 0; k < steps; ++k) {                                       // steps along z at x in [-1, 1]
        const float z0 = -d + 1.0f + k * 0.6f, z1 = z0 + 0.6f, y = 0.18f * (k + 1);
        Quad(s, {-1, y, z0}, {-1, y, z1}, {1, y, z1}, {1, y, z0});         // tread (normal +y)
        Quad(s, {-1, y - 0.18f, z0}, {-1, y, z0}, {1, y, z0}, {1, y - 0.18f, z0}); // riser (normal -z)
    }
    return s;
}

Soup RandomSoup(int n, bool degenerate) {
    Soup s;
    for (int k = 0; k < n; ++k) {
        const std::array<float, 3> c = {U(-8, 8), U(-1, 5), U(-8, 8)};
        const float size = Chance(10) ? U(0.01f, 0.3f) : U(0.3f, 5.0f);
        std::array<float, 3> p[3];
        for (auto &v : p) v = {c[0] + U(-size, size), c[1] + U(-size, size), c[2] + U(-size, size)};
        if (degenerate && Chance(15)) {
            const int kind = RI(0, 2);
            if (kind == 0) p[2] = p[0];
            else if (kind == 1) p[1] = p[0];
            else p[2] = {p[0][0] + 2 * (p[1][0] - p[0][0]), p[0][1] + 2 * (p[1][1] - p[0][1]), p[0][2] + 2 * (p[1][2] - p[0][2])};
        }
        const int base = (int)s.pos.size();
        for (auto &v : p) s.pos.push_back(v);
        s.tri.push_back({base, base + 1, base + 2});
    }
    return s;
}

struct Pair {
    Soup soup;
    ::MeshCollider *blitz = nullptr;
    collision::MeshCollider port;
    std::vector<float> flat;
    std::vector<std::uint16_t> idx;
    core::b3d::Box restBox;
    ::Box blitzBox;
    explicit Pair(Soup s) : soup(std::move(s)) {
        vector<::MeshCollider::Vertex> vv;
        vector<::MeshCollider::Triangle> tt;
        for (auto &p : soup.pos) {
            ::MeshCollider::Vertex v;
            v.coords = ::Vector(p[0], p[1], p[2]);
            vv.push_back(v);
            flat.push_back(p[0]), flat.push_back(p[1]), flat.push_back(p[2]);
            restBox.update(core::b3d::Vec3(p[0], p[1], p[2]));
            blitzBox.update(::Vector(p[0], p[1], p[2]));
        }
        int n = 0;
        for (auto &t : soup.tri) {
            ::MeshCollider::Triangle q;
            q.surface = (void *)1;
            q.verts[0] = t[0], q.verts[1] = t[1], q.verts[2] = t[2];
            q.index = n++;
            tt.push_back(q);
            idx.push_back((std::uint16_t)t[0]), idx.push_back((std::uint16_t)t[1]), idx.push_back((std::uint16_t)t[2]);
        }
        blitz = new ::MeshCollider(vv, tt);
        collision::SurfaceSource ss;
        ss.positions = flat.data();
        ss.vertexCount = (uint32_t)soup.pos.size();
        ss.indices = idx.data();
        ss.triangleCount = (uint32_t)soup.tri.size();
        port.Build(&ss, 1);
    }
};

::Vector BV(float x, float y, float z) { return ::Vector(x, y, z); }
core::b3d::Vec3 PV(float x, float y, float z) { return core::b3d::Vec3(x, y, z); }

// ---- 1. the narrow phase ----------------------------------------------------------------------------------------------
void TestNarrow(Tally &tri, Tally &sph, Tally &mesh) {
    for (int i = 0; i < 400000; ++i) {
        const float radius = Chance(15) ? 0.0f : (Chance(50) ? 0.2f : U(0.01f, 1.5f));
        const float o[3] = {U(-3, 3), U(-3, 3), U(-3, 3)};
        const float len = Chance(20) ? 0.0f : U(0.0f, 4.0f);
        float d[3] = {U(-1, 1), U(-1, 1), U(-1, 1)};
        const float dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (float &c : d) c = dl > 0 ? c / dl * len : 0.0f;
        float v[3][3];
        for (auto &p : v) for (float &c : p) c = U(-3, 3);
        ::Collision bc;
        collision::Collision pc;
        if (Chance(30)) { bc.time = pc.time = U(0.0f, 1.0f); }
        const bool br = bc.triangleCollide(::Line(BV(o[0], o[1], o[2]), BV(d[0], d[1], d[2])), radius, BV(v[0][0], v[0][1], v[0][2]),
                                           BV(v[1][0], v[1][1], v[1][2]), BV(v[2][0], v[2][1], v[2][2]));
        const bool pr = pc.TriangleCollide(core::b3d::Line(PV(o[0], o[1], o[2]), PV(d[0], d[1], d[2])), radius, PV(v[0][0], v[0][1], v[0][2]),
                                           PV(v[1][0], v[1][1], v[1][2]), PV(v[2][0], v[2][1], v[2][2]));
        const bool same = br == pr && SameF(bc.time, pc.time) && (!br || (SameF(bc.normal.x, pc.normal.x) && SameF(bc.normal.y, pc.normal.y) && SameF(bc.normal.z, pc.normal.z)));
        char buf[200];
        std::snprintf(buf, sizeof buf, "radius %g len %g: Blitz %d t=%g, port %d t=%g", radius, len, br, bc.time, pr, pc.time);
        tri.Add(same, buf);
    }
    for (int i = 0; i < 400000; ++i) {
        const float radius = U(0.0f, 1.0f), dest_radius = U(0.05f, 1.0f);
        const float o[3] = {U(-3, 3), U(-3, 3), U(-3, 3)}, dst[3] = {U(-3, 3), U(-3, 3), U(-3, 3)};
        const float d[3] = {U(-3, 3), U(-3, 3), U(-3, 3)};
        ::Collision bc;
        collision::Collision pc;
        const bool br = bc.sphereCollide(::Line(BV(o[0], o[1], o[2]), BV(d[0], d[1], d[2])), radius, BV(dst[0], dst[1], dst[2]), dest_radius);
        const bool pr = pc.SphereCollide(core::b3d::Line(PV(o[0], o[1], o[2]), PV(d[0], d[1], d[2])), radius, PV(dst[0], dst[1], dst[2]), dest_radius);
        const bool same = br == pr && SameF(bc.time, pc.time) && (!br || (SameF(bc.normal.x, pc.normal.x) && SameF(bc.normal.y, pc.normal.y) && SameF(bc.normal.z, pc.normal.z)));
        sph.Add(same, "sphere");
    }
    // the mesh collider: random soups (and rooms), random placement, random sweeps
    for (int round = 0; round < 120; ++round) {
        Pair *m = new Pair(Chance(50) ? RandomSoup(RI(1, 300), false) : Room(U(4, 12), U(3, 6), U(4, 12), RI(0, 8)));
        for (int q = 0; q < 1500; ++q) {
            const float yaw = Chance(40) ? 0.0f : (Chance(50) ? 180.0f : U(-180, 180));
            const float pos[3] = {U(-4, 4), U(-3, 3), U(-4, 4)};
            const ::Quat bq = rotationQuat(U(-20, 20) * 0.0f, yaw * 0.0174532925199432957692369076848861f, 0.0f);
            // the same rotation for the port: build it from the same angles
            const core::b3d::Quat pq(bq.w, core::b3d::Vec3(bq.v.x, bq.v.y, bq.v.z));
            ::Transform bt;
            bt.m = ::Matrix(bq);
            bt.v = BV(pos[0], pos[1], pos[2]);
            core::b3d::Transform pt;
            pt.m = core::b3d::Matrix(pq);
            pt.v = PV(pos[0], pos[1], pos[2]);
            const float radius = Chance(20) ? 0.0f : (Chance(60) ? 0.2f : U(0.05f, 1.2f));
            const float o[3] = {U(-6, 6), U(-2, 5), U(-6, 6)};
            const float d[3] = {U(-1.5f, 1.5f), U(-1.5f, 1.5f), U(-1.5f, 1.5f)};
            ::Collision bc;
            collision::Collision pc;
            if (Chance(25)) bc.time = pc.time = U(0.1f, 1.0f);
            const ::Line bl(BV(o[0], o[1], o[2]), BV(d[0], d[1], d[2]));
            const core::b3d::Line pl(PV(o[0], o[1], o[2]), PV(d[0], d[1], d[2]));
            const bool br = m->blitz->collide(bl, radius, &bc, bt);
            collision::QueryStats qs;
            const bool pr = m->port.Collide(pl, radius, pt, pc, qs);
            const bool same = br == pr && SameF(bc.time, pc.time) && (!br || (SameF(bc.normal.x, pc.normal.x) && SameF(bc.normal.y, pc.normal.y) &&
                                                                              SameF(bc.normal.z, pc.normal.z) && (uint32_t)bc.index == pc.index));
            char buf[200];
            std::snprintf(buf, sizeof buf, "round %d: Blitz %d t=%g tri=%u, port %d t=%g tri=%u", round, br, bc.time, (unsigned)bc.index, pr, pc.time, pc.index);
            mesh.Add(same, buf);
        }
        delete m;
    }
}

// ---- 2. whole scenes: UpdateWorld, collision records, LinePick, EntityVisible ------------------------------------------------
struct BMesh : ::Object {
    ::MeshCollider *mc;
    explicit BMesh(::MeshCollider *m) : mc(m) {}
    bool collide(const ::Line &line, float radius, ::Collision *c, const ::Transform &t) override { return mc ? mc->collide(line, radius, c, t) : false; }
};

struct Obj {
    ::Object *b = nullptr;
    scene::EntityId p = scene::kNoEntity;
    int type = 0;
    bool mesh = false;
    Pair *geo = nullptr;
    int id = 0;
};

const float kDtor = 0.0174532925199432957692369076848861f;

struct Both {
    scene::Scene scene;
    collision::World pworld{scene};
    ::World bworld;
    std::vector<Obj> objs;

    ~Both() {
        for (Obj &o : objs) delete o.b; // Entity keeps a global list of orphans: drop this scene's before the next one
    }
    Both() {
        static const struct { int s, d, m, r; } rules[] = {{2, 1, 2, 3}, {3, 1, 2, 2}, {6, 6, 1, 3}, {6, 1, 2, 2}, {3, 2, 1, 3}, {2, 3, 1, 3}, {2, 1, 2, 2}, {4, 1, 2, 2}};
        for (auto &r : rules) {
            bworld.addCollision(r.s, r.d, r.m, r.r);
            pworld.Collisions(r.s, r.d, r.m, r.r);
        }
    }
    Obj &Add(int type, float rx, float ry, Pair *geo, float x, float y, float z, float yaw) {
        Obj o;
        o.type = type;
        o.mesh = geo != nullptr;
        o.geo = geo;
        o.id = (int)objs.size();
        o.b = geo ? new BMesh(geo->blitz) : new ::Object();
        o.p = scene.CreateModel(nullptr);
        o.b->setCollisionType(type);
        scene.EntityType(o.p, type);
        if (rx > 0) {
            o.b->setCollisionRadii(::Vector(rx, ry ? ry : rx, rx));
            scene.EntityRadius(o.p, rx, ry);
        }
        if (geo) {
            o.b->setPickGeometry(2);
            o.b->setObscurer(true);
            scene.EntityPickMode(o.p, 2, true);
            scene::ModelGeometry g;
            g.collider = &geo->port;
            g.restBox = geo->restBox;
            g.hasRestBox = true;
            scene.SetModelGeometry(o.p, g);
        }
        Position(o, x, y, z, true);
        Rotate(o, 0, yaw, 0);
        o.b->reset();
        scene.ResetEntity(o.p);
        objs.push_back(o);
        return objs.back();
    }
    void Position(Obj &o, float x, float y, float z, bool) {
        o.b->setLocalPosition(::Vector(x, y, z));
        scene.PositionEntity(o.p, x, y, z);
    }
    void Translate(Obj &o, float x, float y, float z) {
        o.b->setLocalPosition(o.b->getLocalPosition() + ::Vector(x, y, z));
        scene.TranslateEntity(o.p, x, y, z);
    }
    void Rotate(Obj &o, float pitch, float yaw, float roll) {
        o.b->setLocalRotation(rotationQuat(pitch * kDtor, yaw * kDtor, roll * kDtor));
        scene.RotateEntity(o.p, pitch, yaw, roll);
    }
    void Turn(Obj &o, float pitch, float yaw, float roll) {
        o.b->setLocalRotation(o.b->getLocalRotation() * rotationQuat(pitch * kDtor, yaw * kDtor, roll * kDtor));
        scene.TurnEntity(o.p, pitch, yaw, roll);
    }
    void Reset(Obj &o) {
        o.b->reset();
        scene.ResetEntity(o.p);
    }
    int IndexOfBlitz(const ::Object *b) const {
        for (const Obj &o : objs) if (o.b == b) return o.id;
        return -1;
    }
    int IndexOfPort(scene::EntityId e) const {
        for (const Obj &o : objs) if (o.p == e) return o.id;
        return -1;
    }
};

void TestScenes(Tally &move, Tally &recs, Tally &picks, Tally &los, Tally &inview, bool degenerate, const char *tag) {
    (void)tag;
    for (int scenario = 0; scenario < 150; ++scenario) {
        Both w;
        const int maps = RI(1, 4);
        for (int k = 0; k < maps; ++k) {
            Pair *g = new Pair(Chance(60) ? Room(U(4, 10), U(3, 5), U(4, 10), RI(0, 6)) : RandomSoup(RI(10, 200), degenerate));
            w.Add(1, 0, 0, g, U(-5, 5), U(-2, 2), U(-5, 5), Chance(50) ? 180.0f : (Chance(50) ? 0.0f : U(-180, 180)));
        }
        std::vector<int> movers;
        movers.push_back(w.Add(6, 0.2f, 0.72f, nullptr, U(-3, 3), U(0.8f, 3), U(-3, 3), 0).id);
        for (int k = RI(0, 3); k > 0; --k) movers.push_back(w.Add(2, 0.2f, 0.5f, nullptr, U(-4, 4), U(0.8f, 3), U(-4, 4), 0).id);
        for (int k = RI(0, 2); k > 0; --k) movers.push_back(w.Add(3, 0.2f, 0.72f, nullptr, U(-4, 4), U(0.8f, 3), U(-4, 4), 0).id);
        for (int k = RI(0, 2); k > 0; --k) movers.push_back(w.Add(6, 0.2f, 0.5f, nullptr, U(-4, 4), U(0.8f, 3), U(-4, 4), 0).id);
        movers.push_back(w.Add(4, 0.2f, 0.72f, nullptr, U(-4, 4), U(0.8f, 3), U(-4, 4), 0).id);
        for (int tick = 0; tick < 50; ++tick) {
            for (int id : movers) {
                Obj &o = w.objs[(size_t)id];
                const int what = RI(0, 99);
                if (what < 60) {
                    const float sp = Chance(10) ? 0.6f : 0.12f;
                    w.Translate(o, U(-sp, sp), U(-0.2f, 0.05f), U(-sp, sp));
                } else if (what < 64) {
                    w.Position(o, U(-6, 6), U(0.5f, 4), U(-6, 6), true);
                    if (Chance(50)) w.Reset(o);
                } else if (what < 70) {
                    w.Turn(o, 0, U(-30, 30), 0);
                }
            }
            for (Obj &o : w.objs) {
                if (o.mesh && Chance(6)) w.Translate(o, U(-0.3f, 0.3f), U(-0.2f, 0.2f), U(-0.3f, 0.3f));
                if (o.mesh && Chance(2)) w.Turn(o, 0, U(-5, 5), 0);
            }
            w.bworld.update(1.0f);
            w.pworld.UpdateWorld(1.0f);
            for (const Obj &o : w.objs) {
                const ::Vector bp = o.b->getWorldTform().v;
                const float px = w.scene.EntityX(o.p, true), py = w.scene.EntityY(o.p, true), pz = w.scene.EntityZ(o.p, true);
                char buf[220];
                std::snprintf(buf, sizeof buf, "scenario %d tick %d obj %d type %d: Blitz (%a %a %a), port (%a %a %a)", scenario, tick, o.id, o.type,
                              bp.x, bp.y, bp.z, px, py, pz);
                move.Add(SameF(bp.x, px) && SameF(bp.y, py) && SameF(bp.z, pz), buf);
                const int bc = (int)o.b->getCollisions().size();
                const int pc = w.pworld.CountCollisions(o.p);
                bool same = bc == pc;
                for (int i = 1; same && i <= bc; ++i) {
                    const ::ObjCollision *c = o.b->getCollisions()[(size_t)(i - 1)];
                    same = SameF(c->coords.x, w.pworld.CollisionX(o.p, i)) && SameF(c->coords.y, w.pworld.CollisionY(o.p, i)) &&
                           SameF(c->coords.z, w.pworld.CollisionZ(o.p, i)) && SameF(c->collision.normal.x, w.pworld.CollisionNX(o.p, i)) &&
                           SameF(c->collision.normal.y, w.pworld.CollisionNY(o.p, i)) && SameF(c->collision.normal.z, w.pworld.CollisionNZ(o.p, i)) &&
                           SameF(c->collision.time, w.pworld.CollisionTime(o.p, i)) &&
                           w.IndexOfBlitz(c->with) == w.IndexOfPort(w.pworld.CollisionEntity(o.p, i));
                }
                std::snprintf(buf, sizeof buf, "scenario %d tick %d obj %d: collisions Blitz %d, port %d", scenario, tick, o.id, bc, pc);
                recs.Add(same, buf);
            }
            // picks and line of sight, after the update (the game does them there)
            for (int k = 0; k < 3; ++k) {
                const float x = U(-6, 6), y = U(-2, 5), z = U(-6, 6), dx = U(-8, 8), dy = U(-8, 8), dz = U(-8, 8);
                const float radius = Chance(60) ? 0.0f : U(0.05f, 0.6f);
                ::ObjCollision picked;
                picked.collision.time = 1;
                ::Object *r = w.bworld.traceRay(::Line(BV(x, y, z), BV(dx, dy, dz)), radius, &picked);
                const scene::EntityId pr = w.pworld.LinePick(x, y, z, dx, dy, dz, radius);
                bool same = w.IndexOfBlitz(r) == w.IndexOfPort(pr);
                if (same && r) {
                    same = SameF(picked.coords.x, w.pworld.PickedX()) && SameF(picked.coords.y, w.pworld.PickedY()) && SameF(picked.coords.z, w.pworld.PickedZ()) &&
                           SameF(picked.collision.normal.x, w.pworld.PickedNX()) && SameF(picked.collision.normal.y, w.pworld.PickedNY()) &&
                           SameF(picked.collision.normal.z, w.pworld.PickedNZ()) && SameF(picked.collision.time, w.pworld.PickedTime());
                }
                {
                    char pb[300];
                    std::snprintf(pb, sizeof pb, "LinePick scenario %d tick %d: Blitz obj %d t=%g, port obj %d t=%g (line %g %g %g + %g %g %g r %g)", scenario, tick,
                                  w.IndexOfBlitz(r), r ? picked.collision.time : -1.0f, w.IndexOfPort(pr), pr != scene::kNoEntity ? w.pworld.PickedTime() : -1.0f,
                                  x, y, z, dx, dy, dz, radius);
                    picks.Add(same, pb);
                }
                const int a = movers[(size_t)RI(0, (int)movers.size() - 1)], b = movers[(size_t)RI(0, (int)movers.size() - 1)];
                const bool bl = w.bworld.checkLOS(w.objs[(size_t)a].b, w.objs[(size_t)b].b);
                const bool pl = w.pworld.EntityVisible(w.objs[(size_t)a].p, w.objs[(size_t)b].p);
                los.Add(bl == pl, "EntityVisible");
            }
        }
        // EntityInView on this scene's objects with a camera
        std::unique_ptr<::Object> cam(new ::Object());
        const scene::EntityId pcam = w.scene.CreateCamera();
        const float px = U(-6, 6), py = U(-1, 4), pz = U(-6, 6), pitch = U(-60, 60), yaw = U(-180, 180);
        cam->setLocalPosition(BV(px, py, pz));
        cam->setLocalRotation(rotationQuat(pitch * kDtor, yaw * kDtor, 0));
        w.scene.PositionEntity(pcam, px, py, pz);
        w.scene.RotateEntity(pcam, pitch, yaw, 0);
        const float nr = Chance(50) ? 0.001f : 0.1f, fr = Chance(50) ? 10.0f : 100.0f, zoom = Chance(50) ? 1.0f : U(0.7f, 1.6f);
        w.scene.CameraRange(pcam, nr, fr);
        w.scene.CameraZoom(pcam, zoom);
        // camera.cpp:60-62 gives the height; DEVIATION(D-182, OB-012): the port widens it to the 16:9 picture
        const float ar = (float)600 / 800, fh = nr * 2 / zoom * ar, fw = fh * ((float)960 / 544);
        ::Frustum frustum(nr, fr, fw, fh);
        for (const Obj &o : w.objs) {
            bool b;
            if (o.mesh) { // bbblitz3d.cpp:1009-1019
                const ::Box &bx = o.geo->blitzBox;
                ::Transform t = -cam->getWorldTform() * o.b->getWorldTform();
                ::Vector p[] = {t * bx.corner(0), t * bx.corner(1), t * bx.corner(2), t * bx.corner(3), t * bx.corner(4), t * bx.corner(5), t * bx.corner(6), t * bx.corner(7)};
                b = frustum.cull(p, 8);
            } else {
                ::Vector p[] = {-cam->getWorldTform() * o.b->getWorldPosition()};
                b = frustum.cull(p, 1);
            }
            // The port sees pivots (CreateModel here) as mesh models without a box when none was set: use its own rule.
            const bool pr = w.pworld.EntityInView(o.p, pcam);
            if (o.mesh) inview.Add(b == pr, "EntityInView (mesh box)");
        }
    }
}

} // namespace

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    rng_.seed(20261214);
    Tally tri{"Collision::triangleCollide (400k random)"}, sph{"Collision::sphereCollide (400k random)"},
        mesh{"MeshCollider::collide (180k sweeps, 120 meshes)"};
    TestNarrow(tri, sph, mesh);
    tri.Print(), sph.Print(), mesh.Print();

    for (int pass = 0; pass < 2; ++pass) {
        const bool degenerate = pass == 1;
        Tally move{pass ? "World::update positions, soups WITH degenerate triangles" : "World::update positions (150 scenes x 50 ticks)"};
        Tally recs{pass ? "collision records, with degenerate triangles" : "collision records (count, coords, normal, time, with)"};
        Tally picks{pass ? "traceRay / LinePick, with degenerate triangles" : "traceRay vs LinePick"};
        Tally los{pass ? "checkLOS, with degenerate triangles" : "checkLOS vs EntityVisible"};
        Tally inview{pass ? "EntityInView (mesh box), second set" : "EntityInView (mesh box)"};
        TestScenes(move, recs, picks, los, inview, degenerate, "");
        move.Print(), recs.Print(), picks.Print(), los.Print(), inview.Print();
    }
    return 0;
}

// Definitions the Blitz sources expect from the rest of the runtime.
float stats3d[10];
gxRuntime *gx_runtime = 0;
