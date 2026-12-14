#!/usr/bin/env python3
"""The distance limit of the line-of-sight checks against enemies (post-port fix C3 / A5, D-163): the computation.

A report tool, not a unit test (it converts every room of reference/original with the asset tools and compiles a
throwaway harness, like tests/pick_cost_53.py): `python3 tests/los_limit_63.py [--fast]`. The unit test
tests/test_los_limit.py pins the chosen value against the sources and, when the reference snapshot is here, against a
quick run of this script.

QUESTION. game.bb:1975, 1981 and 1985 call EntityVisible(enemy\\collider, camera) for every enemy, every tick, however
far away it is. An enemy that fell out of the building (the debug force put BLUR's eyekiller outside the rooms) makes
the line longer every tick and each test visits all floors (D-139 item 6): 51-57 ms per tick. A distance limit before
the geometry test answers "not visible" for such pairs. The limit must never change a result the original could give
in normal play, so it has to be at least the LONGEST UNOBSTRUCTED LINE between a place the player's camera can be and a
place an enemy can be, inside the building. This script measures that from the real room geometry, with the real C++
(src/engine/collision, src/engine/scene, src/game) and the real rooms placed as CreateFloor places them.

METHOD (a lower bound of the supremum, then a margin; every choice below errs towards a LONGER line):
  * Standing points: for every floor of a stack, a grid (step STEP) over the room's box; at each (x, z) a LinePick down
    from above finds every upward-facing surface (normal.y > 0.5, stairs, landings, the floor, any ledge); a point is
    kept when the ellipsoid of the player (radii 0.2 / 0.72, game.bb:489-491) fits: clear head room of 1.35 above the
    surface, and no wall within 0.2 in eight directions at the collider's centre height (surface + 0.724).
  * Camera points: standing point + 1.30 (the collider's centre 0.72 + the camera's 0.58, game.bb:1008, 1888).
  * Enemy points: standing point + 0.5 and + 1.3 (the 0.5-radius colliders of 173 and the others rest at +0.5, the
    mental model's `obj` and the clothes wanderers reach about +1.3).
  * For every camera on floor F, every enemy point on floors F-K .. F+K is tested as EntityVisible(enemy, camera), in
    the order of the game's call, longest distance first, until the first visible one. The result is the longest visible
    pair, the 3-D distance between the two points, and the floors it spans.
  * Stacks: (1) every room alone, as an even and as an odd floor, with the same room on the K floors around it;
    (2) every room with random rooms of its area around it (RANDOM_STACKS per room and parity), so that the floors
    above and below (the vertical lines) are every neighbour the game can build; (3) plans of the real CreateMap
    for several seeds and all three sections; (4) the end scene (floor 200 alone).
  * The grid has a step of STEP, so the true supremum is below the sampled maximum + sqrt(3) * STEP * 2 (each end moves at
    most half a diagonal of a cell); the script prints it as the `bound`.

Host numbers only; nothing here ran on a Vita.
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import pick_cost_53 as pc  # noqa: E402  (the room conversion and the build line are shared)

SRC = ROOT / 'src'

HARNESS = r'''
#include "core/blitz_primitives.h"
#include "engine/collision/world.h"
#include "engine/scene/scene.h"
#include "game/collision_types.h"
#include "game/floor_placement.h"
#include "game/generation.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>
using namespace game;

struct RoomData {
    std::vector<std::vector<float>> pos;
    std::vector<std::vector<std::uint16_t>> idx;
    std::vector<collision::SurfaceSource> src;
    collision::MeshCollider col;
};
static std::map<std::string, RoomData> rooms;
static char dummyMesh[8];
static scene::Scene *scn;
static collision::World *world;

static void LoadRooms(const char *path) {
    std::ifstream in(path);
    std::string tag;
    while (in >> tag) {
        if (tag != "ROOM") break;
        std::string name;
        int surfaces;
        in >> name >> surfaces;
        RoomData &r = rooms[name];
        r.pos.resize(surfaces);
        r.idx.resize(surfaces);
        r.src.resize(surfaces);
        for (int s = 0; s < surfaces; ++s) {
            int nv, nt;
            in >> tag >> nv >> nt;
            r.pos[s].resize(nv * 3);
            for (float &f : r.pos[s]) in >> f;
            r.idx[s].resize(nt * 3);
            for (std::uint16_t &i : r.idx[s]) { int v; in >> v; i = (std::uint16_t)v; }
            r.src[s].positions = r.pos[s].data();
            r.src[s].vertexCount = nv;
            r.src[s].indices = r.idx[s].data();
            r.src[s].triangleCount = nt;
        }
        r.col.Build(r.src.data(), (unsigned)surfaces);
    }
}

static double STEP = 0.5;
static int K = 2;

struct Pt { float x, y, z; int floor; };
static std::map<int, Room> stack;        // floor number -> room
static std::map<int, std::vector<Pt>> standing;

// World box of a floor (CreateFloor, game.bb:2049-2054): even (x, y - 2n, z), odd x -> 8 - x, z -> -7 - z.
static bool WorldBox(int n, float &x0, float &x1, float &y0, float &y1, float &z0, float &z1) {
    auto it = rooms.find(RoomName(stack[n]));
    if (it == rooms.end() || it->second.col.VertexBox().empty()) return false;
    const core::b3d::Box &b = it->second.col.VertexBox();
    const float dy = (float)(-2 * n);
    y0 = b.a.y + dy; y1 = b.b.y + dy;
    if (n % 2 == 0) { x0 = b.a.x; x1 = b.b.x; z0 = b.a.z; z1 = b.b.z; }
    else { x0 = 8.0f - b.b.x; x1 = 8.0f - b.a.x; z0 = -7.0f - b.b.z; z1 = -7.0f - b.a.z; }
    return true;
}

static void Build() {
    delete world;
    delete scn;
    scn = new scene::Scene();
    world = new collision::World(*scn);
    SetupCollisions(*world);
    standing.clear();
    for (auto &kv : stack) {
        auto it = rooms.find(RoomName(kv.second));
        if (it == rooms.end()) continue;
        RoomData &r = it->second;
        scene::ModelGeometry g;
        g.collider = &r.col;
        g.restBox = r.col.VertexBox();
        g.hasRestBox = true;
        const scene::EntityId e = CreateFloorRoom(*scn, reinterpret_cast<const render::Mesh *>(dummyMesh), g, kv.first);
        world->SetPickWhenHidden(e, true);
    }
}

static const std::vector<Pt> &Standing(int n) {
    auto f = standing.find(n);
    if (f != standing.end()) return f->second;
    std::vector<Pt> &out = standing[n];
    float x0, x1, y0, y1, z0, z1;
    if (!stack.count(n) || !WorldBox(n, x0, x1, y0, y1, z0, z1)) return out;
    for (double x = x0 + STEP / 2; x < x1; x += STEP) {
        for (double z = z0 + STEP / 2; z < z1; z += STEP) {
            float y = y1 + 0.3f;
            for (int guard = 0; guard < 40; ++guard) {
                const float len = y - (y0 - 0.3f);
                if (len <= 0) break;
                if (world->LinePick((float)x, y, (float)z, 0.0f, -len, 0.0f) == scene::kNoEntity) break;
                const float hy = world->PickedY(), ny = world->PickedNY();
                y = hy - 0.02f;
                if (ny <= 0.5f) continue;
                if (hy < y0 - 0.1f || hy > y1 + 0.1f) continue;
                if (world->LinePick((float)x, hy + 0.02f, (float)z, 0.0f, 1.35f, 0.0f) != scene::kNoEntity) continue;
                const float cy = hy + 0.724f;
                bool blocked = false;
                for (int k = 0; k < 8 && !blocked; ++k) {
                    const float a = (float)k * 0.7853982f;
                    if (world->LinePick((float)x, cy, (float)z, std::cos(a) * 0.05f, 0.0f, std::sin(a) * 0.05f, 0.2f) != scene::kNoEntity) blocked = true;
                }
                if (blocked) continue;
                out.push_back({(float)x, hy, (float)z, n});
            }
        }
    }
    return out;
}

struct Best { double d = 0; Pt cam{}, en{}; int tests = 0; };

// The longest visible EntityVisible(enemy, camera) for cameras on floor F and enemies on F-K .. F+K.
static void Measure(int F, Best &best) {
    const std::vector<Pt> &cams = Standing(F);
    if (cams.empty()) return;
    std::vector<Pt> enemies;
    static const float heights[2] = {0.5f, 1.3f};
    for (int n = F - K; n <= F + K; ++n) {
        for (const Pt &p : Standing(n)) for (float h : heights) enemies.push_back({p.x, p.y + h, p.z, n});
    }
    const scene::EntityId cam = scn->CreatePivot(), en = scn->CreatePivot();
    std::vector<std::pair<float, int>> order;
    for (const Pt &c : cams) {
        const float cx = c.x, cy = c.y + 1.3f, cz = c.z;
        order.clear();
        for (int i = 0; i < (int)enemies.size(); ++i) {
            const Pt &e = enemies[i];
            const float dx = e.x - cx, dy = e.y - cy, dz = e.z - cz;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > best.d * best.d) order.push_back({d2, i});
        }
        std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        scn->PositionEntity(cam, cx, cy, cz);
        for (const auto &o : order) {
            if (o.first <= best.d * best.d) break;
            const Pt &e = enemies[o.second];
            scn->PositionEntity(en, e.x, e.y, e.z);
            ++best.tests;
            if (world->EntityVisible(en, cam)) {
                best.d = std::sqrt((double)o.first);
                best.cam = {cx, cy, cz, F};
                best.en = e;
                break;
            }
        }
    }
    scn->FreeEntity(cam);
    scn->FreeEntity(en);
}

static int Rnd(int n) { return std::rand() % n; }

// SHAFTS. EntityVisible(enemy, camera) is a line from the enemy to the camera and Blitz's line test only hits triangles
// that face the line (collision.cpp: a triangle with normal . direction >= 0 is skipped). An enemy BELOW the player
// looks UP, so the tops of the floors and stairs (normals up) do not block it; only ceilings (normals down) do. A stack
// of rooms without ceiling over a common column therefore has a long vertical line (the K = 30 runs of the method above
// found 61-unit lines in 28 identical floors of map7 and map3). Whether the game can build such a stack is a question
// about CreateMap, not about one room, so: for every room, as an even and as an odd floor, the columns (x, z) on a grid
// of 0.25 that (a) a line UP through the whole height of the floor does not hit ("free") and (b) have a standing point
// of the player's ellipsoid on the floor ("stand": a surface, 1.35 of head room, 0.2 clear of walls); then for every plan
// of the real CreateMap (seeds 1..N, the three sections) the farthest pair of floors T above B (any pair, not only
// neighbours) such that every floor of T..B is free at one column that has a standing point on T and on B. The vertical
// line is then 2 * (B - T) long (+ up to 2 for the height of the eyes).
#include <bitset>
#include <utility>
static const int GX0 = -24, GX1 = 56, GZ0 = -104, GZ1 = 40;    // the grid of 0.25 over x -6..14 and z -26..10
static const int GW = GX1 - GX0, GH = GZ1 - GZ0;
typedef std::bitset<GW * GH> Cols;
static std::map<std::string, Cols> freeCols[2], aboveCols[2], belowCols[2];   // [parity][room]: free the whole height / a point stands and the line is free above it (enemy end) / free below it (camera end)
static int Shafts(int seeds) {
    const double G = 0.25;
    for (int room = (int)Room::Map0; room < (int)Room::kCount; ++room) {
        const std::string name = RoomName((Room)room);
        auto it = rooms.find(name);
        if (it == rooms.end() || it->second.col.VertexBox().empty()) continue;
        for (int parity = 0; parity < 2; ++parity) {
            const int F = 30 + parity;
            stack.clear();
            stack[F] = (Room)room;
            Build();
            float x0, x1, y0, y1, z0, z1;
            WorldBox(F, x0, x1, y0, y1, z0, z1);
            Cols &fr = freeCols[parity][name], &ab = aboveCols[parity][name], &be = belowCols[parity][name];
            for (int ix = GX0; ix < GX1; ++ix) {
                for (int iz = GZ0; iz < GZ1; ++iz) {
                    const float x = (float)((ix + 0.5) * G), z = (float)((iz + 0.5) * G);
                    if (x < x0 - 0.01f || x > x1 + 0.01f || z < z0 - 0.01f || z > z1 + 0.01f) continue;
                    const int bit = (ix - GX0) * GH + (iz - GZ0);
                    if (world->LinePick(x, y0 - 0.5f, z, 0.0f, y1 - y0 + 1.0f, 0.0f) == scene::kNoEntity) fr.set(bit);
                    // a standing point on this column (the same test as Standing())
                    float y = y1 + 0.3f;
                    for (int guard = 0; guard < 40; ++guard) {
                        const float len = y - (y0 - 0.3f);
                        if (len <= 0) break;
                        if (world->LinePick(x, y, z, 0.0f, -len, 0.0f) == scene::kNoEntity) break;
                        const float hy = world->PickedY(), ny = world->PickedNY();
                        y = hy - 0.02f;
                        if (ny <= 0.5f || hy < y0 - 0.1f || hy > y1 + 0.1f) continue;
                        if (world->LinePick(x, hy + 0.02f, z, 0.0f, 1.35f, 0.0f) != scene::kNoEntity) continue;
                        bool blocked = false;
                        for (int k = 0; k < 8 && !blocked; ++k) {
                            const float a = (float)k * 0.7853982f;
                            if (world->LinePick(x, hy + 0.724f, z, std::cos(a) * 0.05f, 0.0f, std::sin(a) * 0.05f, 0.2f) != scene::kNoEntity) blocked = true;
                        }
                        if (blocked) continue;
                        // enemy end: from 0.5 above the surface up through the top of the floor; camera end: from the bottom of the
                        // floor up to the camera, 1.3 above the surface (the line only has to be free over those parts)
                        if (world->LinePick(x, hy + 0.5f, z, 0.0f, y1 + 0.5f - (hy + 0.5f), 0.0f) == scene::kNoEntity) ab.set(bit);
                        if (world->LinePick(x, y0 - 0.5f, z, 0.0f, (hy + 1.3f) - (y0 - 0.5f), 0.0f) == scene::kNoEntity) be.set(bit);
                    }
                }
            }
        }
    }
    static const Cols none;
    int worst = 0;
    for (int section = 0; section < 3; ++section) {
        int sectionWorst = 0, worstSeed = 0, worstTop = 0;
        long hist[220] = {};
        for (int seed = 1; seed <= seeds; ++seed) {
            core::blitz::Random rng;
            rng.Seed(seed);
            MapPlan plan;
            CreateMap(rng, (Section)section, plan);
            const Cols *fr[kFloorAmount + 1], *ab[kFloorAmount + 1], *be[kFloorAmount + 1];
            for (int f = 0; f <= kFloorAmount; ++f) {
                const Room r = plan.floors[f].room;
                const std::string name = r == Room::None ? "" : RoomName(r);
                auto a = freeCols[f % 2].find(name);
                auto b = aboveCols[f % 2].find(name);
                auto c = belowCols[f % 2].find(name);
                fr[f] = a == freeCols[f % 2].end() ? &none : &a->second;
                ab[f] = b == aboveCols[f % 2].end() ? &none : &b->second;
                be[f] = c == belowCols[f % 2].end() ? &none : &c->second;
            }
            int planBest = 0;
            for (int T = 0; T <= kFloorAmount; ++T) {   // T above (the camera), B below (the enemy)
                Cols common = *be[T];
                for (int B = T + 1; B <= kFloorAmount && common.any(); ++B) {
                    if ((common & *ab[B]).any() && B - T > planBest) {
                        planBest = B - T;
                        if (planBest > sectionWorst) { sectionWorst = planBest; worstSeed = seed; worstTop = T; }
                    }
                    common &= *fr[B];
                }
            }
            ++hist[std::min(planBest, 219)];
        }
        std::printf("SHAFT section %d (%s): over %d plans the farthest floors with an unobstructed vertical column between standing points: %d floors apart (plan seed %d, from floor %d), a line of %d units\n",
                    section, section == 0 ? "upper" : (section == 1 ? "lower" : "second"), seeds, sectionWorst, worstSeed, worstTop, 2 * sectionWorst);
        std::printf("SHAFT   per plan, the farthest span (floors: plans):");
        for (int k = 0; k < 220; ++k) if (hist[k]) std::printf(" %d:%ld", k, hist[k]);
        std::printf("\n");
        worst = std::max(worst, sectionWorst);
    }
    std::printf("SHAFT longest span of all sections: %d floors = a vertical line of %d units\n", worst, 2 * worst);
    return 0;
}

int main(int argc, char **argv) {
    LoadRooms(argv[1]);
    if (argc > 6 && std::string(argv[6]) == "shafts") return Shafts(std::atoi(argv[4]));
    STEP = std::atof(argv[2]);
    K = std::atoi(argv[3]);
    const int randomStacks = std::atoi(argv[4]);
    const std::string only = argc > 5 ? argv[5] : "";   // run only the rooms whose file name contains this text
    std::srand(20261212);
    // The rooms of each area (generation.h order): first area 1..30 + 31 transition..34, second area 36..43.
    std::vector<Room> first, second;
    for (int r = (int)Room::Map0; r < (int)Room::kCount; ++r) {
        const Room room = (Room)r;
        if (room == Room::MapNothing) continue;
        const std::string name = RoomName(room);
        if (name.find("endingscene") != std::string::npos) continue;
        (name.find("_a2") != std::string::npos ? second : first).push_back(room);
    }
    // The boxes of the rooms (an independent scale for the result: a line inside one room is shorter than its box
    // diagonal; a line across floors leaves the box of one room by at most the stairwell's width).
    {
        double widest = 0;
        std::string widestName;
        for (auto &kv : rooms) {
            const core::b3d::Box &b = kv.second.col.VertexBox();
            if (b.empty()) continue;
            const double dx = b.b.x - b.a.x, dy = b.b.y - b.a.y, dz = b.b.z - b.a.z;
            const double diag = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (diag > widest) { widest = diag; widestName = kv.first; }
        }
        std::printf("BOX: the largest room box diagonal is %.3f (%s)\n", widest, widestName.c_str());
    }
    double overall = 0;
    std::string overallWhat;
    auto report = [&](const char *what, Room room, int F, const Best &b) {
        std::printf("%-26s %-24s floor %3d: longest %.3f  cam (%.2f %.2f %.2f) enemy (%.2f %.2f %.2f) floors %d -> %d  tests %d\n", what, RoomName(room), F, b.d,
                    (double)b.cam.x, (double)b.cam.y, (double)b.cam.z, (double)b.en.x, (double)b.en.y, (double)b.en.z, b.cam.floor, b.en.floor, b.tests);
        std::fflush(stdout);
        if (b.d > overall) { overall = b.d; overallWhat = std::string(what) + " " + RoomName(room); }
    };
    for (int pass = 0; pass < 2; ++pass) {
        const std::vector<Room> &list = pass == 0 ? first : second;
        for (Room room : list) {
            if (!only.empty() && std::string(RoomName(room)).find(only) == std::string::npos) continue;
            for (int parity = 0; parity < 2; ++parity) {
                const int F = (pass == 0 ? 30 : 150) + parity;
                for (int variant = 0; variant <= randomStacks; ++variant) {
                    stack.clear();
                    for (int n = F - K - 1; n <= F + K + 1; ++n) {
                        stack[n] = variant == 0 ? room : list[Rnd((int)list.size())];
                    }
                    stack[F] = room;
                    Build();
                    Best b;
                    Measure(F, b);
                    report(variant == 0 ? (parity ? "same room, odd" : "same room, even") : (parity ? "random around, odd" : "random around, even"), room, F, b);
                }
            }
        }
    }
    // the end scene alone (floor 200: nothing else is built around it)
    if (only.empty() || std::string("endingscene").find(only) != std::string::npos) {
    stack.clear();
    stack[200] = Room::MapEndingScene;
    Build();
    Best b;
    Measure(200, b);
    report("end scene (floor 200)", Room::MapEndingScene, 200, b);
    }
    std::printf("OVERALL longest visible line %.3f (%s); with the grid margin the bound is %.3f\n", overall, overallWhat.c_str(), overall + 2.0 * 0.8660254 * STEP);
    return 0;
}
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--fast', action='store_true', help='coarser grid, one random stack per room (a few minutes)')
    ap.add_argument('--step', type=float, default=None)
    ap.add_argument('--floors', type=int, default=None, help='K: floors above and below that enemies are placed on')
    ap.add_argument('--random', type=int, default=None, help='random-neighbour stacks per room and parity')
    ap.add_argument('--shafts', action='store_true', help='the vertical-shaft analysis over the real CreateMap plans (--random = seeds)')
    ap.add_argument('--only', default='', help='only the rooms whose file name contains this text')
    args = ap.parse_args()
    step = args.step if args.step is not None else (0.75 if args.fast else 0.5)
    k = args.floors if args.floors is not None else 2
    rnd = args.random if args.random is not None else (1 if args.fast else 6)
    with tempfile.TemporaryDirectory(prefix='los63_') as tmp:
        tmp = Path(tmp)
        print('converting the rooms ...', flush=True)
        n = pc.dump_rooms(tmp / 'rooms.txt')
        print(f'{n} meshes', flush=True)
        (tmp / 'h.cpp').write_text(HARNESS)
        sources = [SRC / 'engine/collision/world.cpp', SRC / 'engine/collision/collision.cpp',
                   SRC / 'engine/collision/mesh_collider.cpp', SRC / 'engine/scene/scene.cpp',
                   SRC / 'game/floor_placement.cpp', SRC / 'game/generation.cpp', SRC / 'game/act.cpp',
                   SRC / 'game/events/event_debug.cpp', SRC / 'core/blitz_primitives.cpp']
        extra = sorted(str(p) for p in (SRC / 'engine/scene').glob('*.cpp') if p.name != 'scene.cpp')
        extra += [str(SRC / 'engine/anim/anim_instance.cpp')]
        exe = tmp / 'h'
        cmd = [pc.CXX, '-std=c++17', '-O2', '-ffp-contract=off', f'-I{SRC}', f'-I{ROOT}/third_party/vitaGL/source',
               f'-I{ROOT}/reference/vita/vita-headers/include', f'-I{ROOT}/reference/vita/vitaShaRK/source',
               str(tmp / 'h.cpp')] + [str(s) for s in sources] + extra + ['-Wl,--unresolved-symbols=ignore-all', '-o', str(exe)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            print(r.stderr[-6000:])
            return 1
        out = subprocess.run([str(exe), str(tmp / 'rooms.txt'), str(step), str(k), str(rnd), args.only] + (['shafts'] if args.shafts else []), text=True)
        return out.returncode


if __name__ == '__main__':
    sys.exit(main())
