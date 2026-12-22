"""M5 step 5.2: the proof of what hunts the player (D-126: logic exact; D-143).

The C++ templates of src/game/enemy_loop.h (CreateEnemy, UpdateEnemies, UpdateGlimpses) and src/game/death_loop.h (Kill, the
death screen's pass, RestartGame, TeleportToFloor) are compiled for the host with a RECORDING host. The same scripts are run
by tests/hunt_twin.py, which does not port anything: it INTERPRETS the original game.bb text of those functions with
tests/bb_interp.py (Blitz3D rules: x86 order of sibling operands, the For bound before every pass, non-short-circuit And / Or,
For Each with Delete, a deleted object equal to Null, integer / float typing by the suffix of the declaration). Both print a
trace: every Blitz command that changes something with its arguments as IEEE bit patterns, every Rand / Rnd call with its
range and result, the sound commands, and a STATE line (the Globals and the enemies' fields). The two traces must be equal
line for line, over many ticks and seeds, including a full death, restart and regeneration (CreateMap and CreateGlimpses draw
from the same RNG: their effect is compared as the RNG state and a digest of the plan).

NOT proven here (and why): collisions, picks, visibility, the animation sampling and the audio themselves are the engine's
(M4, tested on the Vita); in this proof they are inputs: a model world with positions that the mutators change in the
simplest repeatable way, and EntityVisible / EntityInView / EntityCollided / LinePick answered from a hash of the tick's
salt. The scene work of RestartGame (freeing and building the floors, the door and the label, the sprites) is one host call
each, compared as a single trace line. The overlay's text drawing is not a command of the host.

Nothing runs on a Vita here; the C++ is the headers the game builds.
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
import hunt_twin  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'

HARNESS = r'''
#include "core/blitz_primitives.h"
#include "game/death_loop.h"
#include "game/enemy_loop.h"
#include "game/generation.h"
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

constexpr int kIds = 8192;

struct Fake {
    GameState *s = nullptr;
    core::blitz::Random rng;
    Section section = Section::Upper;
    unsigned salt = 0;
    int nextId = 100, nextChannel = 1;
    float px[kIds] = {}, py[kIds] = {}, pz[kIds] = {}, yawv[kIds] = {}, rollv[kIds] = {}, animv[kIds] = {};
    float pickedY = 0.0f;

    int Id() { return nextId++; }
    int Oracle(int a, int b, int k) const { return ((Mix({salt, (unsigned)a, (unsigned)b, (unsigned)k}) >> 7) & 7) < 5 ? 1 : 0; }

    // --- the RNG
    int Rand(int a, int b) { const int v = rng.Rand(a, b); std::printf("Rand %d %d %d\n", a, b, v); return v; }
    float Rnd(float a, float b) { const float v = rng.Rnd(a, b); std::printf("Rnd %08x %08x %08x\n", Bits(a), Bits(b), Bits(v)); return v; }
    // --- reads
    float EntityX(int e) { return px[e]; }
    float EntityY(int e) { return py[e]; }
    float EntityZ(int e) { return pz[e]; }
    float EntityYaw(int e) { return yawv[e]; }
    float EntityRoll(int e) { return rollv[e]; }
    float AnimTime(int e) { return animv[e]; }
    bool EntityVisible(int a, int b) { return Oracle(a, b, 1) != 0; }
    bool EnemyVisible(int a, int b) { return EntityVisible(a, b); } // D-163: the real host adds a distance limit first
    bool EntityInView(int e, int c) { return Oracle(e, c, 2) != 0; }
    bool EntityCollided(int e, int t) { return Oracle(e, t, 3) != 0; }
    bool LinePick(float x, float y, float z, float dx, float dy, float dz) {
        const int hit = Oracle((int)(Bits(x) >> 8), (int)(Bits(y) >> 8), 77);
        if (hit) pickedY = static_cast<float>((Mix({salt, 99u}) & 0xFFFFu) / 65536.0 * 4.0 - 2.0);
        std::printf("LinePick %08x %08x %08x %08x %08x %08x %d\n", Bits(x), Bits(y), Bits(z), Bits(dx), Bits(dy), Bits(dz), hit);
        return hit != 0;
    }
    float PickedY() { return pickedY; }
    // --- the scene
    void PositionEntity(int e, float x, float y, float z) { px[e] = x; py[e] = y; pz[e] = z; std::printf("PositionEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void MoveEntity(int e, float x, float y, float z) { px[e] = px[e] + x; py[e] = py[e] + y; pz[e] = pz[e] + z; std::printf("MoveEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void TranslateEntity(int e, float x, float y, float z) { px[e] = px[e] + x; py[e] = py[e] + y; pz[e] = pz[e] + z; std::printf("TranslateEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void RotateEntity(int e, float p, float y, float r) { yawv[e] = y; rollv[e] = r; std::printf("RotateEntity %d %08x %08x %08x\n", e, Bits(p), Bits(y), Bits(r)); }
    void PointEntity(int e, int t) { yawv[e] = (px[t] - px[e]) * 7.0f + (pz[t] - pz[e]); std::printf("PointEntity %d %d\n", e, t); }
    void ScaleEntity(int e, float x, float y, float z) { std::printf("ScaleEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void EntityType(int e, int t) { std::printf("EntityType %d %d\n", e, t); }
    void EntityRadius(int e, float x, float y) { std::printf("EntityRadius %d %08x %08x\n", e, Bits(x), Bits(y)); }
    void EntityTexture(int e, int t) { std::printf("EntityTexture %d %d\n", e, t); }
    void SetAnimTime(int e, float t) {
        float m = std::fmod(t, 305.0f);
        if (m < 0) m = m + 305.0f;
        animv[e] = m;
        std::printf("SetAnimTime %d %08x\n", e, Bits(t));
    }
    int CreatePivot() { const int e = Id(); std::printf("CreatePivot %d\n", e); return e; }
    int LoadMentalMesh() { const int e = Id(); std::printf("LoadAnimMesh %d\n", e); return e; }
    void FreeEntity(int e) { if (e != 0) std::printf("FreeEntity %d\n", e); }
    // --- the camera, light, blur, world
    void AmbientLight(float r, float g, float b) { std::printf("AmbientLight %08x %08x %08x\n", Bits(r), Bits(g), Bits(b)); }
    void CameraFogRange(float n, float f) { std::printf("CameraFogRange %d %08x %08x\n", s->camera, Bits(n), Bits(f)); }
    void UpdateBlur(float p) { std::printf("UpdateBlur %08x\n", Bits(p)); }
    void RenderWorld() { std::printf("RenderWorld\n"); }
    void UpdateWorld() { std::printf("UpdateWorld\n"); }
    // --- the audio
    int PlaySound(int snd) { const int ch = snd != 0 ? nextChannel++ : 0; std::printf("PlaySound %d %d\n", snd, ch); return ch; }
    void StopChannel(int c) { std::printf("StopChannel %d\n", c); }
    void ChannelVolume(int c, float v) { std::printf("ChannelVolume %d %08x\n", c, Bits(v)); }
    void EmitSound(int snd, int e) { std::printf("EmitSound %d %d\n", snd, e); }
    // --- what only the run can do (RestartGame)
    void FreeFloors() { std::printf("FreeFloors\n"); }
    void FreeEnemyEmitter(int e) { std::printf("DEVIATION FreeEntity %d\n", e); }
    void FreeDoorAndLabel() { std::printf("DEVIATION FreeDoorAndLabel\n"); }
    void CreateMap() {
        game::CreateMap(rng, section, s->plan);
        std::string text;
        char buf[96];
        for (int i = 0; i < 211; ++i) {
            std::snprintf(buf, sizeof buf, "act %d %d %d\n", i, s->plan.floorActions[i], s->plan.floorTimer[i]);
            text += buf;
        }
        std::printf("CreateMap rng=%d digest=%08x\n", (int)rng.SeedValue(), Fnv(text));
    }
    void CreateGlimpses() {
        game::CreateGlimpses(rng, section, s->plan);
        std::string text;
        char buf[160];
        for (int k = 0; k < s->plan.glimpseCount; ++k) {
            const GlimpsePlan &g = s->plan.glimpses[k];
            std::snprintf(buf, sizeof buf, "%.9g %.9g %.9g %d\n", (double)g.x, (double)g.y, (double)g.z, (int)g.texture);
            text += buf;
        }
        std::printf("CreateGlimpses rng=%d digest=%08x n=%d\n", (int)rng.SeedValue(), Fnv(text), s->plan.glimpseCount);
        for (int k = 0; k < s->plan.glimpseCount; ++k) {   // the sprites: ids from the counter, which stays where it was
            Glimpse entry;
            entry.obj = nextId + k;
            s->glimpses.Add(entry);
            const GlimpsePlan &g = s->plan.glimpses[k];   // PositionEntity g\obj, nx, ny, nz (CreateGlimpse), not traced
            px[entry.obj] = g.x; py[entry.obj] = g.y; pz[entry.obj] = g.z;
        }
    }
};

static void StateLine(const GameState &s) {
    std::printf("STATE %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", s.PlayerFloor, s.KillTimer, (int)s.GameStarted,
                (int)s.IsPaused, s.PauseTimer, (int)s.PauseBool, (int)s.GAME_END, s.steptimer, s.breathtimer, s.crouchtimer,
                (int)s.IsCrouched, s.introtimer, (int)s.DeepMusicON, (int)s.MUSIC_ON, (int)s.EndingSceneMod, (int)s.DO_ANIMATION);
    std::printf(" %08x %08x %08x %08x", Bits(s.BlurTimer), Bits(s.ZoomTimer), Bits(s.DropSpeed), Bits(s.MusicTimer));
    std::printf(" enemies=%d", s.enemies.Size());
    for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
        const Enemy &e = *s.enemies.Get(h);
        std::printf(" E:%d,%d,%d,%08x,%08x,%d,%08x,%08x,%d,%08x,%08x,%08x", e.obj, e.collider, e.soundemitter, Bits(e.oldX),
                    Bits(e.oldZ), e.dorotation, Bits(e.playerlastx), Bits(e.playerlastz), e.playerlastseen, Bits(e.speed),
                    Bits(e.yspeed), Bits(e.steptimer));
    }
    std::printf(" G:");
    for (int k = 0; k < s.glimpses.Size(); ++k) std::printf("%s%d", k ? "," : "", s.glimpses[k].obj);
    std::printf(" O:");
    for (int k = 0; k < s.objects.Size(); ++k) std::printf("%s%d", k ? "," : "", s.objects[k].mesh);
    std::string text;
    char buf[64];
    for (int i = 0; i < 211; ++i) {
        std::snprintf(buf, sizeof buf, "%d %d %d;", i, s.plan.floorActions[i], s.plan.floorTimer[i]);
        text += buf;
    }
    std::printf(" floors=%08x\n", Fnv(text));
}

static Enemy &Live(GameState &s, int k) {
    int h = s.enemies.First();
    for (int i = 1; i < k; ++i) h = s.enemies.Next(h);
    return *s.enemies.Get(h);
}

static void SetInt(GameState &s, const std::string &n, int v) {
    if (n == "PlayerFloor") s.PlayerFloor = v;
    else if (n == "KillTimer") s.KillTimer = v;
    else if (n == "GameStarted") s.GameStarted = v != 0;
    else if (n == "IsPaused") s.IsPaused = v != 0;
    else if (n == "PauseTimer") s.PauseTimer = v;
    else if (n == "PauseBool") s.PauseBool = v != 0;
    else if (n == "GAME_END") s.GAME_END = v != 0;
    else if (n == "steptimer") s.steptimer = v;
    else if (n == "breathtimer") s.breathtimer = v;
    else if (n == "crouchtimer") s.crouchtimer = v;
    else if (n == "IsCrouched") s.IsCrouched = v != 0;
    else if (n == "introtimer") s.introtimer = v;
    else if (n == "DeepMusicON") s.DeepMusicON = v != 0;
    else if (n == "MUSIC_ON") s.MUSIC_ON = v != 0;
    else if (n == "EndingSceneMod") s.EndingSceneMod = v != 0;
    else if (n == "DO_ANIMATION") s.DO_ANIMATION = v != 0;
    else { std::fprintf(stderr, "set_int %s?\n", n.c_str()); std::exit(3); }
}
static void SetFlt(GameState &s, const std::string &n, float v) {
    if (n == "BlurTimer") s.BlurTimer = v;
    else if (n == "ZoomTimer") s.ZoomTimer = v;
    else if (n == "DropSpeed") s.DropSpeed = v;
    else if (n == "MusicTimer") s.MusicTimer = v;
    else if (n == "up") s.up = v;
    else if (n == "side") s.side = v;
    else { std::fprintf(stderr, "set_flt %s?\n", n.c_str()); std::exit(3); }
}

int main(int, char **argv) {
    static GameState s;
    static Fake h;
    Sounds snd;
    bool server = false;
    const int brightness = 80;
    std::ifstream in(argv[1]);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string c;
        if (!(ls >> c) || c[0] == '#') continue;
        auto hexf = [&]() { std::string w; ls >> w; return FromBits((unsigned)std::stoul(w, nullptr, 16)); };
        if (c == "section") {
            std::string name;
            ls >> name;
            h.section = name == "lower" ? Section::Lower : (name == "second" ? Section::Second : Section::Upper);
            s.~GameState();
            new (&s) GameState();
            h.s = &s;
            s.collider = 2;
            s.camera = 3;
            snd = Sounds();
            snd.DeathSFX = 70;
            snd.NoSFX = 71;
            for (int i = 0; i < 4; ++i) snd.MonsterStepSFX[i] = 60 + i;
            s.MusicChannel = 11;
            s.SoundChannel = 12;
            s.ChaseChannel = 13;
            s.SoundChannelReverb = 14;
            h.nextId = 100;
            h.nextChannel = 1;
            h.salt = 0;
            server = false;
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
        } else if (c == "set_int") {
            std::string n; int v; ls >> n >> v; SetInt(s, n, v);
        } else if (c == "set_flt") {
            std::string n; ls >> n; SetFlt(s, n, hexf());
        } else if (c == "pos") {
            int e; ls >> e;
            h.px[e] = hexf(); h.py[e] = hexf(); h.pz[e] = hexf();
        } else if (c == "rot") {
            int e; ls >> e;
            h.yawv[e] = hexf(); h.rollv[e] = hexf();
        } else if (c == "anim") {
            int e; ls >> e;
            h.animv[e] = hexf();
        } else if (c == "new_glimpse") {
            Glimpse g; ls >> g.obj; s.glimpses.Add(g);
        } else if (c == "new_object") {
            GameObject o; ls >> o.mesh; s.objects.Add(o);
        } else if (c == "premap") {
            game::CreateMap(h.rng, h.section, s.plan);
            game::CreateGlimpses(h.rng, h.section, s.plan);
            for (int k = 0; k < s.plan.glimpseCount; ++k) { Glimpse g; g.obj = 1000 + k; s.glimpses.Add(g); }
            h.nextId = 100;
        } else if (c == "create_enemy") {
            const float x = hexf(), y = hexf(), z = hexf();
            int tex; ls >> tex;
            std::printf("CALL CreateEnemy\n");
            CreateEnemy(s, h, x, y, z, tex);
        } else if (c == "speed") {
            int k; ls >> k; Live(s, k).speed = hexf();
        } else if (c == "step") {
            int k; ls >> k; Live(s, k).steptimer = hexf();
        } else if (c == "field") {
            int k, v; std::string n; ls >> k >> n >> v;
            Enemy &e = Live(s, k);
            if (n == "dorotation") e.dorotation = v;
            else if (n == "playerlastseen") e.playerlastseen = v;
            else if (n == "playerlastx") e.playerlastx = v;
            else if (n == "playerlastz") e.playerlastz = v;
            else if (n == "oldx") e.oldX = v;
            else if (n == "oldz") e.oldZ = v;
            else { std::fprintf(stderr, "field %s?\n", n.c_str()); return 3; }
        } else if (c == "delete_enemy") {
            int k; ls >> k;
            std::printf("CALL DeleteEnemy %d\n", k);
            int hdl = s.enemies.First();
            for (int i = 1; i < k; ++i) hdl = s.enemies.Next(hdl);
            if (hdl >= 0) {   // TestDeleteEnemy: FreeEntity en\collider, FreeEntity en\obj, Delete en
                const Enemy e = *s.enemies.Get(hdl);
                h.FreeEntity(e.collider);
                h.FreeEntity(e.obj);
                s.enemies.Delete(hdl);
            }
        } else if (c == "update_enemies") {
            std::printf("CALL UpdateEnemies\n");
            UpdateEnemies(s, h, snd);
        } else if (c == "update_glimpses") {
            std::printf("CALL UpdateGlimpses\n");
            UpdateGlimpses(s, h, snd);
        } else if (c == "kill_until_restart") {
            int hitPass = 0, quitPass = 0;
            ls >> hitPass;
            if (!(ls >> quitPass)) quitPass = 0;
            int calls = 0;
            bool ended = false;
            for (int n = 0; s.KillTimer > 0 && n < 1000 && !ended; ++n) {
                std::printf("CALL Kill\n");
                if (server) Kill<true>(s, h, snd, brightness); else Kill<false>(s, h, snd, brightness);
                while (s.DeathScreen) {
                    ++calls;
                    const bool keyHit = hitPass != 0 && calls == hitPass;
                    const bool quitKey = quitPass != 0 && calls == quitPass;
                    const DeathStep r = DeathScreenPass(s, h, snd, h.section, brightness, keyHit, quitKey);
                    if (r == DeathStep::Quit) { std::printf("END\n"); ended = true; break; }
                }
            }
        } else if (c == "restart") {
            std::printf("CALL RestartGame\n");
            RestartGame(s, h, h.section, brightness);
        } else if (c == "teleport") {
            int n; ls >> n;
            std::printf("CALL TeleportToFloor %d\n", n);
            TeleportToFloor(s, h, n);
        } else if (c == "playstate") {
            int v; ls >> v; server = v != 0;
        } else if (c == "state") {
            StateLine(s);
        } else {
            std::fprintf(stderr, "unknown command %s\n", c.c_str());
            return 3;
        }
    }
    return 0;
}
'''


def fb(x):
    """A float as the 8 hex digits the scripts use (rounded to single)."""
    return '%08x' % hunt_twin.bits(hunt_twin.f32(x))


TEX = (7, 8, 9, 10, 11)       # the five NPC texture ids of the model (mental, 173, eyekiller, clothwander, unknown)
SPEEDS = (0.0, 0.013, 0.035, 0.01, 0.0166)
FIRST_ENEMY_POOL_LIMIT = 14   # stay under the pool of 16 (CreateEnemy answers Null beyond it; the original has no limit)


def enemy_script(seed, ticks, section='upper'):
    """A run of UpdateEnemies and UpdateGlimpses ticks: enemies made and removed, the player moving, the globals the
    functions read changing (PlayerFloor, KillTimer, BlurTimer, EndingSceneMod, DO_ANIMATION)."""
    r = random.Random(seed * 7919 + 17)
    floor = r.randint(4, 60)
    cx, cz = r.uniform(1.0, 7.0), r.uniform(-6.0, 0.0)
    cy = -(floor - 1) * 2 - 1.0 + 0.0
    lines = [f'section {section}', f'rng {seed}', f'set_int PlayerFloor {floor}',
             f'set_flt BlurTimer {fb(r.choice([0.0, 100.0, 200.0]))}', f'set_flt ZoomTimer {fb(r.uniform(-300, 300))}']

    def place_player():
        nonlocal cx, cz
        cx = r.uniform(0.5, 7.5)
        cz = r.uniform(-7.0, 1.0)
        lines.append(f'pos 2 {fb(cx)} {fb(cy)} {fb(cz)}')
        lines.append(f'pos 3 {fb(cx)} {fb(cy + 0.58)} {fb(cz)}')

    place_player()
    for k in range(12):                      # glimpses on the floors around the player's
        fl = floor + r.randint(-3, 4)
        gy = -(fl - 1) * 2 - 1.0
        lines.append(f'new_glimpse {200 + k}')
        lines.append(f'pos {200 + k} {fb(r.randint(0, 8) + 0.5)} {fb(gy)} {fb(r.randint(-7, 5) + 0.5)}')
    live = 0

    def new_enemy():
        nonlocal live
        x, z = cx + r.uniform(-4, 4), cz + r.uniform(-4, 4)
        lines.append(f'create_enemy {fb(x)} {fb(cy - 0.5)} {fb(z)} {r.choice(TEX)}')
        live += 1
        lines.append(f'speed {live} {fb(r.choice(SPEEDS))}')
        if r.random() < 0.5:
            lines.append(f'step {live} {fb(r.uniform(0.0, 0.69))}')
        # live is only an upper bound after deletions of the middle ones; the script keeps `live` exact below

    for _ in range(r.randint(3, 6)):
        new_enemy()
    for t in range(ticks):
        lines.append(f'salt {r.randrange(1 << 30)}')
        if r.random() < 0.06:
            place_player()
        if r.random() < 0.02:
            floor = max(1, floor + r.choice((-1, 1)))
            lines.append(f'set_int PlayerFloor {floor}')
        if r.random() < 0.01:
            lines.append(f'set_int KillTimer {r.choice((0, 1, 5))}')
        if r.random() < 0.04:
            lines.append(f'set_flt BlurTimer {fb(r.choice((0.0, 50.0, 159.0, 160.0, 161.0, 300.0)))}')
        if r.random() < 0.01:
            lines.append(f'set_int EndingSceneMod {r.choice((0, 1))}')
        if r.random() < 0.02:
            lines.append(f'set_int DO_ANIMATION {r.choice((0, 1, 1))}')
        if r.random() < 0.012 and live < FIRST_ENEMY_POOL_LIMIT:
            new_enemy()
        if r.random() < 0.012 and live > 0:
            k = r.randint(1, live)
            lines.append(f'delete_enemy {k}')
            live -= 1
        if live and r.random() < 0.03:
            lines.append(f'speed {r.randint(1, live)} {fb(r.choice(SPEEDS))}')
        if live and r.random() < 0.02:
            lines.append(f'field {r.randint(1, live)} dorotation {r.choice((0, 1))}')
        if live and r.random() < 0.02:
            lines.append(f'field {r.randint(1, live)} playerlastseen {r.choice((0, 1))}')
        lines.append('update_enemies')
        lines.append('update_glimpses')
        if t % 25 == 0 or t == ticks - 1:
            lines.append('state')
    return lines


def death_script(seed, section, hit_pass, quit_pass=0, server=False, enemies=3, after=40):
    """Kill until the death screen's restart key, the RestartGame that follows and `after` ticks of the new life."""
    r = random.Random(seed * 104729 + hit_pass)
    lines = [f'section {section}', f'rng {seed}', 'premap']
    # state the original keeps over a restart is set to values a reset would change
    lines += ['set_int GameStarted 1', 'set_int DeepMusicON 1', 'set_int introtimer 0', 'set_int steptimer 20',
              'set_int breathtimer 5', 'set_int crouchtimer 3', 'set_int IsCrouched 1', 'set_int PauseTimer 55',
              'set_int PauseBool 1', 'set_int IsPaused 0', 'set_int GAME_END 1', 'set_int MUSIC_ON 0',
              f'set_flt ZoomTimer {fb(r.uniform(-300, 300))}', f'set_flt BlurTimer {fb(r.uniform(0, 160))}',
              f'set_flt up {fb(r.uniform(-0.1, 0.1))}', f'set_flt side {fb(r.uniform(-0.1, 0.1))}',
              f'set_flt MusicTimer {fb(r.uniform(0, 99))}', f'set_flt DropSpeed {fb(-0.05)}',
              f'set_int PlayerFloor {r.randint(2, 90)}']
    cx, cy, cz = r.uniform(1, 7), -r.uniform(3, 150), r.uniform(-6, 0)
    lines += [f'pos 2 {fb(cx)} {fb(cy)} {fb(cz)}', f'rot 2 {fb(r.uniform(-180, 180))} {fb(r.uniform(-20, 20))}',
              f'pos 3 {fb(cx)} {fb(cy + 0.58)} {fb(cz)}', f'rot 3 {fb(r.uniform(-180, 180))} {fb(r.uniform(-20, 20))}']
    for k in range(enemies):
        lines.append(f'create_enemy {fb(cx + k)} {fb(cy - 0.5)} {fb(cz - k)} {TEX[k % 5]}')
        lines.append(f'speed {k + 1} {fb(SPEEDS[k % 5])}')
    for k in range(5):
        lines.append(f'new_object {3000 + k}')
    lines.append('state')
    if server:
        lines.append('playstate 1')
    lines.append(f'salt {r.randrange(1 << 30)}')
    lines.append(f'set_int KillTimer 1')
    lines.append(f'kill_until_restart {hit_pass}' + (f' {quit_pass}' if quit_pass else ''))
    lines.append('state')
    if not quit_pass:
        lines.append('create_enemy 40000000 c0000000 40400000 7')   # the new life: the entity ids go on from where they were
        for t in range(after):
            lines.append(f'salt {r.randrange(1 << 30)}')
            lines.append('update_enemies')
            lines.append('update_glimpses')
        lines.append('state')
    return lines


def teleport_script(seed):
    r = random.Random(seed)
    lines = ['section upper', f'rng {seed}', 'set_int PlayerFloor 3', 'pos 2 0 0 0']
    for n in [0, 1, 2, 3, 49, 50, 99, 100, 199, 200, 201, 210] + [r.randint(0, 210) for _ in range(40)]:
        lines.append(f'teleport {n}')
        lines.append('state')
    return lines


def normalised(cpp_lines):
    """The C++ trace without the lines that mark a DEVIATION(D-142 / D-143): freeing the enemies' emitters and the old
    door and label, which the original leaks."""
    return [x for x in cpp_lines if not x.startswith('DEVIATION ')]


class HuntLoopProof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='hunt_loop_')
        harness = Path(cls.tmp) / 'harness.cpp'
        harness.write_text(HARNESS)
        cls.exe = Path(cls.tmp) / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-ffp-contract=off', f'-I{SRC}',
               str(harness), str(SRC / 'game' / 'generation.cpp'), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o',
               str(cls.exe)]
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError('compiling the hunt loop harness failed:\n' + result.stderr[-4000:])
        cls.twin = hunt_twin.Twin()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def compare(self, name, lines):
        path = Path(self.tmp) / f'{name}.txt'
        path.write_text('\n'.join(lines) + '\n')
        out = subprocess.run([str(self.exe), str(path)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stderr[-600:])
        cpp = normalised(out.stdout.splitlines())
        twin = self.twin.run(lines)
        self.assertGreater(len(cpp), 0)
        for k, (a, b) in enumerate(zip(twin, cpp)):
            if a != b:
                lo = max(0, k - 5)
                self.fail(f'{name}: first difference at trace line {k}\n  twin: {a}\n  C++ : {b}\n  before it (twin): '
                          + '\n    '.join(twin[lo:k]))
        self.assertEqual(len(twin), len(cpp), f'{name}: the traces differ in length')
        return cpp

    # -- enemies and glimpses ------------------------------------------------------------------------------------------
    def test_enemies_and_glimpses_over_many_ticks(self):
        total = {'Rand': 0, 'EmitSound': 0, 'FreeEntity': 0, 'PointEntity': 0, 'SetAnimTime': 0, 'TranslateEntity': 0}
        for seed in range(1, 9):
            trace = self.compare(f'enemies_{seed}', enemy_script(seed, 500))
            for line in trace:
                head = line.split(' ', 1)[0]
                if head in total:
                    total[head] += 1
        # the scenarios reach the branches: step sounds, glimpses that vanish (with and without NoSFX), animation, falling
        for name, n in total.items():
            self.assertGreater(n, 50, name)

    def test_enemies_in_the_lower_sector_and_the_second_area_too(self):
        for seed, section in ((21, 'lower'), (22, 'second')):
            self.compare(f'enemies_{section}', enemy_script(seed, 300, section))

    def test_the_glimpse_draws_rand_0_15_on_every_tick_for_a_glimpse_in_the_window(self):
        # no short-circuit: Rand(0,15) is drawn even when the distance test is already true or false (game.bb:2146)
        lines = ['section upper', 'rng 3', 'set_int PlayerFloor 10', 'pos 2 40000000 c1a40000 c0000000',
                 'pos 3 40000000 c1a40000 c0000000', 'new_glimpse 200', f'pos 200 {fb(4.0)} {fb(-19.0)} {fb(-2.0)}']
        for t in range(20):
            lines += [f'salt {t * 977 + 1}', 'update_glimpses']
        trace = self.compare('glimpse_draws', lines)
        draws = [x for x in trace if x.startswith('Rand 0 15')]
        self.assertGreaterEqual(len(draws), 1)

    # -- death and restart ---------------------------------------------------------------------------------------------
    def test_death_screen_and_restart_in_every_section(self):
        for section in ('upper', 'lower', 'second'):
            for seed, hit in ((1, 1), (2, 7), (3, 40)):
                trace = self.compare(f'death_{section}_{seed}', death_script(seed, section, hit))
                joined = '\n'.join(trace)
                self.assertIn('FreeFloors', joined)
                self.assertIn('CreateMap rng=', joined)
                self.assertIn('CreateGlimpses rng=', joined)
                self.assertIn('PlaySound 70 1', joined)          # DeathSFX at KillTimer = 1
                self.assertEqual(joined.count('UpdateBlur 3f800000'), hit)   # one 1.00 blur per pass of the loop

    def test_restart_without_enemies_and_objects_and_the_first_tick_after_it(self):
        self.compare('death_empty', death_script(5, 'upper', 3, enemies=0, after=10))

    def test_a_restart_that_is_called_directly(self):
        for section in ('upper', 'lower', 'second'):
            lines = ['section ' + section, 'rng 9', 'premap', 'create_enemy 40000000 c1a00000 c0000000 8', 'new_object 3001',
                     'set_int KillTimer 300', 'state', 'restart', 'state']
            self.compare(f'restart_{section}', lines)

    def test_the_quit_key_ends_the_program(self):
        trace = self.compare('death_quit', death_script(7, 'upper', 9, quit_pass=5))
        self.assertEqual(trace.count('END'), 1)
        self.assertNotIn('CreateMap rng=', '\n'.join(trace))
        # both keys on one pass: the restart key sets its flag, the quit key ends the program first (game.bb:5521-5527)
        both = self.compare('death_both', death_script(7, 'upper', 4, quit_pass=4))
        self.assertEqual(both.count('END'), 1)
        self.assertNotIn('CreateMap rng=', '\n'.join(both))

    def test_the_multiplayer_respawn_branch_matches_for_the_server_instantiation(self):
        # not reachable in the solo game (PlayState is GAME_SOLO, D-104): proven so that it is right if it is ever needed
        for seed in (1, 2, 3, 4):
            trace = self.compare(f'death_server_{seed}', death_script(seed, 'upper', 1, server=True, after=3))
            joined = '\n'.join(trace)
            self.assertIn('LinePick', joined)
            self.assertIn('Rnd ', joined)
            self.assertNotIn('CreateMap rng=', joined)

    def test_teleport_to_floor(self):
        for seed in (1, 2):
            self.compare(f'teleport_{seed}', teleport_script(seed))


class EnemyPoolReport(unittest.TestCase):
    def test_the_estimate_of_the_enemies_alive_at_once_fits_the_pool(self):
        import contextlib
        import io
        import enemy_pool_report
        sys.argv = ['enemy_pool_report.py', '8']
        with contextlib.redirect_stdout(io.StringIO()) as out:
            bound = enemy_pool_report.main()
        self.assertIn('worst map: persistent', out.getvalue())
        self.assertLessEqual(bound, 16)      # the pool of kMaxEnemies = 16 (src/game/entities.h)


class HuntLoopByHand(unittest.TestCase):
    """The rules of this step as numbers a reader can check against game.bb without running anything."""

    def test_the_death_timings(self):
        # Kill: DeathSFX at KillTimer 1, the camera falls until 89, the red fade until 150, black until 240, the screen from 241
        lines = ['section upper', 'rng 1', 'premap', 'set_int KillTimer 1', 'pos 2 0 0 0', 'rot 2 0 0', 'pos 3 0 0 0',
                 'rot 3 0 0', 'kill_until_restart 1']
        trace = HuntLoopProof.twin.run(lines) if hasattr(HuntLoopProof, 'twin') else hunt_twin.Twin().run(lines)
        names = [x.split(' ')[0] for x in trace]
        self.assertEqual(names.count('CALL'), 240)               # KillTimer 1 -> 241: the 240th call enters the screen
        self.assertEqual(names.count('RotateEntity'), 88 + 1)    # the camera: KillTimer 2..89, and RestartGame's collider turn
        self.assertEqual(trace[1], 'PlaySound 70 1')              # DeathSFX at KillTimer = 1 (game.bb:5430)
        self.assertEqual(trace[2], 'AmbientLight %s %s %s' % (fb(253), fb(98), fb(98)))  # 255-2, 100-2, 100-2 (5434)

    def test_a_deleted_enemy_reads_as_null_and_a_new_one_does_not_take_its_place(self):
        # game/entities.h HandlePool: the Blitz semantics UpdateFloors relies on (`If CurrEnemy <> Null`, stale handles)
        harness = r'''
#include "game/entities.h"
#include <cstdio>
int main() {
    game::HandlePool<int, 3> pool;
    const int a = pool.Create(), b = pool.Create(), c = pool.Create();
    std::printf("%d %d %d full=%d\n", a, b, c, pool.Create());
    pool.Delete(b);
    std::printf("dead=%d alive_a=%d size=%d\n", pool.Get(b) == nullptr, pool.Get(a) != nullptr, pool.Size());
    const int d = pool.Create();                       // takes the freed slot but not the old handle
    std::printf("d=%d stale=%d new=%d\n", d, pool.Get(b) != nullptr, pool.Get(d) != nullptr);
    std::printf("order:");
    for (int h = pool.First(); h >= 0; h = pool.Next(h)) std::printf(" %d", h);
    std::printf("\nnext after dead %d: %d\n", b, pool.Next(b));
    pool.Delete(b); pool.Delete(-1); pool.Delete(99);   // Delete of Null, of a dead object, of a stranger: nothing
    std::printf("size=%d\n", pool.Size());
}
'''
        tmp = tempfile.mkdtemp(prefix='pool_')
        try:
            src = Path(tmp) / 'pool.cpp'
            src.write_text(harness)
            exe = Path(tmp) / 'pool'
            r = subprocess.run([CXX, '-std=c++17', f'-I{SRC}', str(src), '-o', str(exe)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr[-1500:])
            out = subprocess.run([str(exe)], capture_output=True, text=True).stdout.splitlines()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        self.assertEqual(out[0], '0 1 2 full=-1')
        self.assertEqual(out[1], 'dead=1 alive_a=1 size=2')
        self.assertEqual(out[2], 'd=3 stale=0 new=1')
        self.assertEqual(out[3], 'order: 0 2 3')           # creation order; the new object comes last, as New does in Blitz
        self.assertEqual(out[4], 'next after dead 1: 2')
        self.assertEqual(out[5], 'size=3')


if __name__ == '__main__':
    unittest.main()
