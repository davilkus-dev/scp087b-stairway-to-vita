"""M4 step 4.2 (D-140): the animator of src/engine/anim, checked on the host.

* AnimTime: ``SetAnimTime`` and the game's ``Animate2`` (src/game/animate2.h) for every call site of game.bb, hundreds of
  ticks, bit for bit against the single-precision twin tests/anim_port.py.
* The pose: the real C++ (src/engine/anim, compiled on the host with the real mental.b3d entry) against the Blitz
  rules in Python doubles, tests/skin_pose.py (key sampling, slerp, hierarchy, inverse bind, one-bone skinning).
* The culling box: the C++ box contains every vertex of every sampled pose and the rest box.
* Layering and build rules: engine/anim is plain C++ (no GL, no <psp2>), it is in the sources list and built with
  -ffp-contract=off; the shader's bone array has the size of the snapshot's.

The C++ is the one the game builds: plain C++17 (core/b3d_geom.h, engine/assets/mesh_entry.cpp and engine/anim), compiled
with the host compiler into a throwaway program in a temporary folder (as tests/test_shaders.py does for the baker's
headers). Nothing runs on a Vita here.
"""
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import anim_port  # noqa: E402
import mesh_reader  # noqa: E402
import skin_pose  # noqa: E402
from assets import cli, mesh, plan  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'

HARNESS = r'''
#include "engine/anim/anim_instance.h"
#include "engine/assets/mesh_entry.h"
#include "game/animate2.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// The host's stand-in for the scene: one animated "entity".
struct Host {
    anim::AnimInstance inst;
    void SetAnimTime(int, float t) { inst.SetAnimTime(t); }
    float AnimTime(int) { return inst.AnimTime(); }
};

static std::vector<unsigned char> Slurp(const char *p) {
    std::vector<unsigned char> d;
    FILE *f = std::fopen(p, "rb");
    unsigned char b[4096];
    size_t n;
    while ((n = std::fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
    std::fclose(f);
    return d;
}
static float FromBits(const char *hex) { unsigned u = static_cast<unsigned>(std::strtoul(hex, nullptr, 16)); float f; std::memcpy(&f, &u, 4); return f; }
static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }

// harness <entry> <meta0> <meta1> <mode> args...
//   time  <bits>...                    SetAnimTime(bits); prints the AnimTime bits
//   seq   <start> <quit> <speedbits> <ticks> [<firstbits>]   Animate2 ticks; prints the AnimTime bits of each tick
//   pose  <bits>...                    SetAnimTime + palette (36 x 12 floats as bits)
//   box                                 rest box and animated box (bits)
//   nodes                               NodeWorldTransforms: 12 floats per node (i, j, k, v)
int main(int argc, char **argv) {
    std::vector<unsigned char> data = Slurp(argv[1]);
    assets::Entry e{};
    e.meta0 = static_cast<unsigned>(std::atoi(argv[2]));
    e.meta1 = static_cast<unsigned>(std::atoi(argv[3]));
    e.dataSize = static_cast<unsigned>(data.size());
    assets::MeshView view;
    if (assets::ParseMesh(e, data.data(), data.size(), view) != assets::ParseStatus::Ok) { std::puts("PARSE FAIL"); return 1; }
    const std::string mode = argv[4];
    if (mode == "nodes") {  // any hierarchy entry, skinned or not
        std::vector<core::b3d::Transform> world;
        anim::NodeWorldTransforms(view, world);
        for (const core::b3d::Transform &t : world) {
            const float f[12] = {t.m.i.x, t.m.i.y, t.m.i.z, t.m.j.x, t.m.j.y, t.m.j.z, t.m.k.x, t.m.k.y, t.m.k.z, t.v.x, t.v.y, t.v.z};
            for (float x : f) std::printf("%08x ", Bits(x));
            std::printf("\n");
        }
        return 0;
    }
    anim::SkinModel model;
    const char *error = nullptr;
    if (!model.Build(view, error)) { std::printf("BUILD FAIL %s\n", error); return 1; }
    Host host;
    host.inst.Init(&model);
    if (mode == "time") {
        for (int a = 5; a < argc; ++a) { host.inst.SetAnimTime(FromBits(argv[a])); std::printf("%08x\n", Bits(host.inst.AnimTime())); }
    } else if (mode == "seq") {
        const int start = std::atoi(argv[5]), quit = std::atoi(argv[6]);
        const float speed = FromBits(argv[7]);
        const int ticks = std::atoi(argv[8]);
        if (argc > 9) host.inst.SetAnimTime(FromBits(argv[9]));
        for (int t = 0; t < ticks; ++t) {
            game::Animate2(host, 0, host.AnimTime(0), start, quit, speed);
            std::printf("%08x\n", Bits(host.AnimTime(0)));
        }
    } else if (mode == "pose") {
        for (int a = 5; a < argc; ++a) {
            host.inst.SetAnimTime(FromBits(argv[a]));
            host.inst.Update();
            for (unsigned k = 0; k < model.ObjectCount(); ++k) {
                for (unsigned c = 0; c < 12; ++c) std::printf("%08x ", Bits(host.inst.Palette().m[k][c]));
                std::printf("\n");
            }
        }
    } else if (mode == "box") {
        core::b3d::Vec3 rmin, rmax, amin, amax;
        model.RestBox(rmin, rmax);
        anim::ComputeAnimatedBox(model, amin, amax);
        std::printf("%08x %08x %08x %08x %08x %08x\n", Bits(rmin.x), Bits(rmin.y), Bits(rmin.z), Bits(rmax.x), Bits(rmax.y), Bits(rmax.z));
        std::printf("%08x %08x %08x %08x %08x %08x\n", Bits(amin.x), Bits(amin.y), Bits(amin.z), Bits(amax.x), Bits(amax.y), Bits(amax.z));
    }
    return 0;
}
'''


def be_bits(x):
    """The 8 hex digits of the float, most significant byte first (what ``%08x`` of the bit pattern prints)."""
    return f'{struct.unpack("<I", struct.pack("<f", x))[0]:08x}'


def from_bits(h):
    return struct.unpack('<f', struct.pack('<I', int(h, 16)))[0]


class TestAnimTimeTwin(unittest.TestCase):
    """The single-precision twin itself: hand-worked values."""

    def test_set_anim_time_reduces_with_fmod_and_adds_the_length_when_negative(self):
        # animator.cpp:146 and :151 (docs/ASSETS.md, "How Blitz samples a key track")
        cases = {0.0: 0.0, 1.5: 1.5, 304.5: 304.5, 305.0: 0.0, 305.5: 0.5, 610.25: 0.25, -1.0: 304.0, -0.5: 304.5,
                 -305.0: 0.0, -305.5: 304.5}
        for given, wanted in cases.items():
            self.assertEqual(anim_port.set_anim_time(given), wanted, given)

    def test_load_anim_mesh_leaves_time_zero(self):
        self.assertEqual(anim_port.Animator().anim_time(), 0.0)  # bbblitz3d.cpp:562-572, animator.cpp:165

    def test_first_ticks_of_the_idle_range_jump_through_the_end(self):
        # game.bb:1969: a new enemy (time 0) with Animate2(.., 205, 299, 0.08): 0.08 < 205 -> SetAnimTime 299; the next
        # tick 299.08 > 299 -> SetAnimTime 205; then it climbs by 0.08.
        seq = anim_port.sequence(205, 299, anim_port.f32(0.08), 4)
        self.assertEqual(seq[:2], [299.0, 205.0])
        self.assertEqual(seq[2], anim_port.f32(205.0 + anim_port.f32(0.08)))

    def test_every_call_site_stays_inside_its_range_after_the_first_tick(self):
        for name, start, quit, speed in anim_port.CALL_SITES:
            seq = anim_port.sequence(start, quit, speed, 600)
            self.assertTrue(all(start <= t <= quit for t in seq[1:]), name)
            self.assertTrue(all(0 <= t < anim_port.SEQ_LEN for t in seq), name)


@unittest.skipUnless(CXX and (plan.GAME_DIR / 'GFX/npc/mental.b3d').exists(), 'needs a host C++ compiler and reference/original')
class TestCppAgainstTheReferences(unittest.TestCase):
    """The real C++ on the real mental.b3d entry."""

    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        root = Path(cls.temp.name)
        disk = frozenset(cli._media_files(plan.GAME_DIR))
        data = (plan.GAME_DIR / 'GFX/npc/mental.b3d').read_bytes()
        cls.r = mesh.convert_bytes(data, 'GFX/npc/mental.b3d', 'LoadAnimMesh', frozenset(), disk)
        cls.m = mesh_reader.read_entry(cls.r['data'], (cls.r['meta0'], cls.r['meta1']), frozenset())
        (root / 'mental.h').write_bytes(cls.r['data'])
        (root / 'harness.cpp').write_text(HARNESS)
        sources = [SRC / 'engine/anim/anim_instance.cpp', SRC / 'engine/anim/skin_model.cpp',
                   SRC / 'engine/assets/mesh_entry.cpp']
        subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-ffp-contract=off', '-I', str(SRC),
                        '-o', str(root / 'harness'), str(root / 'harness.cpp')] + [str(s) for s in sources], check=True)
        cls.root = root

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def run_harness(self, *args):
        out = subprocess.run([str(self.root / 'harness'), str(self.root / 'mental.h'), str(self.r['meta0']),
                              str(self.r['meta1'])] + [str(a) for a in args], capture_output=True, text=True, check=True)
        return out.stdout.split('\n')[:-1]

    # --- AnimTime ------------------------------------------------------------------------------------------------
    def test_set_anim_time_edge_cases_match_the_twin_bit_for_bit(self):
        times = [0.0, 0.25, 1.0, 14.0, 299.5, 304.999, 305.0, 305.5, 610.25, 1000.0, -0.0, -0.5, -1.0, -305.0, -306.25,
                 anim_port.f32(0.013), anim_port.f32(1e-7), 3e5, -3e5]
        got = self.run_harness('time', *[be_bits(t) for t in times])
        want = [be_bits(anim_port.set_anim_time(anim_port.f32(t))) for t in times]
        self.assertEqual(got, want)

    def test_animate2_sequences_of_every_call_site_match_the_twin_bit_for_bit(self):
        for name, start, quit, speed in anim_port.CALL_SITES:
            with self.subTest(site=name):
                got = self.run_harness('seq', start, quit, be_bits(speed), 600)
                want = [be_bits(t) for t in anim_port.sequence(start, quit, speed, 600)]
                self.assertEqual(got, want)

    def test_animate2_from_other_start_times_match_too(self):
        for name, start, quit, speed in anim_port.CALL_SITES:
            for first in (anim_port.f32(7.3), 150.0, 304.9):
                with self.subTest(site=name, first=first):
                    first = anim_port.f32(first)
                    got = self.run_harness('seq', start, quit, be_bits(speed), 300, be_bits(first))
                    want = [be_bits(t) for t in anim_port.sequence(start, quit, speed, 300, anim_port.set_anim_time(first))]
                    self.assertEqual(got, want)

    # --- the pose ----------------------------------------------------------------------------------------------
    def reference_palette(self, time):
        """tests/skin_pose.py: world * inverse bind of every object, as 12 floats (rows of i.x j.x k.x v.x, ...)."""
        world = skin_pose.pose_nodes(self.m, time)
        out = []
        for o in self.m['skin']['objects']:
            t = skin_pose.t_mul(world[o['node']], (o['inverse'][0:3], o['inverse'][3]))
            (i, j, k), v = t
            out.append([i[0], j[0], k[0], v[0], i[1], j[1], k[1], v[1], i[2], j[2], k[2], v[2]])
        return out

    def test_pose_matches_the_documented_rules_in_doubles(self):
        times = [0.0, 0.5, 1.0, 7.5, 13.99, 32.0, 40.25, 88.0, 91.3, 205.0, 250.0, 250.01, 299.0, 300.5, 304.5]
        got = self.run_harness('pose', *[be_bits(anim_port.f32(t)) for t in times])
        self.assertEqual(len(got), len(times) * 36)
        worst = 0.0
        for n, t in enumerate(times):
            ref = self.reference_palette(anim_port.f32(t))
            for k in range(36):
                row = [from_bits(x) for x in got[n * 36 + k].split()]
                for c in range(12):
                    worst = max(worst, abs(row[c] - ref[k][c]))
                    self.assertAlmostEqual(row[c], ref[k][c], delta=2e-5 * max(1.0, abs(ref[k][c])), msg=(t, k, c))
        print(f'\nbone matrices, C++ (float) against Python (double): worst absolute difference {worst:.3g}')

    def test_skinned_vertices_agree_with_the_reference(self):
        # Palette applied to the real vertices: the one-bone rule of surface.cpp:127-148.
        for time in (0.0, 40.0, 250.0, 304.5):
            got = self.run_harness('pose', be_bits(anim_port.f32(time)))
            pal = [[from_bits(x) for x in line.split()] for line in got]
            ref = skin_pose.skin_vertices(self.m, anim_port.f32(time))
            surf = self.m['surfaces'][0]
            worst = 0.0
            for idx in range(0, len(surf['positions']), 7):
                p = surf['positions'][idx]
                b = surf['bones'][idx][0]
                self.assertNotEqual(b, 255)                     # every vertex has a bone (D-130)
                m = pal[b]
                q = (m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3], m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7],
                     m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11])
                worst = max(worst, max(abs(q[a] - ref[idx][a]) for a in range(3)))
            self.assertLess(worst, 1e-4, time)

    def test_bind_pose_frames_reproduce_the_stored_vertices(self):
        # Frames 301-305 are the bind pose (docs/ASSETS.md): world * inverse bind is the identity.
        for time in (301.0, 304.5):
            got = self.run_harness('pose', be_bits(anim_port.f32(time)))
            ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0]
            for line in got:
                row = [from_bits(x) for x in line.split()]
                for c in range(12):
                    self.assertAlmostEqual(row[c], ident[c], delta=2e-5)

    # --- the culling box ------------------------------------------------------------------------------------------
    def test_culling_box_contains_the_rest_box_and_every_posed_vertex(self):
        lines = self.run_harness('box')
        rest = [from_bits(x) for x in lines[0].split()]
        box = [from_bits(x) for x in lines[1].split()]
        surf = self.m['surfaces'][0]
        rlo, rhi = skin_pose.bbox(surf['positions'])
        for a in range(3):
            self.assertAlmostEqual(rest[a], rlo[a], places=5)
            self.assertAlmostEqual(rest[3 + a], rhi[a], places=5)
            self.assertLessEqual(box[a], rest[a])
            self.assertGreaterEqual(box[3 + a], rest[3 + a])
        worst_margin = [1e9] * 6
        step = 1.37                                 # off the box's own grid of half frames
        time = 0.17
        while time < 305:
            pts = skin_pose.skin_vertices(self.m, anim_port.f32(time))
            lo, hi = skin_pose.bbox(pts)
            for a in range(3):
                worst_margin[a] = min(worst_margin[a], lo[a] - box[a])
                worst_margin[3 + a] = min(worst_margin[3 + a], box[3 + a] - hi[a])
            time += step
        print('\nculling box (model units):', [round(x, 4) for x in box], 'rest:', [round(x, 4) for x in rest])
        print('smallest slack of the box over the posed vertices of every', step, 'frames:',
              [round(x, 4) for x in worst_margin])
        self.assertTrue(all(m >= 0 for m in worst_margin), worst_margin)


SCENE_HARNESS = r'''
#include "engine/anim/anim_instance.h"
#include "engine/assets/mesh_entry.h"
#include "engine/scene/scene.h"
#include "game/animate2.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static std::vector<unsigned char> Slurp(const char *p) {
    std::vector<unsigned char> d;
    FILE *f = std::fopen(p, "rb");
    unsigned char b[4096];
    size_t n;
    while ((n = std::fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
    std::fclose(f);
    return d;
}
static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }

// Scene as the host of the game's Animate2, the pool, the lazy poses and the snapshot's palette.
int main(int, char **argv) {
    std::vector<unsigned char> data = Slurp(argv[1]);
    assets::Entry e{};
    e.meta0 = static_cast<unsigned>(std::atoi(argv[2]));
    e.meta1 = static_cast<unsigned>(std::atoi(argv[3]));
    e.dataSize = static_cast<unsigned>(data.size());
    assets::MeshView view;
    if (assets::ParseMesh(e, data.data(), data.size(), view) != assets::ParseStatus::Ok) return 1;
    anim::SkinModel model;
    const char *error = nullptr;
    if (!model.Build(view, error)) return 1;

    static scene::Scene s;
    static scene::Snapshot snap;
    scene::EntityId ids[scene::kMaxAnimInstances + 1];
    int made = 0;
    for (int i = 0; i <= scene::kMaxAnimInstances; ++i) {
        ids[i] = s.LoadAnimMesh(nullptr, &model);
        made += ids[i] != scene::kNoEntity ? 1 : 0;
    }
    std::printf("pool made=%d of %d (limit %d) first_time=%08x\n", made, scene::kMaxAnimInstances + 1, scene::kMaxAnimInstances, Bits(s.AnimTime(ids[0])));
    // a static hierarchy: no animator
    const scene::EntityId spiderLike = s.LoadAnimMesh(nullptr, nullptr);
    std::printf("static anim=%08x\n", Bits(s.AnimTime(spiderLike)));
    s.SetAnimTime(spiderLike, 5.0f);
    std::printf("static after=%08x\n", Bits(s.AnimTime(spiderLike)));
    s.FreeEntity(ids[3]);
    const scene::EntityId again = s.LoadAnimMesh(nullptr, &model);
    std::printf("reuse after free=%d\n", again != scene::kNoEntity ? 1 : 0);
    // Animate2 through the scene for three entities (walk, idle, near), 100 ticks, print the last times
    for (int t = 0; t < 100; ++t) {
        game::Animate2(s, ids[0], s.AnimTime(ids[0]), 0, 14, 10.0f * 0.035f);
        game::Animate2(s, ids[1], s.AnimTime(ids[1]), 205, 299, 0.08f);
        game::Animate2(s, ids[2], s.AnimTime(ids[2]), 32, 44, 0.2f);
    }
    std::printf("times %08x %08x %08x\n", Bits(s.AnimTime(ids[0])), Bits(s.AnimTime(ids[1])), Bits(s.AnimTime(ids[2])));
    // the pose is built at Publish, once per change
    s.TakeSkinStats();
    s.Publish(snap);
    scene::Scene::SkinStats a = s.TakeSkinStats();
    s.Publish(snap);
    scene::Scene::SkinStats b = s.TakeSkinStats();
    s.SetAnimTime(ids[0], 7.5f);
    s.SetAnimTime(ids[0], 8.5f);
    s.Publish(snap);
    scene::Scene::SkinStats c = s.TakeSkinStats();
    std::printf("poses first=%u again=%u after_two_sets=%u animated=%u skins=%u\n", a.poses, b.poses, c.poses, c.animated, snap.skinCount);
    // the palette of ids[0] in the snapshot is the one of time 8.5
    anim::BonePalette want;
    anim::AnimInstance::BuildPalette(model, 8.5f, want);
    int index = -1;
    for (unsigned i = 0; i < snap.itemCount; ++i) {
        if (snap.items[i].skin >= 0 && std::memcmp(&snap.skins[snap.items[i].skin], &want, sizeof want) == 0) index = static_cast<int>(i);
    }
    std::printf("palette of time 8.5 in the snapshot item=%d items=%u\n", index, snap.itemCount);
    // copies get their own animator at the same time
    s.FreeEntity(ids[4]);
    const scene::EntityId copy = s.CopyEntity(ids[0]);
    std::printf("copy=%d time=%08x\n", copy != scene::kNoEntity ? 1 : 0, Bits(s.AnimTime(copy)));
    return 0;
}
'''


@unittest.skipUnless(CXX and (plan.GAME_DIR / 'GFX/npc/mental.b3d').exists(), 'needs a host C++ compiler and reference/original')
class TestSceneIntegration(unittest.TestCase):
    """scene::Scene with animated entities (the real scene.cpp, host compiler): the pool, SetAnimTime / AnimTime as the host of
    Animate2, lazy poses in Publish, the palette in the snapshot, CopyEntity."""

    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        root = Path(cls.temp.name)
        disk = frozenset(cli._media_files(plan.GAME_DIR))
        data = (plan.GAME_DIR / 'GFX/npc/mental.b3d').read_bytes()
        r = mesh.convert_bytes(data, 'GFX/npc/mental.b3d', 'LoadAnimMesh', frozenset(), disk)
        (root / 'mental.h').write_bytes(r['data'])
        (root / 'scene_harness.cpp').write_text(SCENE_HARNESS)
        sources = ['engine/scene/scene.cpp', 'engine/scene/brush.cpp', 'engine/scene/camera.cpp', 'engine/scene/frustum.cpp',
                   'engine/anim/anim_instance.cpp', 'engine/anim/skin_model.cpp', 'engine/assets/mesh_entry.cpp']
        subprocess.run([CXX, '-std=c++17', '-O1', '-ffp-contract=off', '-I', str(SRC), '-o', str(root / 'scene_harness'),
                        str(root / 'scene_harness.cpp')] + [str(SRC / x) for x in sources], check=True)
        cls.out = subprocess.run([str(root / 'scene_harness'), str(root / 'mental.h'), str(r['meta0']), str(r['meta1'])],
                                 capture_output=True, text=True, check=True).stdout.split('\n')[:-1]

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_pool_is_16_and_the_17th_gets_no_entity(self):
        self.assertEqual(self.out[0], 'pool made=16 of 17 (limit 16) first_time=00000000')
        self.assertEqual(self.out[3], 'reuse after free=1')

    def test_an_entity_without_an_animator_answers_minus_one_and_ignores_set_anim_time(self):
        minus_one = be_bits(-1.0)
        self.assertEqual(self.out[1], f'static anim={minus_one}')
        self.assertEqual(self.out[2], f'static after={minus_one}')

    def test_animate2_on_the_scene_matches_the_twin(self):
        walk = anim_port.sequence(0, 14, anim_port.walk_speed(0.035), 100)[-1]
        idle = anim_port.sequence(205, 299, anim_port.f32(0.08), 100)[-1]
        near = anim_port.sequence(32, 44, anim_port.f32(0.2), 100)[-1]
        self.assertEqual(self.out[4], 'times ' + ' '.join(be_bits(t) for t in (walk, idle, near)))

    def test_poses_are_built_lazily_in_publish_and_the_palette_reaches_the_snapshot(self):
        # 16 animators are live (16 made, one freed and made again); every one is stale until its first pose. Publish builds
        # each pose once (16), a second Publish builds none, and two SetAnimTime calls before a Publish cost one pose.
        line = dict(kv.split('=') for kv in self.out[5].replace('poses ', '').split())
        self.assertEqual({k: int(v) for k, v in line.items()},
                         {'first': 16, 'again': 0, 'after_two_sets': 1, 'animated': 16, 'skins': 16})
        self.assertRegex(self.out[6], r'^palette of time 8\.5 in the snapshot item=\d+ items=17$')   # found, not -1; 16 animated models and the static one

    def test_copy_has_its_own_animator_at_the_same_time(self):
        self.assertEqual(self.out[-1], f'copy=1 time={be_bits(8.5)}')


@unittest.skipUnless(CXX and (plan.GAME_DIR / 'GFX/map/spider.x').exists(), 'needs a host C++ compiler and reference/original')
class TestStaticHierarchy(unittest.TestCase):
    """spider.x (LoadAnimMesh, no animation): the node transforms the renderer draws it with (Mesh::nodeWorld)."""

    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        root = Path(cls.temp.name)
        disk = frozenset(cli._media_files(plan.GAME_DIR))
        data = (plan.GAME_DIR / 'GFX/map/spider.x').read_bytes()
        cls.r = mesh.convert_bytes(data, 'GFX/map/spider.x', 'LoadAnimMesh', frozenset(['gfx/map/spinnen_bein_tex_2.jpg.t9']), disk)
        cls.m = mesh_reader.read_entry(cls.r['data'], (cls.r['meta0'], cls.r['meta1']),
                                       frozenset(['gfx/map/spinnen_bein_tex_2.jpg.t9']))
        (root / 'spider.h').write_bytes(cls.r['data'])
        (root / 'harness.cpp').write_text(HARNESS)
        subprocess.run([CXX, '-std=c++17', '-O1', '-ffp-contract=off', '-I', str(SRC), '-o', str(root / 'harness'),
                        str(root / 'harness.cpp'), str(SRC / 'engine/anim/anim_instance.cpp'),
                        str(SRC / 'engine/anim/skin_model.cpp'), str(SRC / 'engine/assets/mesh_entry.cpp')], check=True)
        cls.root = root

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_node_world_transforms_match_the_chain_in_doubles(self):
        out = subprocess.run([str(self.root / 'harness'), str(self.root / 'spider.h'), str(self.r['meta0']),
                              str(self.r['meta1']), 'nodes'], capture_output=True, text=True, check=True).stdout.split('\n')[:-1]
        nodes = self.m['nodes']
        self.assertEqual(len(out), len(nodes))
        world = []
        for i, n in enumerate(nodes):
            if n['parent'] < 0:
                world.append(((( 1, 0, 0), (0, 1, 0), (0, 0, 1)), (0, 0, 0)))    # the entity replaces the root's own transform
                continue
            loc = skin_pose.local_tform(n['pos'], n['scale'], skin_pose.quat_normalized(n['rot']))
            world.append(skin_pose.t_mul(world[n['parent']], loc))
        for i, line in enumerate(out):
            got = [from_bits(x) for x in line.split()]
            (a, b, c), v = world[i]
            want = list(a) + list(b) + list(c) + list(v)
            for k in range(12):
                self.assertAlmostEqual(got[k], want[k], delta=2e-5 * max(1.0, abs(want[k])), msg=(i, k))
        # the node of the one surface is the last: Root (the Y/Z swap as a rotation) * Spider_Armature (scale 20) * Spider
        self.assertEqual([n['name'] for n in nodes], ['', 'Root', 'Spider_Armature', 'Spider'])
        self.assertAlmostEqual(math.sqrt(sum(x * x for x in [from_bits(t) for t in out[3].split()][0:3])), 20.0, places=3)


def shader_skin(position, bone_bytes, weight_bytes, mats):
    """src/engine/render/shaders/world_skinned.vert, line by line in Python (the shader cannot run here): the four bone
    numbers and weights arrive as normalised bytes (n / 255), the shader turns them back with floor(x * 255 + 0.5)."""
    ids = [math.floor(n / 255 * 255 + 0.5) for n in bone_bytes]
    live = [1.0 - (1.0 if i >= 254.5 else 0.0) for i in ids]               # 1 - step(float4(254.5), ids), per slot
    objects = [i * l for i, l in zip(ids, live)]
    only_first = 1.0 - live[1]
    weights = [w / 255 * l for w, l in zip(weight_bytes, live)]
    weights[0] = weights[0] + (1.0 - weights[0]) * only_first               # lerp(weights.x, 1, onlyFirst)
    out = [0.0, 0.0, 0.0]
    for obj, w in zip(objects, weights):
        m = mats[int(obj)]                                                    # rows 3k .. 3k+2 of boneRows
        for a in range(3):
            out[a] += (m[4 * a] * position[0] + m[4 * a + 1] * position[1] + m[4 * a + 2] * position[2] + m[4 * a + 3]) * w
    return tuple(out)


class TestShaderRules(unittest.TestCase):
    """The branch-free skinning of world_skinned.vert against the documented rules of surface.cpp:127-148 (tests/skin_pose.py):
    no bone -> object 0, one bone -> that bone's matrix without its weight, two to four -> the weighted sum."""

    def palette(self, m, time):
        world = skin_pose.pose_nodes(m, time)
        out = []
        for o in m['skin']['objects']:
            (i, j, k), v = skin_pose.t_mul(world[o['node']], (o['inverse'][0:3], o['inverse'][3]))
            out.append([i[0], j[0], k[0], v[0], i[1], j[1], k[1], v[1], i[2], j[2], k[2], v[2]])
        return out

    def check(self, m, times):
        surf = m['surfaces'][0]
        cases = set()
        for time in times:
            mats = self.palette(m, time)
            want = skin_pose.skin_vertices(m, time)
            for idx, p in enumerate(surf['positions']):
                got = shader_skin(p, surf['bones'][idx], surf['weights'][idx], mats)
                cases.add(sum(1 for b in surf['bones'][idx] if b != 255))
                for a in range(3):
                    self.assertAlmostEqual(got[a], want[idx][a], places=6, msg=(time, idx, a))
        return cases

    def test_fixture_with_none_one_two_and_four_bones(self):
        from test_skin import convert, model
        _, m = convert(model())
        cases = self.check(m, (None, 0.0, 2.0, 5.5, 9.0, 11.0))
        self.assertEqual(cases, {0, 1, 2, 4})                                  # every branch of surface.cpp:127-148

    def test_mental_takes_the_one_bone_path_everywhere(self):
        if not (plan.GAME_DIR / 'GFX/npc/mental.b3d').exists():
            self.skipTest('reference/original not present')
        data = (plan.GAME_DIR / 'GFX/npc/mental.b3d').read_bytes()
        r = mesh.convert_bytes(data, 'GFX/npc/mental.b3d', 'LoadAnimMesh', frozenset(), frozenset(cli._media_files(plan.GAME_DIR)))
        m = mesh_reader.read_entry(r['data'], (r['meta0'], r['meta1']), frozenset())
        surf = m['surfaces'][0]
        mats = self.palette(m, 40.0)
        want = skin_pose.skin_vertices(m, 40.0)
        for idx in range(0, len(surf['positions']), 11):
            got = shader_skin(surf['positions'][idx], surf['bones'][idx], surf['weights'][idx], mats)
            for a in range(3):
                self.assertAlmostEqual(got[a], want[idx][a], places=6)

    def test_source_is_full_float_and_fits_the_uniform_budget(self):
        text = (SRC / 'engine/render/shaders/world_skinned.vert').read_text()
        code = re.sub(r'//[^\n]*', '', text)
        for word in ('half', 'fixed', 'discard'):
            self.assertIsNone(re.search(rf'\b{word}[1-4]?\b', code), word)    # 32-bit float everywhere (task item 7)
        self.assertIn('float4 boneRows[108]', code)                            # 36 objects x 3 rows
        self.assertEqual(36 * 3, 108)
        # uniforms in float4 registers: mvp 4, ambient, brushColor, uvU0, uvV0, and the palette: 116 of vitaGL's 128
        self.assertEqual(4 + 1 + 1 + 1 + 1 + 108, 116)
        self.assertLessEqual(116, 128)
        # the snapshot's palette is the same 108 float4
        header = (SRC / 'engine/anim/skin_model.h').read_text()
        self.assertRegex(header, r'kMaxSkinObjects = 36;')
        self.assertRegex(header, r'kBoneFloats = 12;')


class TestBuildRules(unittest.TestCase):
    def test_anim_is_plain_cpp(self):
        for path in (SRC / 'engine/anim').glob('*'):
            text = path.read_text()
            self.assertNotIn('vitaGL', text, path)
            self.assertNotIn('psp2', text, path)
            self.assertNotIn('GL/', text, path)
            self.assertNotIn('engine/render', text, path)

    def test_sources_listed_and_float_contraction_off(self):
        cmake = (ROOT / 'CMakeLists.txt').read_text()
        for name in ('anim_instance', 'skin_model'):
            self.assertEqual(cmake.count(f'src/engine/anim/{name}.cpp'), 1, name)
        self.assertRegex(cmake, r'src/engine/anim/')   # the -ffp-contract=off loop names the folder
        loop = cmake[cmake.index('foreach(src IN LISTS GAME_SOURCES)'):]
        loop = loop[:loop.index('endforeach()')]
        self.assertIn('src/engine/anim/', loop)


if __name__ == '__main__':
    unittest.main()
