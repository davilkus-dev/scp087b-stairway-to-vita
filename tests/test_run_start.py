"""Post-port fix A1 (D-160 item 1): every run starts facing down the corridor, as the first run after a launch does.

The real src/game/run_start.h is compiled for the host with the real src/engine/scene (the game has no PC build, D-110, so
this is a throwaway harness written to a temporary directory; nothing here ran on a Vita). The harness keeps ONE collider
entity alive, as game::Run does, and for each section: starts a run, records the collider's pitch / yaw / roll (and its
position) as IEEE bit patterns, then plays the part of the game (turns the collider by arbitrary angles, as mouse look
and the endings do, game.bb:1931, 4503), starts the next run on the same entity and compares. The first run of a launch
is the reference: a collider that has never turned.

The control is the old code, the bare `TurnEntity collider, 0, -90, 0` of game.bb:806 without the reset: it must give a
DIFFERENT yaw on the second run, otherwise the test would not prove anything.
"""
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SOURCES = ['engine/scene/scene.cpp', 'engine/scene/brush.cpp', 'engine/scene/camera.cpp', 'engine/scene/frustum.cpp',
           'engine/anim/anim_instance.cpp', 'engine/anim/skin_model.cpp', 'engine/assets/mesh_entry.cpp']

HARNESS = r'''
#include "engine/scene/scene.h"
#include "game/run_start.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
using namespace game;
static unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static void Report(const char *tag, scene::Scene &s, scene::EntityId c, bool legacy) {
    std::printf("%s %d %08x %08x %08x %08x %08x %08x\n", tag, legacy ? 1 : 0, bits(s.EntityPitch(c)), bits(s.EntityYaw(c)),
                bits(s.EntityRoll(c)), bits(s.EntityX(c)), bits(s.EntityY(c)), bits(s.EntityZ(c)));
}
// The run start of the code before D-160: no reset before the turn (game.bb:805-823 as it was ported).
static void LegacyStart(scene::Scene &s, scene::EntityId c, Section sec) {
    s.EntityType(c, hit_map);
    s.PositionEntity(c, kStartX, -1.0f, kStartZ);
    s.TurnEntity(c, 0.0f, -90.0f, 0.0f);
    s.EntityType(c, hit_player);
    if (IsLowerSector(sec)) s.PositionEntity(c, kLowerX, kLowerY, kLowerZ);
    if (IsSecondArea(sec)) {
        s.PositionEntity(c, kSecondX, kSecondY, kSecondZ);
        s.MoveEntity(c, 0.0f, 0.1f, 0.0f);
        s.RotateEntity(c, 0.0f, -90.0f, 0.0f);
    }
}
int main() {
    const Section secs[3] = {Section::Upper, Section::Lower, Section::Second};
    for (int legacy = 0; legacy < 2; ++legacy) {
        scene::Scene s;
        const scene::EntityId c = s.CreatePivot();
        bool a = false, b = false;
        // run 1 of the launch, then for every section three more runs, with the player turning in between
        for (int run = 0; run < 12; ++run) {
            const Section sec = secs[run % 3];
            if (legacy) LegacyStart(s, c, sec); else PlaceColliderAtRunStart(s, c, sec, -1.0f, a, b);
            char tag[16];
            std::snprintf(tag, sizeof tag, "run%d_%d", run, static_cast<int>(sec));
            Report(tag, s, c, legacy);
            // play: mouse look turns (1931), an ending turns by 180 (4503), a death shakes the roll
            s.TurnEntity(c, 0.0f, 37.25f * (run + 1), 0.0f);
            s.TurnEntity(c, 0.0f, 180.0f, 0.0f);
            s.RotateEntity(c, 0.0f, s.EntityYaw(c) + 11.5f, 0.0f);
        }
    }
    // D-198: the world of a new run after an ending, an ambient sound, a radio (with a child) and a spider
    scene::Scene s;
    const scene::EntityId cam = s.CreateCamera(), col = s.CreatePivot(), em = s.CreatePivot(), vig = s.CreateSprite(cam);
    s.CameraRange(cam, 0.001f, 30.0f);
    s.CameraFogColor(cam, 255.0f, 255.0f, 255.0f);
    s.PositionEntity(em, 3.0f, -90.0f, -7.0f);
    const scene::EntityId radio = s.CreatePivot(), child = s.CreatePivot(radio), spider = s.CreatePivot();
    int heard = 0;
    const int freed = FreeEntitiesExcept(s, {cam, col, em, vig}, [&](scene::EntityId) { ++heard; });
    ResetCameraAndEmitterAtRunStart(s, cam, em);
    const scene::CameraSettings &cs = *s.Camera(cam);
    std::printf("world 0 %d %d %d %d %g %g %g %g %g\n", freed, heard, s.EntityCount(),
                s.Alive(radio) + s.Alive(child) + s.Alive(spider), cs.farRange, cs.fogColor[0],
                s.EntityX(em), s.EntityY(em), s.EntityZ(em));
    return 0;
}
'''


def f(h):
    return struct.unpack('<f', struct.pack('<I', int(h, 16)))[0]


@unittest.skipUnless(CXX, 'no host C++ compiler')
class TestRunStart(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        d = Path(cls.tmp.name)
        (d / 'h.cpp').write_text(HARNESS)
        exe = d / 'h'
        cmd = [CXX, '-std=c++17', '-ffp-contract=off', f'-I{SRC}', str(d / 'h.cpp')] + [str(SRC / s) for s in SOURCES] + \
              ['-o', str(exe)]
        subprocess.run(cmd, check=True, capture_output=True, text=True)
        out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
        cls.rows = {}
        for line in out.splitlines():
            tag, legacy, *vals = line.split()
            cls.rows[(int(legacy), tag)] = vals

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def runs(self, legacy, section):
        return [self.rows[(legacy, f'run{r}_{section}')] for r in range(12) if r % 3 == section]

    def test_every_run_equals_the_first_run_of_its_section(self):
        # Each section's first run happens after earlier runs of other sections in this harness (run 0 alone is the
        # collider that never turned), so compare against the very first run of the launch for the same rotation.
        first = self.rows[(0, 'run0_0')]
        for section in range(3):
            for k, vals in enumerate(self.runs(0, section)):
                self.assertEqual(vals[:3], first[:3], f'section {section} run {k}: pitch/yaw/roll bits')

    def test_first_run_faces_down_the_corridor(self):
        pitch, yaw, roll = (f(v) for v in self.rows[(0, 'run0_0')][:3])
        self.assertAlmostEqual(yaw, -90.0, places=3)
        self.assertAlmostEqual(abs(pitch), 0.0, places=5)
        self.assertAlmostEqual(abs(roll), 0.0, places=5)

    def test_positions_are_the_originals(self):
        want = {0: (-2.5, -1.0, -0.5), 1: (7.7, -98.5, -13.0), 2: (0.5, -280.4, -0.5)}
        for section, pos in want.items():
            for vals in self.runs(0, section):
                for got, w in zip((f(v) for v in vals[3:]), pos):
                    self.assertAlmostEqual(got, w, places=3)

    def test_the_world_of_a_new_run_is_that_of_a_new_launch(self):
        freed, heard, left, stale, far, fog, *emitter = (float(v) for v in self.rows[(0, 'world')])
        self.assertEqual((freed, heard, left, stale), (2, 2, 4, 0), 'radio and spider freed, the four kept')
        self.assertEqual((far, fog, emitter), (10.0, 0.0, [0.0, 0.0, 0.0]))

    def test_control_the_old_code_drifts(self):
        first = self.rows[(1, 'run0_0')]
        later = [self.rows[(1, f'run{r}_{r % 3}')] for r in range(3, 12) if r % 3 != 2]  # Second sets -90 itself
        self.assertTrue(later)
        self.assertTrue(any(v[1] != first[1] for v in later), 'the control must show the bug')


if __name__ == '__main__':
    unittest.main()
