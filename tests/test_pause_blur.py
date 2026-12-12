"""Post-port fix batch 2 (D-171), the pause screen's blur: the policy in src/game/pause_blur.h and its wiring.

Three kinds of check, all of them host-side (D-110):
  1. The feedback MODEL: why a still picture builds up on the PC and not with exact sampling. A one-dimensional model of
     the pause loop (history blended over the frozen world at 0.97, then copied back, 8-bit rounding) against a sharp
     edge: with exact 1:1 sampling it never changes (a fixed point); with Blitz3D's half-texel bilinear sampling the edge
     smears and moves for about 100 passes and then stops. The numbers are the evidence quoted in D-171.
  2. The POLICY, compiled for the host with the REAL `BlurByState` of src/game/player_loop.h behind the run's adaptor:
     the cap of the build-up passes, the ramp after a resume, the original's own `BlurTimer` counting untouched, and the
     original's power coming back as soon as anything else owns the blur (an event, the death blur).
  3. TEXT checks that keep the Vita-only wiring (run.cpp, the scene and the renderer) in step with D-171.
"""
import re
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


# --- 1. the model of the feedback ----------------------------------------------------------------------------------

def feedback(passes, half_texel, power=0.97, width=400, edge=200):
    """The pause loop on one row: a still world with a 0 -> 255 edge, the history starts as the world.
    Each pass: shown = world * (1 - power) + sample(history) * power, rounded to 8 bits; history = shown (the copy of
    the back buffer, taken before the texts). `sample` is exact (the texel under the pixel) or half a texel to the left
    with bilinear filtering (the average of the texel to the left and the texel itself), the edge clamped."""
    world = [0] * edge + [255] * (width - edge)
    history = list(world)
    rows = {}
    for n in range(1, passes + 1):
        shown = []
        for i in range(width):
            sample = (history[max(i - 1, 0)] + history[i]) / 2.0 if half_texel else history[i]
            shown.append(int(world[i] * (1.0 - power) + sample * power + 0.5))
        history = shown
        rows[n] = shown
    return rows


def edge_width_and_shift(row, edge=200):
    """The 10-90 % rise width in pixels and how far the 50 % crossing moved from the true edge."""
    first = lambda level: next(i for i, v in enumerate(row) if v >= level)  # noqa: E731
    return first(229.5) - first(25.5), first(127.5) - edge


class FeedbackModel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.exact = feedback(300, False)
        cls.half = feedback(300, True)

    def test_exact_sampling_of_a_still_picture_is_a_fixed_point(self):
        # why the port shows no build-up while paused: the picture blended with itself never changes
        world = [0] * 200 + [255] * 200
        for n in (1, 10, 100, 300):
            self.assertEqual(self.exact[n], world, f'pass {n}')

    def test_half_texel_sampling_builds_up_visibly_and_then_settles(self):
        widths = {n: edge_width_and_shift(self.half[n]) for n in (1, 10, 25, 50, 100, 150, 300)}
        # grows: 1, 6, 14, 25, 33 px (10-90 %), the crossing drifts down-right by about 11 px
        self.assertLessEqual(widths[1][0], 1)
        self.assertGreaterEqual(widths[10][0], 5)
        self.assertGreaterEqual(widths[25][0], 12)
        self.assertGreaterEqual(widths[50][0], 22)
        self.assertGreaterEqual(widths[100][0], 30)
        self.assertGreaterEqual(widths[100][1], 8)
        # and it is a plateau, not an endless growth: the 8-bit blend stops changing about pass 100
        self.assertLessEqual(abs(widths[300][0] - widths[100][0]), 2)
        self.assertEqual(self.half[150], self.half[300])

    def test_the_cap_is_where_the_model_has_almost_settled(self):
        self.assertEqual(PAUSE_CAP, 100)
        w100 = edge_width_and_shift(self.half[PAUSE_CAP])[0]
        w300 = edge_width_and_shift(self.half[300])[0]
        self.assertGreaterEqual(w100, int(0.9 * w300))


# --- 2. the policy ---------------------------------------------------------------------------------------------------

HARNESS = r'''
#include "core/blitz_primitives.h"
#include "game/pause_blur.h"
#include "game/player_loop.h"
#include <cstdio>
#include <cstring>
#include <string>

using namespace game;

static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }

struct Recorder {
    float last = -1.0f;
    int calls = 0;
    void UpdateBlur(float p) { last = p; ++calls; }
};

// the adaptor of Run::Impl::AfterKill, written the same way
struct TailHost {
    Recorder &base;
    float tailPower;
    bool tail;
    void UpdateBlur(float power) { base.UpdateBlur(tail ? tailPower : power); }
};

// One tick of the blur block as AfterKill runs it. Returns through the arguments what the renderer was told and
// what BlurTimer is afterwards; `plainPower` is what the original's block alone passes (a second run of the same state).
static void Tick(PauseBlur &pb, GameState &s, Recorder &rec, float &power, float &blurTimer, float &plainPower) {
    GameState copy = s;
    Recorder plain;
    BlurByState(copy, plain);
    plainPower = plain.last;
    const bool tail = pb.TailThisTick(s.BlurTimer, s.KillTimer);
    TailHost host{rec, tail ? pb.TailPower() : 0.0f, tail};
    BlurByState(s, host);
    pb.BlockDone(tail, s.BlurTimer);
    power = rec.last;
    blurTimer = s.BlurTimer;
    if (copy.BlurTimer != s.BlurTimer) { std::printf("MISMATCH BlurTimer\n"); }
}

// args: <mode> <gameStarted>
int main(int argc, char **argv) {
    const std::string mode = argv[1];
    const bool gameStarted = argc > 2 && argv[2][0] == '1';
    static GameState s;
    s.GameStarted = gameStarted;
    PauseBlur pb;
    Recorder rec;
    float power = 0, bt = 0, plain = 0;

    if (mode == "cap") {
        // two pauses of 130 passes each: the first 100 of each build up, the rest hold, the next pause starts again
        for (int pause = 0; pause < 2; ++pause) {
            int calls = 0;
            for (int i = 0; i < 130; ++i) { if (pb.BuildUpPass()) ++calls; }
            std::printf("cap %d %d\n", pause, calls);
            pb.EndPause();
            Recorder r2; GameState g; g.GameStarted = true; g.BlurTimer = 250.0f;
            // leave the tail at once so the next pause starts clean
            for (int t = 0; t < 260; ++t) { float a, b, c; Tick(pb, g, r2, a, b, c); }
        }
    } else if (mode == "tail" || mode == "event" || mode == "death") {
        // the pause's last pass left BlurTimer = 250; the loop ends and 260 ticks of the block follow
        s.BlurTimer = 250.0f;
        pb.EndPause();
        for (int t = 1; t <= 260; ++t) {
            if (mode == "event" && t == 30) s.BlurTimer = 200.0f;      // an event set it (game.bb:5167 style)
            if (mode == "death" && t == 12) s.KillTimer = 5;           // the death blur starts
            Tick(pb, s, rec, power, bt, plain);
            std::printf("T %d %08x %08x %.1f %d\n", t, Bits(power), Bits(plain), bt, pb.TailActive() ? 1 : 0);
        }
    }
    return 0;
}
'''


def f32_bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def from_bits(u):
    return struct.unpack('<f', struct.pack('<I', u))[0]


PAUSE_CAP = 100
RECOVERY = 9


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class PauseBlurPolicy(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix='pauseblur_')
        harness = Path(cls.tmp) / 'harness.cpp'
        harness.write_text(HARNESS)
        cls.exe = Path(cls.tmp) / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-ffp-contract=off', f'-I{SRC}',
               str(harness), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o', str(cls.exe)]
        built = subprocess.run(cmd, capture_output=True, text=True)
        if built.returncode != 0:
            raise AssertionError('the harness does not compile:\n' + built.stderr[-3000:])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def run_mode(self, mode, started='1'):
        done = subprocess.run([str(self.exe), mode, started], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertNotIn('MISMATCH', done.stdout)
        return done.stdout.splitlines()

    def rows(self, mode, started='1'):
        out = []
        for line in self.run_mode(mode, started):
            if line.startswith('T '):
                _, t, power, plain, bt, tail = line.split()
                out.append((int(t), int(power, 16), int(plain, 16), float(bt), int(tail)))
        return out

    def test_the_constants_are_the_decided_ones(self):
        text = read('src/game/pause_blur.h')
        self.assertIn(f'kBuildUpPasses = {PAUSE_CAP};', text)
        self.assertIn(f'kRecoveryTicks = {RECOVERY};', text)
        self.assertIn('kPausePower = 0.97f', text)
        self.assertIn('kRestPower = 0.4f', text)
        self.assertIn('kPauseBlurTimer = 250.0f', text)

    def test_only_the_first_100_passes_of_a_pause_build_up_and_the_next_pause_starts_again(self):
        lines = [l for l in self.run_mode('cap') if l.startswith('cap ')]
        self.assertEqual(lines, ['cap 0 100', 'cap 1 100'])

    def test_after_a_resume_the_power_ramps_down_in_nine_ticks_then_stays_at_the_rest_blur(self):
        for started in ('1', '0'):  # both branches of game.bb:1285-1302 (GameStarted True / False)
            rows = self.rows('tail', started)
            powers = [r[1] for r in rows]
            for k in range(1, RECOVERY):
                want = f32(0.4 + f32(0.97 - 0.4) * (RECOVERY - k) / RECOVERY)
                self.assertAlmostEqual(
                    from_bits(powers[k - 1]), want, places=6,
                    msg=f'tick {k} started={started}')
            # from the 9th tick on: 0.4, for the rest of the original's 250-tick tail and after it
            for k in range(RECOVERY, 261):
                self.assertEqual(powers[k - 1], f32_bits(0.4), f'tick {k} started={started}')
            first = from_bits(powers[0])
            self.assertLess(first, 0.95)  # the ramp starts under the original's first tail power (0.949)
            self.assertGreater(first, 0.85)

    def test_the_ramp_is_monotonic_and_the_pauses_picture_is_gone_by_the_end(self):
        weights = []
        w = 1.0
        for k in range(1, RECOVERY + 1):
            p = 0.4 + (0.97 - 0.4) * (RECOVERY - k) / RECOVERY
            w *= p
            weights.append(w)
        self.assertTrue(all(a > b for a, b in zip(weights, weights[1:])))
        self.assertLess(weights[-1], 0.02)

    def test_blur_timer_counts_exactly_as_the_original_counts_it(self):
        for started in ('1', '0'):
            rows = self.rows('tail', started)
            # the harness prints MISMATCH when the adaptor's run and a plain run of the original disagree on BlurTimer
            self.assertEqual(rows[0][3], 249.0 if started == '1' else 249.0)
            self.assertEqual(rows[248][3], 1.0 if started == '1' else 1.0)
            self.assertEqual(rows[249][3], 0.0)

    def test_the_originals_own_tail_would_have_been_heavy_for_four_seconds(self):
        rows = self.rows('tail')
        plain = [from_bits(r[2]) for r in rows]
        self.assertAlmostEqual(plain[0], 0.949, places=3)
        self.assertGreater(plain[200], 0.74)  # still above 0.74 after 200 ticks (3.3 s)

    def test_anything_else_that_changes_blur_timer_gets_the_originals_power_back(self):
        rows = self.rows('event')
        # an event set BlurTimer = 200 in tick 30: from then on the power is the original's, 0.7 + BlurTimer / 1000
        for t, power, plain, bt, tail in rows:
            if t < 30:
                self.assertEqual(tail, 1 if t < 30 else 0)
            else:
                self.assertEqual(power, plain, f'tick {t}')
        self.assertEqual(rows[29][4], 0)
        self.assertGreater(
            from_bits(rows[29][1]), 0.89)

    def test_the_death_blur_is_never_touched(self):
        rows = self.rows('death')
        for t, power, plain, bt, tail in rows:
            if t >= 12:
                self.assertEqual(power, plain, f'tick {t}')
                self.assertEqual(tail, 0)


# --- 3. the wiring ---------------------------------------------------------------------------------------------------

class Wiring(unittest.TestCase):
    def test_blur_timer_of_the_pause_pass_is_still_250(self):
        run = read('src/game/run.cpp')
        self.assertIn('s.BlurTimer = PauseBlur::kPauseBlurTimer;', run)
        self.assertIn('static constexpr float kPauseBlurTimer = 250.0f;', read('src/game/pause_blur.h'))
        # the original's UpdateBlur(0.97) is still the one that builds up
        self.assertIn('scene->UpdateBlur(PauseBlur::kPausePower);', run)
        self.assertIn('static constexpr float kPausePower = 0.97f;', read('src/game/pause_blur.h'))

    def test_pass_loop_uses_the_cap_and_the_half_texel_flag(self):
        run = read('src/game/run.cpp')
        step = run[run.index('void Run::Impl::PauseStep'):run.index('// --- one pass of `While QUIT`')]
        self.assertIn('scene->SetBlurHalfTexel(true);', step)
        self.assertIn('if (pauseBlur.BuildUpPass()) {', step)
        self.assertIn('scene->SetBlurHalfTexel(false);', step)
        self.assertIn('pauseBlur.EndPause();', step)
        # the sampling is switched off for a new run too
        self.assertIn('pauseBlur.Reset();', run)

    def test_the_blur_block_goes_through_the_tail_adaptor_only(self):
        run = read('src/game/run.cpp')
        self.assertEqual(run.count('BlurByState('), 1)
        self.assertIn('pauseBlur.TailThisTick(s.BlurTimer, s.KillTimer)', run)
        self.assertIn('pauseBlur.BlockDone(tail, s.BlurTimer);', run)
        # BlurByState itself, the transcription of game.bb:1285-1302, is untouched
        player = read('src/game/player_loop.h')
        block = player[player.index('template <class H> void BlurByState'):]
        block = block[:block.index('\n}\n')]
        self.assertNotIn('PauseBlur', block)

    def test_scene_and_renderer_carry_the_flag(self):
        self.assertIn('bool blurHalfTexel = false;', read('src/engine/scene/snapshot.h'))
        self.assertIn('out.blurHalfTexel = blurHalfTexel_;', read('src/engine/scene/scene.cpp'))
        self.assertIn('void SetBlurHalfTexel(bool on)', read('src/engine/scene/scene.h'))
        renderer = read('src/engine/render/scene_renderer.cpp')
        self.assertIn('const bool halfTexel = snap.blurHalfTexel;', renderer)
        self.assertIn('-0.5f / static_cast<float>(kWidth)', renderer)
        self.assertIn('0.5f / static_cast<float>(kHeight)', renderer)
        # exact sampling everywhere else: the history is created NEAREST and the flag is the only way to LINEAR
        self.assertRegex(renderer, r'GL_TEXTURE_MIN_FILTER, GL_NEAREST\);\s*\n\s*glTexParameteri\(GL_TEXTURE_2D, '
                                   r'GL_TEXTURE_MAG_FILTER, GL_NEAREST\);\s*\n\s*glTexParameteri\(GL_TEXTURE_2D, '
                                   r'GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE\)')

    def test_no_shader_source_changed(self):
        # the baked binaries must stay valid: this change needs no re-bake (the half texel is a uvMap offset)
        blur = read('src/engine/render/shaders/fx_blur.frag')
        self.assertNotIn('half', blur.lower().replace('half-', ''))


if __name__ == '__main__':
    unittest.main()
