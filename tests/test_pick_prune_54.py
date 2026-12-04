"""M5 step 5.4, console finding B (PR 45): the exact rejection of MeshCollider::Collide gives bit-identical results.

MeshCollider::Collide skips a node or a triangle whose box overlaps the axis-aligned sweep box but is missed by the sweep
itself (the ray of the line against the box grown by radius + 1 cm). MeshCollider::CollideReference is the traversal
without that (meshcollider.cpp:79-122 as it was). This test compiles the REAL src/engine/collision code, converts the REAL
rooms of reference/original (tools/assets, like tests/pick_cost_53.py) and compares the two over many random rays and
sweeps on every room: the hit flag, the time and the normal bit for bit, the surface and the triangle. The cases include
what could go wrong: contacts slightly BEHIND the start (Collision::Update accepts them down to 1 mm), grazing and
axis-parallel sweeps along the room's edges (the cylinder tests), the ellipsoid's y-scaled transform, rotated transforms,
and a nearer hit already kept (curr.time < 1).

Run directly for the report (the speed-up in counts): python3 tests/test_pick_prune_54.py
"""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

import pick_cost_53 as base  # noqa: E402

HARNESS = r'''
#include "core/b3d_geom.h"
#include "engine/collision/collision.h"
#include "engine/collision/mesh_collider.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>
using namespace core::b3d;
using namespace collision;

struct RoomData {
    std::vector<std::vector<float>> pos;
    std::vector<std::vector<std::uint16_t>> idx;
    std::vector<SurfaceSource> src;
    MeshCollider col;
};
static std::map<std::string, RoomData> rooms;

static void LoadRooms(const char *path) {
    std::ifstream in(path);
    std::string tag;
    while (in >> tag) {
        if (tag != "ROOM") break;
        std::string name;
        int surfaces;
        in >> name >> surfaces;
        RoomData &r = rooms[name];
        r.pos.resize(surfaces); r.idx.resize(surfaces); r.src.resize(surfaces);
        for (int s = 0; s < surfaces; ++s) {
            int nv, nt;
            in >> tag >> nv >> nt;
            r.pos[s].resize(nv * 3);
            for (float &f : r.pos[s]) in >> f;
            r.idx[s].resize(nt * 3);
            for (std::uint16_t &i : r.idx[s]) { int v; in >> v; i = (std::uint16_t)v; }
            r.src[s].positions = r.pos[s].data(); r.src[s].vertexCount = nv;
            r.src[s].indices = r.idx[s].data(); r.src[s].triangleCount = nt;
        }
        r.col.Build(r.src.data(), (unsigned)surfaces);
    }
}

// xorshift: the same cases on every run
static std::uint64_t rs = 88172645463325252ull;
static std::uint32_t Rnd32() { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (std::uint32_t)(rs >> 16); }
static float Uni() { return (Rnd32() & 0xffffff) / 16777216.0f; }
static float Range(float a, float b) { return a + (b - a) * Uni(); }
static Vec3 RandDir() {
    for (;;) { Vec3 v(Range(-1, 1), Range(-1, 1), Range(-1, 1)); const float l = v.length(); if (l > 0.1f && l < 1.0f) return v / l; }
}
static std::uint32_t Bits(float f) { std::uint32_t u; std::memcpy(&u, &f, 4); return u; }

static const float kRadii[] = {0.0f, 0.0f, 0.0f, 0.05f, 0.2f, 0.2f, 0.5f, 0.72f, 1.0f};
static const float kLens[] = {0.0f, 0.001f, 0.01f, 0.05f, 0.3f, 1.0f, 4.0f, 20.0f, 80.0f};

int main(int, char **argv) {
    LoadRooms(argv[1]);
    const int perRoom = std::atoi(argv[2]);
    if (argv[3] != nullptr) rs ^= (std::uint64_t)std::atoll(argv[3]) * 0x9E3779B97F4A7C15ull;
    std::uint64_t queries = 0, hits = 0, mismatches = 0, behind = 0;
    std::uint64_t leafRef = 0, leafNew = 0, testedRef = 0, testedNew = 0, nodesPruned = 0, trisPruned = 0;
    for (auto &kv : rooms) {
        RoomData &r = kv.second;
        const Box vb = r.col.VertexBox();
        if (vb.empty()) continue;
        // triangles for the near-surface cases
        std::vector<std::array<Vec3, 3>> tris;
        for (std::size_t s = 0; s < r.src.size(); ++s)
            for (std::uint32_t t = 0; t < r.src[s].triangleCount; ++t) {
                std::array<Vec3, 3> q;
                for (int k = 0; k < 3; ++k) { const std::uint32_t v = r.src[s].indices[t * 3 + k]; q[k] = Vec3(r.src[s].positions[v * 3], r.src[s].positions[v * 3 + 1], r.src[s].positions[v * 3 + 2]); }
                tris.push_back(q);
            }
        for (int n = 0; n < perRoom; ++n) {
            // the transform: the floors (translation only), the ellipsoid's y scale, and a rotated one
            Transform tf;
            const int kind = Rnd32() % 10;
            tf.v = Vec3(Range(-5, 5), -2.0f * (float)(Rnd32() % 200) - 1.0f, Range(-5, 5));
            if (kind == 0) tf.m.j.y = 1.0f / 0.72f;                        // yTform * dstTform: the y scale
            if (kind == 1) { Quat q(Range(-1, 1), RandDir()); tf.m = Matrix(q.normalized()); }
            if (kind == 2) { Quat q(Range(-1, 1), RandDir()); tf.m = Matrix(q.normalized()); tf.m.j.y *= 1.0f / 0.72f; }
            if (kind == 3) { tf.m.i.x = 1.5f; tf.m.k.z = 0.5f; }
            Line line;
            const int gen = Rnd32() % 6;
            const float radius = kRadii[Rnd32() % 9];
            float len = kLens[Rnd32() % 9] * Range(0.5f, 1.5f);
            if (gen == 0) {                         // anywhere around the room (world space)
                const Vec3 c = tf * Vec3(Range(vb.a.x - 3, vb.b.x + 3), Range(vb.a.y - 3, vb.b.y + 3), Range(vb.a.z - 3, vb.b.z + 3));
                line = Line(c, RandDir() * len);
            } else if (gen == 1) {                  // two points: EntityVisible
                const Vec3 a = tf * Vec3(Range(vb.a.x, vb.b.x), Range(vb.a.y, vb.b.y), Range(vb.a.z, vb.b.z));
                const Vec3 b = tf * Vec3(Range(vb.a.x - 20, vb.b.x + 20), Range(vb.a.y - 60, vb.b.y + 60), Range(vb.a.z - 20, vb.b.z + 20));
                line = Line(a, b - a);
            } else if (gen == 2 && !tris.empty()) { // near a surface: slightly in front of it, ON it, slightly BEHIND it, grazing
                const auto &q = tris[Rnd32() % tris.size()];
                const float u = Uni(), v = Uni() * (1 - u);
                Vec3 p = q[0] * (1 - u - v) + q[1] * u + q[2] * v;
                Vec3 nrm = (q[1] - q[0]).cross(q[2] - q[0]);
                const float nl = nrm.length();
                if (nl > 0) nrm = nrm / nl;
                static const float offs[] = {-0.002f, -0.0011f, -0.0009f, -0.0005f, 0.0f, 0.0004f, 0.0011f, 0.01f, 0.2f, 0.72f, 0.73f};
                p = p + nrm * (offs[Rnd32() % 11] + radius);
                Vec3 dir = RandDir();
                if (Rnd32() % 2) { dir = dir - nrm * dir.dot(nrm) * Range(0.9f, 1.0f); const float l = dir.length(); if (l > 0.01f) dir = dir / l; } // grazing
                line = Line(tf * p, tf.m * (dir * len));
            } else if (gen == 3) {                  // axis-parallel, as the player and the enemies fall and walk (and 1e-6 / 1e-4 off)
                Vec3 d(0, 0, 0);
                d[Rnd32() % 3] = (Rnd32() % 2) ? len : -len;
                static const float pert[] = {0.0f, 0.0f, 1e-6f, 1e-4f, 1e-2f};
                const float pp = pert[Rnd32() % 5];
                d = d + Vec3(Range(-1, 1), Range(-1, 1), Range(-1, 1)) * (pp * len);
                // start on a vertex / edge of the room when we can: the cylinder tests
                Vec3 o;
                if (!tris.empty() && Rnd32() % 2) { const auto &q = tris[Rnd32() % tris.size()]; o = q[Rnd32() % 3]; o = o + Vec3(Range(-1, 1), Range(-1, 1), Range(-1, 1)) * (radius * (Rnd32() % 2 ? 1.0f : 0.0f)); }
                else o = Vec3(Range(vb.a.x, vb.b.x), Range(vb.a.y, vb.b.y), Range(vb.a.z, vb.b.z));
                line = Line(tf * o, tf.m * d);
            } else if (gen == 4) {                  // the player's step: a few mm to cm, anywhere in the room
                line = Line(tf * Vec3(Range(vb.a.x, vb.b.x), Range(vb.a.y, vb.b.y), Range(vb.a.z, vb.b.z)), tf.m * (RandDir() * Range(0.0f, 0.1f)));
            } else {                                // a huge reach
                line = Line(tf * Vec3(Range(vb.a.x, vb.b.x), Range(vb.a.y, vb.b.y), Range(vb.a.z, vb.b.z)), tf.m * (RandDir() * Range(50.0f, 400.0f)));
            }
            Collision a, b;
            const int pre = Rnd32() % 4;
            if (pre == 0) { a.time = b.time = Range(0.0f, 1.0f); }   // a nearer hit already kept
            QueryStats qa, qb;
            const bool ha = r.col.CollideReference(line, radius, tf, a, qa);
            const bool hb = r.col.Collide(line, radius, tf, b, qb);
            ++queries;
            if (ha) { ++hits; if (a.time < 0) ++behind; }
            const bool same = ha == hb && Bits(a.time) == Bits(b.time) && Bits(a.normal.x) == Bits(b.normal.x) && Bits(a.normal.y) == Bits(b.normal.y) &&
                              Bits(a.normal.z) == Bits(b.normal.z) && a.surface == b.surface && a.index == b.index;
            if (!same) {
                if (++mismatches <= 10)
                    std::printf("MISMATCH room %s gen %d kind %d r %g: ref hit=%d t=%.9g tri %d/%u  pruned hit=%d t=%.9g tri %d/%u\n", kv.first.c_str(), gen, kind, (double)radius,
                                ha, (double)a.time, a.surface, a.index, hb, (double)b.time, b.surface, b.index);
            }
            leafRef += qa.leafTriangles; leafNew += qb.leafTriangles; testedRef += qa.trianglesTested; testedNew += qb.trianglesTested;
            nodesPruned += qb.nodesPruned; trisPruned += qb.trianglesPruned;
        }
    }
    std::printf("rooms %zu queries %llu hits %llu (of them behind the start: %llu) mismatches %llu\n", rooms.size(), (unsigned long long)queries,
                (unsigned long long)hits, (unsigned long long)behind, (unsigned long long)mismatches);
    std::printf("leaf triangles visited: reference %llu, pruned %llu; TriangleCollide calls: reference %llu, pruned %llu (nodes skipped %llu, triangles skipped %llu)\n",
                (unsigned long long)leafRef, (unsigned long long)leafNew, (unsigned long long)testedRef, (unsigned long long)testedNew,
                (unsigned long long)nodesPruned, (unsigned long long)trisPruned);
    return mismatches == 0 ? 0 : 1;
}
'''


def build_and_run(per_room, seed=0):
    with tempfile.TemporaryDirectory(prefix='pickprune54_') as tmp:
        tmp = Path(tmp)
        n = base.dump_rooms(tmp / 'rooms.txt')
        (tmp / 'h.cpp').write_text('#include <array>\n#include <cstdlib>\n' + HARNESS)
        src = base.SRC
        exe = tmp / 'h'
        cmd = [base.CXX, '-std=c++17', '-O2', '-ffp-contract=off', f'-I{src}', str(tmp / 'h.cpp'),
               str(src / 'engine/collision/mesh_collider.cpp'), str(src / 'engine/collision/collision.cpp'), '-o', str(exe)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            return n, r.returncode, r.stderr[-4000:]
        out = subprocess.run([str(exe), str(tmp / 'rooms.txt'), str(per_room), str(seed)], capture_output=True, text=True)
        return n, out.returncode, out.stdout + out.stderr


class PickPrune54(unittest.TestCase):
    def test_bit_identical_on_the_real_rooms(self):
        n, code, text = build_and_run(6000)
        self.assertGreater(n, 40, 'the rooms were not converted')
        self.assertEqual(code, 0, text)
        self.assertIn('mismatches 0', text)
        # the cases must be real: hits, and hits behind the start (Collision::Update lets 1 mm through)
        hits = int(text.split('hits ')[1].split(' ')[0])
        self.assertGreater(hits, 20000, text)
        self.assertGreater(int(text.split('start: ')[1].split(')')[0]), 100, text)


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'report':
        print(build_and_run(int(sys.argv[2]) if len(sys.argv) > 2 else 20000, int(sys.argv[3]) if len(sys.argv) > 3 else 0)[2])
    else:
        unittest.main()
