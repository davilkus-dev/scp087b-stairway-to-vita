#!/usr/bin/env python3
"""Host measurements for the console findings of M5 step 5.3 (PR 46). A report tool, not a unit test (it converts every
room of reference/original with the asset tools and compiles a throwaway harness): `python3 tests/pick_cost_53.py`.

It uses the REAL C++ of src/engine/collision, src/engine/scene and src/game (floor placement, CreateMap, the debug force
`ForceEventOnPlan`) with the REAL rooms (converted by tools/assets, read by tests/mesh_reader.py), placed as CreateFloor
places them, 168 floors, the floor window hiding what the game hides (D-136) and every floor pickable while hidden (D-139
item 6). Host numbers: the Vita's Cortex-A9 is slower, so the counts (box tests, candidates, triangles) are what carries
over; the nanoseconds are for comparison between cases only. Nothing here ran on a Vita.

Three reports:
  A  the cost of one EntityVisible(enemy\\collider, camera) as an enemy lies lower and lower below the stack, with the
     eyekiller of ACT_BLUR (5158-5160, one position for both parities) on the floor's right and wrong parity, and an enemy
     that stays floors above the player (GORIGHT, TRICK1 / 2 never remove theirs);
  B  for every enemy a Case creates at a FIXED position, whether there is ground under it (a LinePick down) on the parity
     the event gets from CreateMap and on the other: no ground means it falls forever;
  C  whether the spots that ACT_TRICK1, ACT_TRICK2 (4881, 4889, 4905, 4913) and ACT_TRICK3 (4936, 4942) test with
     Distance2 can be reached by the player's ellipsoid (radii 0.2 / 0.72): surface under the spot, the height the collider
     would have standing there, and a wall inside the 0.2 radius.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

CXX = 'c++'
SRC = ROOT / 'src'

HARNESS = r'''
#include "core/blitz_primitives.h"
#include "engine/collision/world.h"
#include "engine/scene/scene.h"
#include "game/act.h"
#include "game/collision_types.h"
#include "game/events/event_debug.h"
#include "game/floor_placement.h"
#include "game/generation.h"
#include <chrono>
#include <cmath>
#include <cstdio>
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
static MapPlan plan;
static scene::EntityId floorEnt[kFloorAmount + 1];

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

// The 168 floors of `plan` as the game builds them; the floors outside [pf - 3, pf + 6] hidden like the window hides them.
static void Build(int pf) {
    for (int i = 0; i <= kFloorAmount; ++i) floorEnt[i] = scene::kNoEntity;
    delete world;
    delete scn;
    scn = new scene::Scene();
    world = new collision::World(*scn);
    SetupCollisions(*world);
    for (int i = 0; i <= kFloorAmount; ++i) {
        const RoomData *r = nullptr;
        if (plan.floors[i].room != Room::None) {
            auto it = rooms.find(RoomName(plan.floors[i].room));
            if (it != rooms.end()) r = &it->second;
        }
        if (r == nullptr) continue;
        scene::ModelGeometry g;
        g.collider = &r->col;
        g.restBox = r->col.VertexBox();
        g.hasRestBox = true;
        const scene::EntityId e = CreateFloorRoom(*scn, reinterpret_cast<const render::Mesh *>(dummyMesh), g, i);
        floorEnt[i] = e;
        world->SetPickWhenHidden(e, true);
        if (i < pf - 3 || i > pf + 6) scn->HideEntity(e);
    }
}

static float FloorYOf(int f) { return (float)(-1 - (f - 1) * 2); }

struct Cost { bool visible; double ns; std::uint32_t boxes, cand, leaf, tri; };
static Cost MeasureVisible(scene::EntityId a, scene::EntityId b) {
    Cost c{};
    const collision::Stats s0 = world->PeekStats();
    c.visible = world->EntityVisible(a, b);
    const collision::Stats s1 = world->PeekStats();
    c.boxes = s1.pickBoxTests - s0.pickBoxTests;
    c.cand = s1.pickCandidates - s0.pickCandidates;
    c.leaf = s1.leafTriangles - s0.leafTriangles;
    c.tri = s1.trianglesTested - s0.trianglesTested;
    const int reps = 40;
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < reps; ++k) world->EntityVisible(a, b);
    c.ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / reps;
    return c;
}

static scene::EntityId Pivot(float x, float y, float z) {
    const scene::EntityId e = scn->CreatePivot();
    scn->PositionEntity(e, x, y, z);
    return e;
}

static void PrepareForce(int act, int player) {
    core::blitz::Random rng;
    rng.Seed(20261203);
    CreateMap(rng, Section::Upper, plan);
    for (int k = 0; k < kDebugEventCount; ++k) {
        if (DebugEventAt(k).act == act) { ForceEventOnPlan(plan, player, k); return; }
    }
}

static void ReportA() {
    std::printf("A: EntityVisible(enemy collider, camera): enemy created as ACT_BLUR creates it (1.55, FloorY+0.8, -15.45; +0.2 by CreateEnemy), then lower\n");
    const int player = 30;
    for (int parity = 0; parity < 2; ++parity) {
        // BLUR is forced on f (even: CreateMap's parity; odd: the wrong one, the room of map17 still on f - 1)
        int f = player + 2 + parity; // 32 even, 33 odd
        PrepareForce(ACT_BLUR, player);
        plan.floorActions[f] = ACT_BLUR;
        plan.floorTimer[f] = 1;
        plan.floors[f - 1].room = Room::Map17;
        Build(player + 1);
        const float fy = FloorYOf(f);
        const scene::EntityId cam = Pivot(3.5f, fy - 0.3f + 0.58f, -9.0f);
        for (float depth : {0.0f, 2.0f, 6.0f, 12.0f, 30.0f, 80.0f, 150.0f, 300.0f}) {
            const scene::EntityId en = Pivot(1.55f, fy + 0.8f + 0.2f - depth, -15.45f);
            const Cost c = MeasureVisible(en, cam);
            std::printf("A floor %d (%s) depth %5.0f: visible=%d  %8.0f ns  box tests %3u  candidates %3u  leaf triangles %5u  tested %5u\n", f,
                        parity ? "ODD, wrong" : "even, right", (double)depth, c.visible, c.ns, c.boxes, c.cand, c.leaf, c.tri);
            scn->FreeEntity(en);
        }
    }
    std::printf("A2: an enemy that stays K floors above the player (GORIGHT 6.5/-12.5, TRICK1/2): EntityVisible to the camera\n");
    PrepareForce(ACT_GORIGHT, 100);
    Build(100);
    const float py = FloorYOf(102);
    const scene::EntityId cam = Pivot(4.0f, py - 0.3f + 0.58f, -6.0f);
    for (int k : {1, 3, 6, 20, 50, 90}) {
        const scene::EntityId en = Pivot(6.5f, FloorYOf(102 - k) - 0.5f + 0.2f, -12.5f);
        const Cost c = MeasureVisible(en, cam);
        std::printf("A2 %2d floors above: visible=%d  %8.0f ns  box tests %3u  candidates %3u  leaf triangles %5u  tested %5u\n", k, c.visible, c.ns, c.boxes, c.cand, c.leaf, c.tri);
        scn->FreeEntity(en);
    }
}

// A3: the enemy's own sweep in UpdateWorld (hit_player against hit_map) as it falls faster (yspeed grows by 0.004 per tick,
// game.bb:1995, so after n ticks it falls 0.004 * n per tick: 10 units, five floors, after 2500 ticks).
static void ReportA3() {
    std::printf("A3: UpdateWorld with ONE falling enemy collider (hit_player, radii 0.2 / 0.5) outside the room of the wrong parity, per tick\n");
    PrepareForce(ACT_BLUR, 30);
    plan.floorActions[33] = ACT_BLUR;
    plan.floors[32].room = Room::Map17;
    Build(31);
    const scene::EntityId en = Pivot(1.55f, FloorYOf(33) + 1.0f, -15.45f);
    scn->EntityType(en, hit_player);
    scn->EntityRadius(en, 0.2f, 0.5f);
    for (float dy : {0.0f, -0.5f, -2.0f, -5.0f, -10.0f, -20.0f}) {
        double total = 0;
        collision::Stats s0 = world->PeekStats();
        const int reps = 30;
        for (int k = 0; k < reps; ++k) {
            scn->PositionEntity(en, 1.55f, -100.0f, -15.45f);
            scn->ResetEntity(en);
            world->UpdateWorld();
            scn->TranslateEntity(en, 0.0f, dy, 0.0f);
            const auto t0 = std::chrono::steady_clock::now();
            world->UpdateWorld();
            total += std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
        }
        const collision::Stats s1 = world->PeekStats();
        std::printf("A3 fall %6.1f per tick: %9.0f ns per UpdateWorld, candidates %3u, leaf triangles %5u, tested %5u, hits %u (per tick, mean)\n", (double)-dy,
                    total / reps, (s1.candidates - s0.candidates) / (2 * reps), (s1.leafTriangles - s0.leafTriangles) / (2 * reps),
                    (s1.trianglesTested - s0.trianglesTested) / (2 * reps), (s1.collisions - s0.collisions) / (2 * reps));
    }
}

struct Spot { const char *event; int act; const char *what; float x, yoff, z; int parityOnly; /* 0 any, 1 even, 2 odd */ };

// Ground under a point: LinePick down from the creation height (CreateEnemy adds 0.2 to y); the distance to the surface.
static float GroundBelow(float x, float y, float z) {
    if (world->LinePick(x, y, z, 0.0f, -8.0f, 0.0f) == scene::kNoEntity) return -1.0f;
    return y - world->PickedY();
}

static void ReportB() {
    std::printf("B: ground under the position a Case gives CreateEnemy (distance down to a surface in 8 units; none = falls forever)\n");
    const Spot spots[] = {
        {"BLUR", ACT_BLUR, "eyekiller", 1.55f, 0.8f, -15.45f, 0},
        {"BROKENROOM", ACT_BROKENROOM, "173", 3.0f, 0.8f, -18.5f, 1},
        {"UNKNOWN", ACT_UNKNOWN, "unknown", -0.5f, -0.5f, -11.5f, 1},
        {"GORIGHT", ACT_GORIGHT, "173", 6.5f, -0.5f, -12.5f, 1},
        {"GORIGHT", ACT_GORIGHT, "mental", 7.5f, 0.0f, -3.5f, 1},
        {"MAZE even", ACT_MAZE, "mental", 10.5f, -0.5f, -17.5f, 1},
        {"MAZE odd", ACT_MAZE, "mental", -2.5f, -0.5f, 11.5f, 2},
        {"CELL_2 even", ACT_CELL_2, "173", 5.0f, -0.5f, -10.5f, 1},
        {"CELL_2 odd", ACT_CELL_2, "173", 3.0f, -0.5f, 3.5f, 2},
        {"CORNER_TRAP even", ACT_CORNER_TRAP, "173", 2.0f, -0.5f, -11.5f, 1},
        {"CORNER_TRAP odd", ACT_CORNER_TRAP, "173", 5.5f, -0.5f, 4.4f, 2},
        {"SUDDEN_ATTACK even", ACT_SUDDEN_ATTACK, "mental", 7.5f, -1.0f, -10.5f, 1},
        {"SUDDEN_ATTACK odd", ACT_SUDDEN_ATTACK, "mental", 0.5f, -1.0f, 3.5f, 2},
        {"MENTAL_TRAP even", ACT_MENTAL_TRAP, "mental", 0.5f, -0.5f, -10.0f, 1},
        {"MENTAL_TRAP odd", ACT_MENTAL_TRAP, "mental", 7.3f, -0.5f, 2.7f, 2},
    };
    for (const Spot &sp : spots) {
        for (int parity = 0; parity < 2; ++parity) {   // 0 even floor, 1 odd floor
            const int player = 30;
            int f = player + 2 + parity;
            PrepareForce(sp.act, player);
            // the room CreateMap gives the event on floor f - 1 (the debug table), whatever the parity
            for (int k = 0; k < kDebugEventCount; ++k) {
                if (DebugEventAt(k).act == sp.act && DebugEventAt(k).room != Room::None) plan.floors[f - 1].room = DebugEventAt(k).room;
            }
            Build(player + 1);
            const float d = GroundBelow(sp.x, FloorYOf(f) + sp.yoff + 0.2f, sp.z);
            const bool right = sp.parityOnly == 0 || (sp.parityOnly == 1) == (parity == 0);
            std::printf("B %-20s %-9s on %s floor %d (%s): ground %s", sp.event, sp.what, parity ? "odd " : "even", f,
                        right ? "CreateMap's parity" : "the other parity", d < 0 ? "NONE (falls forever)" : "");
            if (d >= 0) std::printf("%.2f below", (double)d);
            std::printf("\n");
        }
    }
}

// Whether the player's ellipsoid (0.2 / 0.72) can stand where Distance2 looks.
static void Spot3(const char *name, int act, int f, float x, float z, float limit, Room roomOfF) {
    PrepareForce(act, f - 2);
    for (int k = 0; k < kDebugEventCount; ++k) {
        if (DebugEventAt(k).act == act && DebugEventAt(k).room != Room::None) plan.floors[f - 1].room = DebugEventAt(k).room;
    }
    plan.floors[f].room = roomOfF;   // the room the player stands in (floor f's own, random in CreateMap) 
    Build(f - 1);
    const float fy = FloorYOf(f);
    const float spotY = fy - 0.5f;
    float surface = -1e9f;
    const bool hit = world->LinePick(x, spotY + 1.5f, z, 0.0f, -4.0f, 0.0f) != scene::kNoEntity;
    int hitFloor = -1;
    if (hit) {
        surface = world->PickedY();
        for (int k = 0; k <= kFloorAmount; ++k) if (floorEnt[k] == world->PickedEntity()) hitFloor = k;
    }
    const float stand = surface + 0.72f + 0.004f;   // the collider's centre standing on it (ColliderYRadius 0.72; the original rests 0.001 off, the player measured 0.724 above)
    const float gap = std::fabs(stand - spotY);
    const float dist = gap;                           // the best case: the player stands exactly on x, z
    int blocked = 0;
    if (hit) {
        for (int k = 0; k < 8; ++k) {
            const float a = (float)k * 0.7853982f;
            if (world->LinePick(x, stand, z, std::cos(a) * 0.05f, 0.0f, std::sin(a) * 0.05f, 0.2f) != scene::kNoEntity) ++blocked;
        }
    }
    const bool ok = hit && dist < limit && blocked == 0;
    // how far from the spot the player's centre may be in the plane: sqrt(limit^2 - gap^2)
    const double tol = hit && dist < limit ? std::sqrt((double)limit * limit - (double)dist * dist) : 0.0;
    std::printf("C %-13s floor %3d (%s) room %-14s spot (%5.2f, %.2f): surface %s%.2f (floor %d), gap %.2f: %s, walls %d/8, horizontal tolerance %.2f\n",
                name, f, f % 2 ? "odd " : "even", RoomName(roomOfF), (double)x, (double)z, hit ? "" : "NONE ", (double)surface, hitFloor, (double)gap,
                ok ? "REACHABLE" : (!hit ? "NO SURFACE" : (dist >= limit ? "TOO HIGH/LOW" : "IN A WALL")), blocked, tol);
}

static void ReportC() {
    std::printf("C: can the player be where ACT_TRICK1 / TRICK2 / TRICK3 look? (StartX 7.5 on even floors, 0.5 on odd, and the trick spots as D-182 has them, radius 0.5). The player stands in the room of floor f itself (CreateMap picks it at random for a floor without an event after it)\n");
    const Room firstRooms[] = {Room::Map, Room::Map2, Room::Map3, Room::Map4, Room::Map5, Room::Map6, Room::Map7, Room::Map12, Room::Map14, Room::Map15, Room::Map18};
    for (int f : {22, 23}) {
        const bool even = f % 2 == 0;
        const float fz = even ? -6.5f : -0.5f;        // part B's FloorZ
        const float sx = even ? 7.5f : 0.5f;   // D-182 (OB-015)
        for (Room r : firstRooms) {
            Spot3("TRICK1", ACT_TRICK1, f, even ? sx - 1.0f : sx + 1.0f, even ? fz - 5.0f : fz + 5.0f, 0.5f, r);
            Spot3("TRICK2", ACT_TRICK2, f, even ? sx + 1.0f : sx - 1.0f, even ? fz - 5.0f : fz + 5.0f, 0.5f, r);
        }
    }
    // second area: TRICK3 is on odd floors 153 and 155 (even(Rand(151,154))+1)
    const Room secondRooms[] = {Room::MapA2, Room::Map1A2, Room::Map5A2, Room::Map6A2};
    for (int f : {153, 155}) {
        for (Room r : secondRooms) {
            Spot3("TRICK3 (1.5)", ACT_TRICK3, f, 1.5f, 3.8f, 0.5f, r);
            Spot3("TRICK3 (-0.5)", ACT_TRICK3, f, -0.5f, 3.8f, 0.5f, r);
        }
    }
}

int main(int, char **argv) {
    LoadRooms(argv[1]);
    ReportA();
    ReportA3();
    ReportB();
    ReportC();
    return 0;
}
'''


def dump_rooms(path):
    from assets import cli, plan, uses
    import mesh_reader
    items, report = plan.build_plan()
    textures = {uses.entry_path(u.file, u.kind, u.flags) for found in report['uses'].values() for u in found
                if u.kind == 'texture'}
    todo = [i for i in items if plan.pack_type(i.path) == 'mesh']
    results = cli._convert_meshes(todo, report, textures, 1, cli._media_files(plan.GAME_DIR))
    n = 0
    with open(path, 'w') as out:
        for it in todo:
            (e,) = results[(it.pack, it.path)]
            m = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), textures)
            if m['load'] != 0:
                continue
            name = it.path[:-2] if it.path.endswith('.m') else it.path
            out.write(f"ROOM {name} {len(m['surfaces'])}\n")
            for s in m['surfaces']:
                out.write(f"SURF {len(s['positions'])} {len(s['indices'])}\n")
                for p in s['positions']:
                    out.write(' '.join(repr(float(c)) for c in p) + '\n')
                for t in s['indices']:
                    out.write(' '.join(str(int(i)) for i in t) + '\n')
            n += 1
    return n


def main():
    with tempfile.TemporaryDirectory(prefix='pickcost53_') as tmp:
        tmp = Path(tmp)
        print('converting the rooms ...', flush=True)
        n = dump_rooms(tmp / 'rooms.txt')
        print(f'{n} meshes', flush=True)
        (tmp / 'h.cpp').write_text(HARNESS)
        sources = [SRC / 'engine/collision/world.cpp', SRC / 'engine/collision/collision.cpp',
                   SRC / 'engine/collision/mesh_collider.cpp', SRC / 'engine/scene/scene.cpp',
                   SRC / 'game/floor_placement.cpp', SRC / 'game/generation.cpp', SRC / 'game/act.cpp',
                   SRC / 'game/events/event_debug.cpp', SRC / 'core/blitz_primitives.cpp']
        extra = sorted(str(p) for p in (SRC / 'engine/scene').glob('*.cpp') if p.name != 'scene.cpp')
        extra += [str(SRC / 'engine/anim/anim_instance.cpp')]
        exe = tmp / 'h'
        cmd = [CXX, '-std=c++17', '-O2', '-ffp-contract=off', f'-I{SRC}', f'-I{ROOT}/third_party/vitaGL/source',
               f'-I{ROOT}/reference/vita/vita-headers/include', f'-I{ROOT}/reference/vita/vitaShaRK/source',
               str(tmp / 'h.cpp')] + [str(s) for s in sources] + extra + ['-Wl,--unresolved-symbols=ignore-all', '-o', str(exe)]  # the animator's helpers are never called here
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            print(r.stderr[-6000:])
            return 1
        out = subprocess.run([str(exe), str(tmp / 'rooms.txt')], capture_output=True, text=True)
        print(out.stdout)
        print(out.stderr[-2000:])
        return out.returncode


if __name__ == '__main__':
    sys.exit(main())
