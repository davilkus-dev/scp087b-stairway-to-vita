"""The C++ side of the proof of M5 step 5.3 (tests/test_events_53.py): the real event templates of src/game/events/act_*.h
compiled for the host with a RECORDING host.

`Fake` is the Host of the templates (events/small_events_host.h lists its commands) over the same MODEL WORLD as
tests/hunt_twin.py / tests/events_twin_53.py: positions, yaw and roll are 32-bit float state changed in the simplest way
both languages can repeat, and EntityVisible / EntityInView / ChannelPlaying answer from a hash of the tick's salt. Every
command that changes something prints one line (arguments as IEEE bit patterns); the twin prints the same lines from the
original text. `CreateEnemy` is the real template of src/game/enemy_loop.h over the same Fake.

The dispatcher of the harness is NOT written here: it is generated from src/game/update_floors.cpp (the `case ACT_X:`
followed by `ActXAll(g, env)` / `ActXPlayer(g, env)` of its two switches), so the order of the cases and the two parts are
the dispatcher's, which tests/test_update_floors.py checks against game.bb. A handler without a template (the stubs of step
5.4) is left out, as the twin empties the same Cases.
"""

import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")

# The names of the sound handles the events use (tests/events_twin_53.py has the same lists and the same formula).
SOUND_SCALARS = ["StoneSFX", "BreathSFX", "RoarSFX", "BehindSFX", "DontlookSFX", "DontlookSFXReverb", "EyeKillerSFX",
                 "SpiderSFX", "FireOn", "FireOff", "RadioMusic", "Music", "PDExplosionSFX", "MetalSFX", "YouAreBraveSFX",
                 "loudstepsound", "SoundSFX", "SoundSFXReverb"]
SOUND_ARRAYS = {"HorrorSFX": 6, "RadioSFX": 6, "GoRightSFX": 4, "AmbientSFX": 32}


def dispatch_cases(src=SRC):
    """(part A cases, part B cases) as lists of (ACT_NAME, template name) for the handlers that have a template."""
    text = (src / "game" / "update_floors.cpp").read_text()
    a_at = text.index("switch (s.FloorActions(i))")
    b_at = text.index("switch (s.FloorActions(s.PlayerFloor))")
    have = set()
    for h in (src / "game" / "events").glob("act_*.h"):
        have.update(re.findall(r"\b(Act\w+?(?:All|Player)T)\b", h.read_text()))
    out = []
    for chunk in (text[a_at:b_at], text[b_at:]):
        cases = []
        for m in re.finditer(r"case (ACT_\w+):[^\n]*\n\s*(Act\w+?)(All|Player)\(g, env\);", chunk):
            template = m.group(2) + m.group(3) + "T"
            if template in have:
                cases.append((m.group(1), template))
        out.append(cases)
    return out


def tick_source(src=SRC):
    a, b = dispatch_cases(src)
    case = lambda cs: "\n".join(f"        case game::{n}: {t}(s, h, snd, env); break;" for n, t in cs)  # noqa: E731
    return f"""
template <class H> static void TickFloors(GameState &s, H &h, const Sounds &snd) {{
    for (int i = 0; i <= game::kFloorAmount - 1; ++i) {{
        if (s.FloorTimer(i) > 0) {{
            const FloorEnv env = MakeFloorEnvAll(i);
            switch (s.FloorActions(i)) {{
{case(a)}
            default: break;
            }}
        }}
    }}
    if (s.PlayerFloor >= 0 && s.PlayerFloor <= game::kFloorAmount && s.FloorTimer(s.PlayerFloor) > 0) {{
        const FloorEnv env = MakeFloorEnvPlayer(s.PlayerFloor);
        switch (s.FloorActions(s.PlayerFloor)) {{
{case(b)}
        default: break;
        }}
    }}
}}
"""


HARNESS = r'''
#include "core/blitz_primitives.h"
#include "game/act.h"
#include "game/enemy_loop.h"
#include "game/events/event_state.h"
#include "game/events/floor_env.h"
#include "game/generation.h"
#include "game/state.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace game;

static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float FromBits(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }
static unsigned Mix(std::initializer_list<unsigned> vals) {
    unsigned h = 0x811C9DC5u;
    for (unsigned v : vals) {
        h ^= v;
        h *= 0x01000193u;
        h ^= h >> 15;
        h *= 0x2C1B3C6Du;
        h ^= h >> 12;
        h *= 0x297A2D39u;
        h ^= h >> 15;
    }
    return h;
}
static unsigned Fnv(const std::string &text) {
    unsigned h = 0x811C9DC5u;
    for (unsigned char c : text) { h ^= c; h *= 0x01000193u; }
    return h;
}
// tests/events_twin_53.py sound_value(): 1000 + (fnv(lower(name)) % 997) * 64 + index
static int SoundValue(std::string name, int index) {
    for (char &c : name) c = (char)std::tolower((unsigned char)c);
    return 1000 + (int)(Fnv(name) % 997u) * 64 + index;
}

constexpr int kIds = 8192;

struct Fake {
    GameState *s = nullptr;
    core::blitz::Random rng;
    unsigned salt = 0;
    int nextId = 100, nextChannel = 1;
    float px[kIds] = {}, py[kIds] = {}, pz[kIds] = {}, yawv[kIds] = {}, rollv[kIds] = {}, animv[kIds] = {};
    bool stopped = false;

    int Id() { return nextId++; }
    int Oracle(int a, int b, int k) const { return ((Mix({salt, (unsigned)a, (unsigned)b, (unsigned)k}) >> 7) & 7) < 5 ? 1 : 0; }

    // --- the RNG
    int Rand(int a, int b) { const int v = rng.Rand(a, b); std::printf("Rand %d %d %d\n", a, b, v); return v; }
    float Rnd(float a, float b) { const float v = rng.Rnd(a, b); std::printf("Rnd %08x %08x %08x\n", Bits(a), Bits(b), Bits(v)); return v; }
    // --- reads
    float EntityX(int e) { e = e < 0 ? 0 : e; return px[e]; }
    float EntityY(int e) { e = e < 0 ? 0 : e; return py[e]; }
    float EntityZ(int e) { e = e < 0 ? 0 : e; return pz[e]; }
    float EntityYaw(int e) { e = e < 0 ? 0 : e; return yawv[e]; }
    float EntityRoll(int e) { e = e < 0 ? 0 : e; return rollv[e]; }
    float AnimTime(int e) { e = e < 0 ? 0 : e; return animv[e]; }
    bool EntityVisible(int a, int b) { return Oracle(a, b, 1) != 0; }
    bool EnemyVisible(int a, int b) { return EntityVisible(a, b); } // D-163: the real host adds a distance limit first
    bool EntityInView(int e, int c) { return Oracle(e, c, 2) != 0; }
    bool ChannelPlaying(int ch) { return ch != 0 && Oracle(ch, 0, 5) != 0; }
    // --- the scene
    void PositionEntity(int e, float x, float y, float z) { e = e < 0 ? 0 : e; px[e] = x; py[e] = y; pz[e] = z; std::printf("PositionEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void MoveEntity(int e, float x, float y, float z) { e = e < 0 ? 0 : e; px[e] = px[e] + x; py[e] = py[e] + y; pz[e] = pz[e] + z; std::printf("MoveEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void TranslateEntity(int e, float x, float y, float z) { e = e < 0 ? 0 : e; px[e] = px[e] + x; py[e] = py[e] + y; pz[e] = pz[e] + z; std::printf("TranslateEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void RotateEntity(int e, float p, float y, float r) { e = e < 0 ? 0 : e; yawv[e] = y; rollv[e] = r; std::printf("RotateEntity %d %08x %08x %08x\n", e, Bits(p), Bits(y), Bits(r)); }
    void TurnEntity(int e, float p, float y, float r) { e = e < 0 ? 0 : e; yawv[e] = yawv[e] + y; rollv[e] = rollv[e] + r; std::printf("TurnEntity %d %08x %08x %08x\n", e, Bits(p), Bits(y), Bits(r)); }
    void ScaleEntity(int e, float x, float y, float z) { e = e < 0 ? 0 : e; std::printf("ScaleEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void EntityType(int e, int t) { e = e < 0 ? 0 : e; std::printf("EntityType %d %d\n", e, t); }
    void EntityRadius(int e, float x, float y) { e = e < 0 ? 0 : e; std::printf("EntityRadius %d %08x %08x\n", e, Bits(x), Bits(y)); }
    void EntityTexture(int e, int t) { e = e < 0 ? 0 : e; std::printf("EntityTexture %d %d\n", e, t); }
    void EntityFX(int e, int fx) { e = e < 0 ? 0 : e; std::printf("EntityFX %d %d\n", e, fx); }
    void SetAnimTime(int e, float t) { e = e < 0 ? 0 : e;
        float m = std::fmod(t, 305.0f);
        if (m < 0) m = m + 305.0f;
        animv[e] = m;
        std::printf("SetAnimTime %d %08x\n", e, Bits(t));
    }
    int CreatePivot() { const int e = Id(); std::printf("CreatePivot %d\n", e); return e; }
    int LoadMentalMesh() { const int e = Id(); std::printf("LoadAnimMesh %d\n", e); return e; }
    void FreeEntity(int e) { e = e < 0 ? 0 : e; if (e != 0) std::printf("FreeEntity %d\n", e); }
    void FreeEnemyEmitter(int) {}   // DEVIATION(D-143): the original leaks the pivot; nothing to trace
    // --- the camera, light, blur
    void AmbientLight(float r, float g, float b) { std::printf("AmbientLight %08x %08x %08x\n", Bits(r), Bits(g), Bits(b)); }
    void CameraFogRange(float n, float f) { std::printf("CameraFogRange %d %08x %08x\n", s->camera, Bits(n), Bits(f)); }
    void UpdateBlur(float p) { std::printf("UpdateBlur %08x\n", Bits(p)); }
    // --- the audio
    int PlaySound(int snd) { const int ch = snd != 0 ? nextChannel++ : 0; std::printf("PlaySound %d %d\n", snd, ch); return ch; }
    int EmitSound(int snd, int e) { e = e < 0 ? 0 : e; const int ch = snd != 0 ? nextChannel++ : 0; std::printf("EmitSound %d %d %d\n", snd, e, ch); return ch; }
    void StopChannel(int c) { std::printf("StopChannel %d\n", c); }
    void ChannelVolume(int c, float v) { std::printf("ChannelVolume %d %08x\n", c, Bits(v)); }
    // --- the game's own objects and what the events load
    int CreateEnemy(float x, float y, float z, int texture) { return game::CreateEnemy(*s, *this, x, y, z, texture); }
    int CreateObject() {
        const int e = Id();
        std::printf("CreateCube %d\n", e);
        GameObject o;
        o.mesh = e;
        s->objects.Add(o);
        return e;
    }
    int LoadSpider() { const int e = Id(); std::printf("LoadAnimMesh %d\n", e); return e; }
    int LoadRadio() { const int e = Id(); std::printf("LoadMesh %d\n", e); return e; }
    int LoadBrickwallScaled() {
        const int t = Id();
        std::printf("LoadTexture %d\n", t);
        std::printf("ScaleTexture %d %08x %08x\n", t, Bits(2.5f), Bits(2.0f));
        return t;
    }
    int TexMental() const { return 501; }
    int TexTex173() const { return 502; }
    int TexEyekiller() const { return 503; }
    int TexClothwander() const { return 504; }
    int TexUnknown() const { return 505; }
    int TexBrickwall() const { return 506; }
    int TexBrickwallA2() const { return 507; }
    int Brightness() const { return 80; }
    // A field of a deleted enemy: the original stops here, so does the harness (the twin prints STOP at the same place).
    void NullObject(int line) { std::printf("STOP %d\n", line); std::fflush(stdout); std::exit(0); }
};

@TICK@

// An entity the event never set: Blitz's 0 (the Fake maps every kNoEntity to it too); the model's ids start at 2.
// An entity Global the event never set: Blitz's 0, the port's kNoEntity (-1); the model's ids start at 2.
static int Ent(int e) { return e < 0 ? 0 : e; }
static int Var(const GameState &s, int h) { return s.enemies.Alive(h) ? h : -1; }

static void StateLine(const GameState &s, int rngState) {
    std::printf("STATE %d %d %d %d %d %d %d %d %d %d %d %d %08x", s.PlayerFloor, s.KillTimer, (int)s.GameStarted,
                (int)s.DO_ANIMATION, s.MusicChannel, s.SoundChannel, s.SoundChannelReverb, Ent(s.spider), Ent(s.Radio),
                Ent(s.door), Ent(s.wall), s.CurrObject, Bits(s.BlurTimer));
    std::printf(" vars=%d,%d,%d,%d,%d,%d,%d", Var(s, s.CurrEnemy), Var(s, s.EnemyMental), Var(s, s.EnemyRedmist),
                Var(s, s.EnemyClothwander), Var(s, s.EnemyClothwander2), Var(s, s.EnemyClothwander3),
                Var(s, s.EnemyClothwander4));
    std::printf(" enemies=%d", s.enemies.Size());
    for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
        const Enemy &e = *s.enemies.Get(h);
        std::printf(" E:%d,%d,%d,%d,%08x,%08x,%d,%08x,%08x,%d,%08x,%08x,%08x", h, e.obj, e.collider, e.soundemitter, Bits(e.oldX),
                    Bits(e.oldZ), e.dorotation, Bits(e.playerlastx), Bits(e.playerlastz), e.playerlastseen, Bits(e.speed),
                    Bits(e.yspeed), Bits(e.steptimer));
    }
    std::printf(" O:");
    for (int k = 0; k < s.objects.Size(); ++k) std::printf("%s%d", k ? "," : "", s.objects[k].mesh);
    std::string text;
    char buf[64];
    for (int i = 0; i < 211; ++i) {
        std::snprintf(buf, sizeof buf, "%d %d %d;", i, s.plan.floorActions[i], s.plan.floorTimer[i]);
        text += buf;
    }
    std::printf(" floors=%08x rng=%d\n", Fnv(text), rngState);
}

static int LiveCount(GameState &s) { return s.enemies.Size(); }
static Enemy &Live(GameState &s, int k) {
    int h = s.enemies.First();
    for (int i = 1; i < k; ++i) h = s.enemies.Next(h);
    return *s.enemies.Get(h);
}

static void SetInt(GameState &s, const std::string &n, int v) {
    if (n == "PlayerFloor") s.PlayerFloor = v;
    else if (n == "KillTimer") s.KillTimer = v;
    else if (n == "GameStarted") s.GameStarted = v != 0;
    else if (n == "DO_ANIMATION") s.DO_ANIMATION = v != 0;
    else if (n == "MUSIC_ON") s.MUSIC_ON = v != 0;
    else { std::fprintf(stderr, "set_int %s?\n", n.c_str()); std::exit(3); }
}
static void SetFlt(GameState &s, const std::string &n, float v) {
    if (n == "BlurTimer") s.BlurTimer = v;
    else { std::fprintf(stderr, "set_flt %s?\n", n.c_str()); std::exit(3); }
}

int main(int, char **argv) {
    static GameState s;
    static Fake h;
    Sounds snd;
    int ticks = 0;
    std::ifstream in(argv[1]);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string c;
        if (!(ls >> c) || c[0] == '#') continue;
        auto hexf = [&]() { std::string w; ls >> w; return FromBits((unsigned)std::stoul(w, nullptr, 16)); };
        if (c == "reset") {
            s.~GameState();
            new (&s) GameState();
            h.s = &s;
            s.collider = 2;
            s.camera = 3;
            s.SoundEmitter = 4;
            s.MusicChannel = 11;
            s.SoundChannel = 12;
            s.ChaseChannel = 13;
            s.SoundChannelReverb = 14;
            snd = Sounds();
@SOUNDS@
            h.nextId = 100;
            h.nextChannel = 1;
            h.salt = 0;
            ticks = 0;
            std::memset(h.px, 0, sizeof h.px);
            std::memset(h.py, 0, sizeof h.py);
            std::memset(h.pz, 0, sizeof h.pz);
            std::memset(h.yawv, 0, sizeof h.yawv);
            std::memset(h.rollv, 0, sizeof h.rollv);
            std::memset(h.animv, 0, sizeof h.animv);
        } else if (c == "rng") {
            long long seed;
            ls >> seed;
            h.rng.Seed((std::int32_t)seed);
        } else if (c == "salt") {
            ls >> h.salt;
        } else if (c == "floor") {
            ls >> s.PlayerFloor;
        } else if (c == "fl") {
            int i, a, t;
            ls >> i >> a >> t;
            s.FloorActions(i) = a;
            s.FloorTimer(i) = t;
        } else if (c == "set_int") {
            std::string n; int v; ls >> n >> v; SetInt(s, n, v);
        } else if (c == "set_flt") {
            std::string n; ls >> n; SetFlt(s, n, hexf());
        } else if (c == "player") {
            h.px[s.collider] = hexf(); h.py[s.collider] = hexf(); h.pz[s.collider] = hexf();
        } else if (c == "camera") {
            h.px[s.camera] = hexf(); h.py[s.camera] = hexf(); h.pz[s.camera] = hexf();
        } else if (c == "near") {
            int k; ls >> k;
            const float dx = hexf(), dy = hexf(), dz = hexf();
            if (k >= 1 && k <= LiveCount(s)) {
                const int e = Live(s, k).collider;
                const float x = h.px[e] + dx, y = h.py[e] + dy, z = h.pz[e] + dz;
                h.px[s.collider] = x; h.py[s.collider] = y; h.pz[s.collider] = z;
                h.px[s.camera] = x; h.py[s.camera] = y + 0.58f; h.pz[s.camera] = z;
            }
        } else if (c == "enemy") {
            int k; ls >> k;
            const float x = hexf(), y = hexf(), z = hexf();
            if (k >= 1 && k <= LiveCount(s)) {
                const int e = Live(s, k).collider;
                h.px[e] = x; h.py[e] = y; h.pz[e] = z;
            }
        } else if (c == "tick") {
            ++ticks;
            std::printf("TICK %d\n", ticks);
            TickFloors(s, h, snd);
        } else if (c == "spawn") {
            std::string var;
            ls >> var;
            const float x = hexf(), y = hexf(), z = hexf();
            int tex;
            ls >> tex;
            const int hdl = h.CreateEnemy(x, y, z, tex);
            if (var == "CurrEnemy") s.CurrEnemy = hdl;
            else if (var == "EnemyMental") s.EnemyMental = hdl;
            else if (var == "EnemyRedmist") s.EnemyRedmist = hdl;
            else if (var == "EnemyClothwander") s.EnemyClothwander = hdl;
            else if (var == "EnemyClothwander2") s.EnemyClothwander2 = hdl;
            else { std::fprintf(stderr, "spawn %s?\n", var.c_str()); return 3; }
        } else if (c == "show") {
            int i;
            ls >> i;
            std::printf("FT %d %d %d\n", i, s.FloorActions(i), s.FloorTimer(i));
        } else if (c == "state") {
            StateLine(s, (int)h.rng.SeedValue());
        } else {
            std::fprintf(stderr, "unknown script command: %s\n", line.c_str());
            return 3;
        }
    }
    return 0;
}
'''


def harness_source(src=SRC):
    sounds = []
    for name in SOUND_SCALARS:
        sounds.append(f'            snd.{name} = SoundValue("{name}", 0);')
    for name, size in SOUND_ARRAYS.items():
        sounds.append(f'            for (int k = 0; k < {size}; ++k) snd.{name}[k] = SoundValue("{name}", k);')
    return HARNESS.replace("@TICK@", tick_source(src)).replace("@SOUNDS@", "\n".join(sounds))


def build(workdir, src=SRC):
    """Compile the harness into `workdir`; returns the executable path (raises RuntimeError with the compiler output)."""
    workdir = Path(workdir)
    source = workdir / "events_harness_53.cpp"
    source.write_text(harness_source(src))
    exe = workdir / "events_harness_53"
    cmd = [CXX, "-std=c++17", "-O1", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off", f"-I{src}",
           str(source), str(src / "game" / "events" / "floor_env.cpp"), str(src / "core" / "blitz_primitives.cpp"), "-o",
           str(exe)]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr[-6000:])
    return exe
