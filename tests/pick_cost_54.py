#!/usr/bin/env python3
"""Host measurements for the console findings of M5 step 5.4 (PR 45), item B: ILLUSIONS / ILLUSIONS_2 ran at 50-68 ms
per tick. A report tool, not a unit test: `python3 tests/pick_cost_54.py` (it converts every room of reference/original
with the asset tools and compiles a throwaway harness, like tests/pick_cost_53.py, whose harness it extends).

It uses the REAL C++ of src/engine/collision, src/engine/scene and src/game (floor placement, CreateMap) with the REAL
rooms. Host numbers: the Vita's Cortex-A9 is much slower, so the COUNTS (box tests, candidates, leaf triangles,
triangles tested) are what carries over; the nanoseconds compare cases only. Nothing here ran on a Vita.

What it measures: EntityVisible(clothwander collider, camera) for the four wanderers of ILLUSIONS and ILLUSIONS_2 (the
enemy loop calls it three times per enemy per tick, game.bb:1975-1985, so 12 calls per tick with four enemies):
  W  the case of the console log: the event forced in the FIRST area (floor 2, the room map3_a2 / map4_a2 under it);
  R  the right case: the event on the floors CreateMap gives it in the second area, the player standing on that floor;
  G  a grid of enemy positions over the footprint of the floor (every 0.5 units), the camera at the player's start.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

import pick_cost_53 as base  # noqa: E402

# the prelude of the 5.3 harness (rooms, Build, MeasureVisible, Pivot) up to its first report
PRELUDE = base.HARNESS.split('static void PrepareForce')[0]

REPORT = r'''
static void Plan(Section sec, std::uint32_t seed) {
    core::blitz::Random rng;
    rng.Seed((int)seed);
    plan = MapPlan{};
    CreateMap(rng, sec, plan);
}

static const float kWander[4][2] = {{5.4f, 0.5f}, {5.4f, 8.5f}, {-0.4f, 8.5f}, {2.4f, 8.5f}};  // game.bb:3677-3680

struct Sum { int n = 0; double ns = 0, maxNs = 0; unsigned boxes = 0, cand = 0, leaf = 0, tri = 0, maxLeaf = 0, maxCand = 0, vis = 0; };
static void Add(Sum &s, const Cost &c) {
    ++s.n; s.ns += c.ns; if (c.ns > s.maxNs) s.maxNs = c.ns; s.boxes += c.boxes; s.cand += c.cand; s.leaf += c.leaf; s.tri += c.tri;
    if (c.leaf > s.maxLeaf) s.maxLeaf = c.leaf; if (c.cand > s.maxCand) s.maxCand = c.cand; s.vis += c.visible;
}
static void Print(const char *tag, const Sum &s) {
    std::printf("%-44s n=%4d  per call: %9.0f ns (max %9.0f)  box tests %6.1f  candidates %5.1f (max %u)  leaf triangles %7.1f (max %u)  tested %7.1f  visible %u\n",
                tag, s.n, s.ns / s.n, s.maxNs, (double)s.boxes / s.n, (double)s.cand / s.n, s.maxCand, (double)s.leaf / s.n, s.maxLeaf,
                (double)s.tri / s.n, s.vis);
}

// The player on floor f as TeleportToFloor puts it (game.bb:5537-5550): the collider at (StartX, FloorY, FloorZ); the camera
// 0.58 above the collider.
static scene::EntityId CameraFor(int f) {
    const bool even = (f % 2) == 0;
    const float sx = even ? 7.2f : 0.8f, sz = even ? -6.54f : -0.31f;
    return Pivot(sx, FloorYOf(f) + 0.58f, sz);
}

static void Measure(const char *tag, int f, const float (*xz)[2], int count, float dy) {
    const scene::EntityId cam = CameraFor(f);
    Sum s;
    for (int k = 0; k < count; ++k) {
        const scene::EntityId en = Pivot(xz[k][0], FloorYOf(f) - 0.5f + 0.2f + dy, xz[k][1]);
        Add(s, MeasureVisible(en, cam));
        scn->FreeEntity(en);
    }
    scn->FreeEntity(cam);
    Print(tag, s);
}

static void Case(const char *name, Section sec, std::uint32_t seed, int act, int forcedFloor) {
    Plan(sec, seed);
    int f = forcedFloor;
    if (f == 0) {
        for (int i = 0; i <= kFloorAmount; ++i) if (plan.floorActions[i] == act) f = i;
    } else {
        // forced where CreateMap would not have put it: the action and the room of the floor above, as the debug force does
        plan.floorActions[f] = act;
        plan.floorTimer[f] = 1;
        plan.floors[f - 1].room = act == ACT_ILLUSIONS ? Room::Map3A2 : Room::Map4A2;
    }
    std::printf("== %s: section %s, event on floor %d (room of floor %d: %s, room of floor %d: %s)\n", name, SectionName(sec), f, f - 1,
                RoomName(plan.floors[f - 1].room), f, plan.floors[f].room == Room::None ? "-" : RoomName(plan.floors[f].room));
    Build(f);
    Measure("initial wanderer positions", f, kWander, 4, 0.0f);
    for (int k = 0; k < 4; ++k) {   // ground under each: a LinePick down from where CreateEnemy puts it (FloorY - 0.5 + 0.2)
        const float y0 = FloorYOf(f) - 0.5f + 0.2f;
        const bool hit = world->LinePick(kWander[k][0], y0, kWander[k][1], 0.0f, -8.0f, 0.0f) != scene::kNoEntity;
        std::printf("   wanderer %d at (%.1f, %.1f): ground %s\n", k + 1, (double)kWander[k][0], (double)kWander[k][1], hit ? "yes" : "NONE (falls)");
    }
    char tag[96];
    for (float dy : {-2.0f, -6.0f, -12.0f, -26.0f, -52.0f}) {
        std::snprintf(tag, sizeof tag, "the 4 fallen %.0f below (no ground)", (double)-dy);
        Measure(tag, f, kWander, 4, dy);
    }
    // grid over the footprint of the room (x -6..14, z -2..24 on floor f; every 0.5)
    static float grid[4096][2];
    int n = 0;
    for (float x = -6.0f; x <= 14.0f; x += 0.5f) for (float z = -20.0f; z <= 24.0f; z += 0.5f) if (n < 4096) { grid[n][0] = x; grid[n][1] = z; ++n; }
    Measure("grid on the floor (every 0.5)", f, grid, n, 0.0f);
    Measure("grid 1 floor above", f, grid, n, 2.0f);
    Measure("grid 1 floor below", f, grid, n, -2.0f);
}

// Item C of the console findings: where the ride of ACT_ELEVATOR_START ends (game.bb:2961-2965): the collider is put at
// (x, -250.8, z) and moved 0.5 down; the player's ellipsoid has radii 0.2 / 0.72.
static void ReportElevator() {
    std::printf("C: the end of the elevator ride: collider at (x, -250.8 - 0.5, z) = y -251.3, radii 0.2 / 0.72\n");
    Plan(Section::Upper, 20261203);
    for (int i : {91, 92, 93, 124, 125, 126, 127}) std::printf("C plan floor %d: %s act %d\n", i, plan.floors[i].room == Room::None ? "-" : RoomName(plan.floors[i].room), plan.floorActions[i]);
    Build(126);
    const float xs[] = {5.4f, 4.3f, 6.3f, 5.0f, 5.4f};
    const float zs[] = {-8.5f, -8.5f, -8.5f, -7.5f, -9.5f};
    for (int k = 0; k < 5; ++k) {
        const float x = xs[k], z = zs[k];
        std::printf("C probe x=%.2f z=%.2f:", (double)x, (double)z);
        for (float y0 : {-250.8f, -251.3f}) {
            // surfaces below and above the centre, for the ellipsoid's core (radius 0.2 horizontally)
            const scene::EntityId down = world->LinePick(x, y0, z, 0.0f, -4.0f, 0.0f, 0.2f);
            const float below = down == scene::kNoEntity ? 1e9f : y0 - world->PickedY();
            int fl = -1; for (int f = 0; f <= kFloorAmount; ++f) if (floorEnt[f] == down) fl = f;
            const scene::EntityId up = world->LinePick(x, y0 - 0.72f, z, 0.0f, 0.72f, 0.0f, 0.2f);
            std::printf("  centre y=%.1f: surface %.3f below the centre (floor %d)%s%s;", (double)y0, (double)below, fl,
                        below < 0.72f - 0.001f ? " EMBEDDED (the bottom is under it)" : "", up != scene::kNoEntity ? " + a surface inside the ellipsoid's height" : "");
        }
        std::printf("\n");
    }
}

// The player's gravity and ground contact as player_loop.h runs them (game.bb:1216-1225, 1237-1262): DropSpeed -0.004 per tick,
// MoveCollider, UpdateWorld (the collisions of the NEXT tick's contact test), a fall death under -0.18.
static void Drop(const char *tag, float x, float y, float z, float ride = 0.0f, int hiddenTicks = 0) {
    const scene::EntityId c = scn->CreatePivot();
    scn->PositionEntity(c, x, y + ride, z);
    scn->EntityType(c, hit_player);
    scn->EntityRadius(c, 0.2f, 0.72f);
    scn->ResetEntity(c);       // the idiom EntityType hit_map / PositionEntity / EntityType hit_player resets the sweep here
    if (ride != 0.0f) scn->MoveEntity(c, 0.0f, -ride, 0.0f);   // MoveEntity(collider, 0, -0.5, 0) AFTER it: a sweep from y + ride
    float drop = 0.0f;
    std::printf("C drop %-34s start y %.3f:", tag, (double)y);
    bool died = false;
    for (int tick = 1; tick <= 150; ++tick) {
        bool floorHit = false;
        const int n = world->CountCollisions(c);
        for (int i = 1; i <= n; ++i) if (world->CollisionY(c, i) < scn->EntityY(c) - 0.1f) floorHit = true;
        drop -= 0.004f;
        scn->MoveEntity(c, 0.0f, drop, 0.0f);
        if (drop < -0.18f) { died = true; drop = 0.0f; }
        if (floorHit) drop = 0.0f;
        if (hiddenTicks > 0 && tick == hiddenTicks + 1) for (int f = 120; f <= 132; ++f) if (floorEnt[f] != scene::kNoEntity) scn->ShowEntity(floorEnt[f]);
        world->UpdateWorld();
        if (tick == 1 || tick == 5 || tick == 20 || tick == 60 || tick == 150) std::printf("  t%d y=%.3f", tick, (double)scn->EntityY(c));
        if (died && tick > 0) { std::printf("  FALL DEATH at tick %d (y=%.3f)", tick, (double)scn->EntityY(c)); break; }
    }
    std::printf("\n");
    scn->FreeEntity(c);
}

int main(int, char **argv) {
    LoadRooms(argv[1]);
    if (argv[2] != nullptr) {
        ReportElevator();
        Drop("the ride's end, as placed (y -251.3)", 5.4f, -251.3f, -8.5f);
        Drop("the ride's end as the original does", 5.4f, -251.3f, -8.5f, 0.5f);
        Drop("... at x 5.0 z -7.5", 5.0f, -251.3f, -7.5f, 0.5f);
        Drop("... at x 4.6 z -8.5", 4.6f, -251.3f, -8.5f, 0.5f);
        Drop("... at x 6.0 z -8.0", 6.0f, -251.3f, -8.0f, 0.5f);
        Drop("the ride's end, x = 5.0 z = -7.5", 5.0f, -251.3f, -7.5f);
        Build(92);   // the window of the player's floor before the ride: floors 125 / 126 hidden
        Drop("window still at floor 92: 0 ticks hidden", 5.4f, -251.3f, -8.5f, 0.5f, 0);
        Drop("window still at floor 92: 1 tick hidden", 5.4f, -251.3f, -8.5f, 0.5f, 1);
        Drop("window still at floor 92: 2 ticks hidden", 5.4f, -251.3f, -8.5f, 0.5f, 2);
        Build(126);
        Drop("0.724 above the surface (at rest)", 5.4f, -252.0f + 0.724f, -8.5f);
        Drop("0.70 above (2 cm inside)", 5.4f, -252.0f + 0.70f, -8.5f);
        Drop("0.74 above", 5.4f, -252.0f + 0.74f, -8.5f);
        Drop("1.0 above", 5.4f, -252.0f + 1.0f, -8.5f);
        return 0;
    }
    std::printf("W: the console log: the event forced in the first area (Section Upper) on floor 2\n");
    Case("ILLUSIONS forced on floor 2", Section::Upper, 20261203, ACT_ILLUSIONS, 2);
    Case("ILLUSIONS_2 forced on floor 2", Section::Upper, 20261203, ACT_ILLUSIONS_2, 2);
    std::printf("R: the right case: the second area, the floors CreateMap gives the events\n");
    Case("ILLUSIONS (CreateMap)", Section::Second, 20261203, ACT_ILLUSIONS, 0);
    Case("ILLUSIONS_2 (CreateMap)", Section::Second, 20261203, ACT_ILLUSIONS_2, 0);
    Case("ILLUSIONS (CreateMap, seed 2)", Section::Second, 12345, ACT_ILLUSIONS, 0);
    Case("ILLUSIONS_2 (CreateMap, seed 2)", Section::Second, 12345, ACT_ILLUSIONS_2, 0);
    return 0;
}
'''


def main():
    with tempfile.TemporaryDirectory(prefix='pickcost54_') as tmp:
        tmp = Path(tmp)
        print('converting the rooms ...', flush=True)
        n = base.dump_rooms(tmp / 'rooms.txt')
        print(f'{n} meshes', flush=True)
        (tmp / 'h.cpp').write_text(PRELUDE + REPORT)
        src = base.SRC
        sources = [src / 'engine/collision/world.cpp', src / 'engine/collision/collision.cpp',
                   src / 'engine/collision/mesh_collider.cpp', src / 'engine/scene/scene.cpp',
                   src / 'game/floor_placement.cpp', src / 'game/generation.cpp', src / 'game/act.cpp',
                   src / 'game/events/event_debug.cpp', src / 'core/blitz_primitives.cpp']
        extra = sorted(str(p) for p in (src / 'engine/scene').glob('*.cpp') if p.name != 'scene.cpp')
        extra += [str(src / 'engine/anim/anim_instance.cpp')]
        exe = tmp / 'h'
        cmd = [base.CXX, '-std=c++17', '-O2', '-ffp-contract=off', f'-I{src}', f'-I{ROOT}/third_party/vitaGL/source',
               f'-I{ROOT}/reference/vita/vita-headers/include', f'-I{ROOT}/reference/vita/vitaShaRK/source',
               str(tmp / 'h.cpp')] + [str(s) for s in sources] + extra + ['-Wl,--unresolved-symbols=ignore-all', '-o', str(exe)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            print(r.stderr[-6000:])
            return 1
        out = subprocess.run([str(exe), str(tmp / 'rooms.txt')] + (['elevator'] if len(sys.argv) > 1 and sys.argv[1] == 'elevator' else []), capture_output=True, text=True)
        print(out.stdout)
        print(out.stderr[-2000:])
        return out.returncode


if __name__ == '__main__':
    sys.exit(main())
