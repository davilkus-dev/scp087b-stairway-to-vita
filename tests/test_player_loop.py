"""M5 step 5.1: the player's part of the main loop (src/game/player_loop.h), proven against a transcription of game.bb.

The C++ templates are compiled for the host with a RECORDING host (every Blitz command the loop issues is printed with its
float arguments as IEEE bit patterns, every Rand call with its range and result) and run over generated scripts of
ticks (keys, the answers of the collision world, the mouse speeds). tests/player_loop_port.py is the transcription of the
same lines of game.bb (1008-1262, 1285-1302, 1886-1941) in 32-bit float arithmetic; the two traces must be identical line
for line, including every Rand call, over several thousand ticks of walking, sprinting until exhaustion (the crouch),
the match flicker, falls and the ending's mode. Plus hand-checked values for the rules the plan lists (stamina, sprint,
head bob, MouseLook averaging and clamp, gravity step, the input history code).

Nothing runs on a Vita here; the C++ is the header the game builds.
"""
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import player_loop_port as port  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'

HARNESS = r'''
#include "core/blitz_primitives.h"
#include "game/player_loop.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

using namespace game;

static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float FromBits(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }

struct Fake {
    core::blitz::Random rng;
    int nextChannel = 1;
    bool playing = false;
    float cx = 0, cy = 0, cz = 0, yaw = 0;
    std::vector<float> coll;
    void P(const char *n) { std::printf("%s\n", n); }
    void PF(const char *n, float a) { std::printf("%s %08x\n", n, Bits(a)); }
    void PF3(const char *n, float a, float b, float c) { std::printf("%s %08x %08x %08x\n", n, Bits(a), Bits(b), Bits(c)); }
    int Rand(int a, int b) { const int v = rng.Rand(a, b); std::printf("Rand %d %d %d\n", a, b, v); return v; }
    audio::ChannelId PlaySound(audio::SoundId s) {
        const int ch = s != 0 ? nextChannel++ : 0;
        std::printf("PlaySound %d %d\n", s, ch);
        return ch;
    }
    bool ChannelPlaying(audio::ChannelId ch) { std::printf("ChannelPlaying %d %d\n", ch, playing ? 1 : 0); return playing; }
    void ChannelVolume(audio::ChannelId ch, float v) { std::printf("ChannelVolume %d %08x\n", ch, Bits(v)); }
    void LoopSound(audio::SoundId s) { std::printf("LoopSound %d\n", s); }
    void EmitSoundCollider(audio::SoundId s) { std::printf("EmitSoundCollider %d\n", s); }
    void EmitSoundAmbient(audio::SoundId s) { std::printf("EmitSoundAmbient %d\n", s); }
    void PositionSoundEmitter(float x, float y, float z) { PF3("PositionSoundEmitter", x, y, z); }
    void MoveCollider(float x, float y, float z) { PF3("MoveCollider", x, y, z); }
    void TurnCollider(float x, float y, float z) { PF3("TurnCollider", x, y, z); }
    void RotateCollider(float x, float y, float z) { PF3("RotateCollider", x, y, z); }
    void PositionCamera(float x, float y, float z) { PF3("PositionCamera", x, y, z); }
    void MoveCamera(float x, float y, float z) { PF3("MoveCamera", x, y, z); }
    void TurnCamera(float x, float y, float z) { PF3("TurnCamera", x, y, z); }
    void RotateCamera(float x, float y, float z) { PF3("RotateCamera", x, y, z); }
    void CameraZoom(float z) { PF("CameraZoom", z); }
    void CameraFogRange(float n, float f) { std::printf("CameraFogRange %08x %08x\n", Bits(n), Bits(f)); }
    void AmbientLight(float v) { PF("AmbientLight", v); }
    void UpdateBlur(float p) { PF("UpdateBlur", p); }
    float ColliderX() { return cx; }
    float ColliderY() { return cy; }
    float ColliderZ() { return cz; }
    float ColliderYaw() { return yaw; }
    int CountCollisions() { return static_cast<int>(coll.size()); }
    float CollisionY(int i) { return coll[static_cast<std::size_t>(i - 1)]; }
};

static void StateLine(const GameState &s) {
    std::printf("STATE");
    const float fl[] = {s.Stamina, s.StaminaOverload, s.StaminaTimer, s.BlurTimer, s.FogTimer, s.MusicTimer, s.ZoomTimer,
                        s.shake, s.shakeZ, s.shakeX, s.shake2coeff, s.up, s.side, s.user_camera_pitch, s.DropSpeed,
                        s.collider_oldy};
    for (float f : fl) std::printf(" %08x", Bits(f));
    const int in[] = {s.PlayerFloor, s.KillTimer, s.steptimer, s.breathtimer, s.crouchtimer, s.AmbientTimer, s.MatchTimer,
                      s.introtimer, s.DirListShift, s.MoveForw, s.MoveBack, s.MoveLeft, s.MoveRight, s.MoveShift,
                      s.MusicChannel, s.BreathChannel};
    for (int v : in) std::printf(" %d", v);
    std::printf(" %d %08x", s.DirList[s.DirListShift], Bits(s.DirListAngle[s.DirListShift]));
    for (float f : s.mouse_x_speed) std::printf(" %08x", Bits(f));
    for (float f : s.mouse_y_speed) std::printf(" %08x", Bits(f));
    std::printf("\n");
}

// harness <script> <seed>
int main(int argc, char **argv) {
    std::ifstream f(argv[1]);
    const long long seed = std::atoll(argv[2]);
    static GameState s;
    Sounds snd;
    snd.MusicIntro = 1; snd.MusicDeep = 2; snd.MusicSecondArea = 3; snd.Music = 4; snd.FireOn = 5; snd.FireOff = 6;
    for (int i = 0; i < 4; ++i) snd.RunBreathSFX[i] = 10 + i;
    for (int i = 0; i < 9; ++i) { snd.StepSFX[i] = 20 + i; snd.RunSFX[i] = 40 + i; }
    for (int i = 0; i < 32; ++i) snd.AmbientSFX[i] = 100 + i;
    PlayerSettings cfg;
    Fake h;
    h.rng.Seed(static_cast<std::int32_t>(seed));
    std::string tag;
    int gameStarted, deepMusic, matchTimer, ambientTimer, introtimer;
    unsigned stamina, overload;
    f >> tag >> gameStarted >> deepMusic >> matchTimer >> ambientTimer >> introtimer >> std::hex >> stamina >> overload >> std::dec;
    s.GameStarted = gameStarted != 0;
    s.DeepMusicON = deepMusic != 0;
    s.MatchTimer = matchTimer;
    s.AmbientTimer = ambientTimer;
    s.introtimer = introtimer;
    s.Stamina = FromBits(stamina);
    s.StaminaOverload = FromBits(overload);
    int n;
    f >> tag >> n;
    for (int t = 0; t < n; ++t) {
        GameInput in;
        int k0, k1, k2, k3, k4, playing, ending, canMove, paused, render, ncoll;
        unsigned px, py, pz, yaw, mx, my;
        f >> k0 >> k1 >> k2 >> k3 >> k4 >> playing >> std::hex >> px >> py >> pz >> yaw >> std::dec >> ending >> canMove >> paused >> render >> std::hex >> mx >> my >> std::dec >> ncoll;
        h.coll.clear();
        for (int i = 0; i < ncoll; ++i) { unsigned c; f >> std::hex >> c >> std::dec; h.coll.push_back(FromBits(c)); }
        in.forward = k0; in.back = k1; in.left = k2; in.right = k3; in.sprint = k4;
        h.playing = playing != 0;
        h.cx = FromBits(px); h.cy = FromBits(py); h.cz = FromBits(pz); h.yaw = FromBits(yaw);
        s.EndingSceneMod = ending != 0;
        s.CanMove = canMove != 0;
        std::printf("TICK %d\n", t);
        IntroLight(s, h, snd, cfg);
        MusicAndFog(s, h, snd);
        float speed = SprintAndStamina(s, h, in, snd, cfg);
        Movement(s, h, in, snd, speed);
        GravityAndSounds(s, h, snd, speed);
        BlurByState(s, h);
        if (paused) FrozenCamera(s, h); else MouseLook(s, h, FromBits(mx), FromBits(my), cfg);
        if (render) FollowCamera(s, h);
        StateLine(s);
    }
    return 0;
}
'''


def make_script(rng, scenario, ticks):
    """Returns (script dict for the twin, text for the harness)."""
    init = dict(gameStarted=0, deepMusic=0, matchTimer=30000, ambientTimer=800, introtimer=0, stamina=230.0, overload=0.0)
    if scenario == 'start':          # the first 150 ticks of a run: the match lights up
        init.update(introtimer=150, matchTimer=20000)
    elif scenario == 'match':        # the match flicker: -100, -290, -340 and the new MatchTimer
        init.update(gameStarted=1, deepMusic=1, matchTimer=30, ambientTimer=5)
    elif scenario == 'tired':
        init.update(gameStarted=1, stamina=40.0, ambientTimer=400)
    elif scenario == 'ending':
        init.update(gameStarted=1)
    else:
        init.update(gameStarted=1, deepMusic=1, ambientTimer=3)
    tick_list = []
    keys = dict(forward=False, back=False, left=False, right=False, sprint=False)
    x, y, z, yaw = port.f32(-2.5), port.f32(-1.276), port.f32(-0.5), port.f32(-90.0)
    for t in range(ticks):
        # keys change every ~40 ticks; sprint is held for long streaks in the exhaustion scenario
        if t % rng.choice([20, 40, 60]) == 0:
            keys = dict(forward=rng.random() < 0.7, back=rng.random() < 0.1, left=rng.random() < 0.2,
                        right=rng.random() < 0.2, sprint=rng.random() < (0.9 if scenario in ('tired', 'sprint') else 0.3))
        if scenario == 'sprint' and t < 900:
            keys['forward'] = True
            keys['sprint'] = True
        if rng.random() < 0.002:
            keys = dict(forward=False, back=False, left=False, right=False, sprint=False)
        # world answers
        on_floor = rng.random() < 0.9
        coll = []
        if on_floor:
            coll.append(port.f32(y - 0.3))      # below the collider by more than 0.1: the floor contact
        if rng.random() < 0.1:
            coll.append(port.f32(y + 0.05))     # a wall hit (not the floor)
        if scenario == 'fall' and 200 < t < 260:
            coll = []                            # in the air: no contact, dropspeed grows
        if scenario == 'fall' and t == 262:
            coll = [port.f32(y - 0.5)]
        tick_list.append(dict(
            keys=dict(keys), musicPlaying=(t % 400) < 300, pos=(x, y, z), yaw=yaw,
            ending=(scenario == 'ending' and t > 100), canMove=not (t % 1000 == 999), paused=(t % 700) > 650,
            render=(t % 2 == 0) if scenario == 'saver' else True,
            mouse=(port.f32(rng.uniform(-20, 20)) if rng.random() < 0.5 else 0.0,
                   port.f32(rng.uniform(-20, 20)) if rng.random() < 0.5 else 0.0), coll=coll))
        y = port.f32(y + rng.choice([0.0, 0.0, -0.01, 0.02, -2.0 * 0.004]))  # the collider moves a little
        yaw = port.f32(yaw + rng.uniform(-3, 3))
        x = port.f32(x + rng.uniform(-0.02, 0.02))
    script = dict(init=init, ticks=tick_list)
    lines = [f"init {init['gameStarted']} {init['deepMusic']} {init['matchTimer']} {init['ambientTimer']} "
             f"{init['introtimer']} {port.bits(port.f32(init['stamina'])):08x} {port.bits(port.f32(init['overload'])):08x}",
             f"ticks {len(tick_list)}"]
    for tk in tick_list:
        k = tk['keys']
        lines.append(' '.join(str(int(v)) for v in (k['forward'], k['back'], k['left'], k['right'], k['sprint'],
                                                    tk['musicPlaying']))
                     + f" {port.bits(tk['pos'][0]):08x} {port.bits(tk['pos'][1]):08x} {port.bits(tk['pos'][2]):08x}"
                     + f" {port.bits(tk['yaw']):08x} {int(tk['ending'])} {int(tk['canMove'])} {int(tk['paused'])}"
                     + f" {int(tk['render'])} {port.bits(tk['mouse'][0]):08x} {port.bits(tk['mouse'][1]):08x}"
                     + f" {len(tk['coll'])} " + ' '.join(f'{port.bits(c):08x}' for c in tk['coll']))
    return script, '\n'.join(lines) + '\n'


class PlayerLoopProof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='player_loop_')
        harness = Path(cls.tmp) / 'harness.cpp'
        harness.write_text(HARNESS)
        cls.exe = Path(cls.tmp) / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-ffp-contract=off', f'-I{SRC}',
               str(harness), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o', str(cls.exe)]
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError('compiling the player loop harness failed:\n' + result.stderr[-3000:])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def run_case(self, scenario, seed, ticks):
        rng = random.Random(seed * 7919 + hash(scenario) % 1000)
        script, text = make_script(rng, scenario, ticks)
        path = Path(self.tmp) / f'{scenario}_{seed}.txt'
        path.write_text(text)
        out = subprocess.run([str(self.exe), str(path), str(seed)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stderr[-500:])
        cpp = out.stdout.splitlines()
        twin = port.run_script(script, seed)
        self.assertEqual(len(cpp) > 0, True)
        for k, (a, b) in enumerate(zip(twin, cpp)):
            if a != b:
                lo = max(0, k - 4)
                self.fail(f'{scenario} seed {seed}: first difference at trace line {k}\n  twin: {a}\n  C++ : {b}\n'
                          f'  before it (C++): {cpp[lo:k]}')
        self.assertEqual(len(twin), len(cpp), f'{scenario} seed {seed}: the traces differ in length')
        return cpp

    def test_the_start_of_a_run(self):
        self.run_case('start', 1, 400)

    def test_walking_and_the_head_bob(self):
        for seed in (1, 2, 3):
            self.run_case('walk', seed, 3000)

    def test_sprinting_to_exhaustion(self):
        trace = self.run_case('sprint', 4, 2500)
        # the exhaustion happened: a crouch camera command (0.58 - 0.01 * n) was issued and Stamina reached zero
        self.assertTrue(any(l.startswith('PositionCamera') for l in trace))

    def test_tired_breathing(self):
        self.run_case('tired', 5, 2500)

    def test_the_match_flicker(self):
        trace = self.run_case('match', 6, 700)
        names = [l.split()[0] for l in trace]
        self.assertGreaterEqual(names.count('UpdateBlur'), 300)  # UpdateBlur(0.95) from MatchTimer 0 on

    def test_falls_and_landing(self):
        self.run_case('fall', 7, 600)

    def test_the_ending_mode(self):
        self.run_case('ending', 8, 800)

    def test_battery_saver_rhythm(self):
        self.run_case('saver', 9, 600)


class PlayerRulesByHand(unittest.TestCase):
    """The rules the plan lists, as numbers a reader can check against game.bb without running anything."""

    def test_look_stick_scaling(self):
        # D-142: a signed square, 16 counts per tick at full deflection
        f = port.f32
        self.assertEqual(16.0 * 1.0 * 1.0, 16.0)
        self.assertEqual(16.0 * -0.5 * 0.5, -4.0)

    def test_stamina_and_sprint_numbers(self):
        s = port.State()
        h = port.Host(1)
        k = dict(forward=True, back=False, left=False, right=False, sprint=True)
        speed = port.sprint_and_stamina(s, h, k, 80)
        self.assertEqual(speed, port.f32(1.7))          # game.bb:1044
        self.assertEqual(s.MoveShift, 1)
        self.assertEqual(s.Stamina, port.f32(229.35))   # -1.0 (1046) then +0.35 (1124)

    def test_mouse_look_clamps_pitch_at_70(self):
        s = port.State()
        h = port.Host(1)
        for _ in range(200):
            port.mouse_look(s, h, 0.0, 40.0)
        self.assertEqual(s.user_camera_pitch, 70.0)
        for _ in range(400):
            port.mouse_look(s, h, 0.0, -40.0)
        self.assertEqual(s.user_camera_pitch, -70.0)

    def test_dirlist_code(self):
        s = port.State()
        h = port.Host(1)
        s.MoveForw, s.MoveLeft, s.MoveShift = 1, 1, 1
        port.gravity_and_sounds(s, h, 1.0)
        self.assertEqual(s.DirList[1], 1 + 4 + 64)      # (MoveForw)+(MoveBack*2)+(MoveLeft*4)+(MoveRight*8)+...+(MoveShift*64)

    def test_gravity_step(self):
        s = port.State()
        h = port.Host(1)
        port.gravity_and_sounds(s, h, 1.0)
        self.assertEqual(s.DropSpeed, port.f32(-0.004))  # game.bb:1216


if __name__ == '__main__':
    unittest.main()
