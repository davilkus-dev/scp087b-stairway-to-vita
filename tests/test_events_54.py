"""M5 step 5.4: the proof of the set pieces and the intro (D-126: logic exact; D-145).

The C++ templates of src/game/events/{elevator,room_events,ending}_loop.h (ELEVATOR_START, ELEVATOR, 173_2, BIGSTAIRSROOM,
TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2, with the passes of the two blocking loops) and src/game/intro_loop.h (the
done screen and the intro) are compiled for the host with a RECORDING host, together with the REAL src/game/update_floors.cpp
(the dispatcher with its resume hook; the handlers of the other 36 events are empty stubs). The same scripts are run by
tests/events_twin_54.py, which does not port anything: it INTERPRETS the original text of UpdateFloors (the whole function,
game.bb:2885-5339, every event of it), CreateEnemy, CreateObject, Animate2, Distance2, TeleportToFloor and the intro (730-799)
with tests/bb_interp.py (Blitz3D rules). Both print a trace: every Blitz command that changes something with its arguments
as IEEE bit patterns, every Rand / Rnd call with its range and result, the sound and 2D commands, and STATE lines (the Globals
the events write, the enemies' fields, the objects). The two traces must be equal line for line, over many ticks and seeds,
through every event and both endings from the first FloorTimer to the last: the white-out of the first ending and the credits
of the second run as the original's loops in the twin and as sequences of passes plus the resume of UpdateFloors in C++.

The scenarios are written against the twin: each reads the twin's state (where a button is, which enemy exists) to choose the
next stimulus, and the lines it made are what the C++ side replays (a stimulus is data, not logic).

NOT proven here (and why): collisions, picks, visibility, the audio and the drawing itself are the engine's (M3, M4, tested
there and on the Vita); here they are inputs (a model world and hash oracles). The clock of the loops (game/sequence_clock.h) is
checked by its own test below; what the run draws for a screen (game/run_overlay.cpp) is not a command of the host.

Nothing runs on a Vita here; the C++ is the headers the game builds.
"""
import random
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import events_twin_54 as et  # noqa: E402
from events_twin_54 import Driver, fb, f32  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'

# the handlers of update_floors.cpp that are not this step's: empty in the harness
MINE = {'ActElevatorStartAll', 'ActElevatorPlayer', 'Act173_2All', 'Act173_2Player', 'ActBigStairsRoomAll',
        'ActTransitionAll', 'ActIllusionsAll', 'ActIllusions2All', 'ActEndingAll', 'ActEnding2All'}


def other_handlers():
    text = (SRC / 'game/update_floors.cpp').read_text()
    names = sorted(set(re.findall(r'\b(Act\w+)\(g, env\);', text)) - MINE)
    return ''.join(f'void {n}(GameContext &, const FloorEnv &) {{}}\n' for n in names)


HARNESS = r'''
#include "core/blitz_primitives.h"
#include "game/death_loop.h"
#include "game/enemy_loop.h"
#include "game/events/elevator_loop.h"
#include "game/events/ending_loop.h"
#include "game/events/room_events_loop.h"
#include "game/game_context.h"
#include "game/intro_loop.h"
#include "game/sequence_clock.h"
#include "game/update_floors.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace game;

static unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float FromBits(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }
static unsigned Mix(std::initializer_list<unsigned> vals) {
    unsigned h = 0x811C9DC5u;
    for (unsigned v : vals) {
        h ^= v; h *= 0x01000193u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    }
    return h;
}
static unsigned Fnv(const std::string &text) {
    unsigned h = 0x811C9DC5u;
    for (unsigned char c : text) { h ^= c; h *= 0x01000193u; }
    return h;
}

constexpr int kIds = 8192;
constexpr int kCollider = 2, kCamera = 3;

struct Fake {
    GameState *s = nullptr;
    core::blitz::Random rng;
    unsigned salt = 0;
    int nextId = 100, nextChannel = 1;
    bool mouse = false;
    float px[kIds] = {}, py[kIds] = {}, pz[kIds] = {}, yawv[kIds] = {}, rollv[kIds] = {}, animv[kIds] = {};
    // the intro
    bool introMode = false;
    int keyhitAt = 0, keyhitN = 0, playingPolls = 0;
    std::map<int, int> pollsLeft;

    int Id() { return nextId++; }
    int Oracle(int a, int b, int k) const { return ((Mix({salt, (unsigned)a, (unsigned)b, (unsigned)k}) >> 7) & 7) < 5 ? 1 : 0; }

    int Rand(int a, int b) { const int v = rng.Rand(a, b); std::printf("Rand %d %d %d\n", a, b, v); return v; }
    float Rnd(float a, float b) { const float v = rng.Rnd(a, b); std::printf("Rnd %08x %08x %08x\n", Bits(a), Bits(b), Bits(v)); return v; }
    float EntityX(int e) { return px[e]; }
    float EntityY(int e) { return py[e]; }
    float EntityZ(int e) { return pz[e]; }
    float EntityYaw(int e) { return yawv[e]; }
    float EntityRoll(int e) { return rollv[e]; }
    float AnimTime(int e) { return animv[e]; }
    bool EntityVisible(int a, int b) { return Oracle(a, b, 1) != 0; }
    bool EnemyVisible(int a, int b) { return EntityVisible(a, b); } // D-163: the real host adds a distance limit first
    bool EntityInView(int e, int c) { return Oracle(e, c, 2) != 0; }
    bool MouseDown1() { return mouse; }
    bool ChannelPlaying(int ch) {
        if (introMode) {
            int &left = pollsLeft[ch];
            if (left > 0) { --left; return true; }
            return false;
        }
        return Oracle(ch, 0, 4) != 0;
    }
    bool KeyHit57() { ++keyhitN; return keyhitAt != 0 && keyhitN == keyhitAt; }

    void PositionEntity(int e, float x, float y, float z) { px[e] = x; py[e] = y; pz[e] = z; std::printf("PositionEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void MoveEntity(int e, float x, float y, float z) { px[e] = px[e] + x; py[e] = py[e] + y; pz[e] = pz[e] + z; std::printf("MoveEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void TranslateEntity(int e, float x, float y, float z) { px[e] = px[e] + x; py[e] = py[e] + y; pz[e] = pz[e] + z; std::printf("TranslateEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void RotateEntity(int e, float p, float y, float r) { yawv[e] = y; rollv[e] = r; std::printf("RotateEntity %d %08x %08x %08x\n", e, Bits(p), Bits(y), Bits(r)); }
    void TurnEntity(int e, float p, float y, float r) { std::printf("TurnEntity %d %08x %08x %08x\n", e, Bits(p), Bits(y), Bits(r)); }
    void ScaleEntity(int e, float x, float y, float z) { std::printf("ScaleEntity %d %08x %08x %08x\n", e, Bits(x), Bits(y), Bits(z)); }
    void EntityType(int e, int t) { std::printf("EntityType %d %d\n", e, t); }
    void EntityRadius(int e, float x, float y) { std::printf("EntityRadius %d %08x %08x\n", e, Bits(x), Bits(y)); }
    void EntityTexture(int e, int t) { std::printf("EntityTexture %d %d\n", e, t); }
    void EntityFX(int e, int fx) { std::printf("EntityFX %d %d\n", e, fx); }
    void SetAnimTime(int e, float t) {
        float m = std::fmod(t, 305.0f);
        if (m < 0) m = m + 305.0f;
        animv[e] = m;
        std::printf("SetAnimTime %d %08x\n", e, Bits(t));
    }
    int CreatePivot() { const int e = Id(); std::printf("CreatePivot %d\n", e); return e; }
    int LoadMentalMesh() { const int e = Id(); std::printf("LoadAnimMesh %d\n", e); return e; }
    void FreeEntity(int e) { if (e != 0) std::printf("FreeEntity %d\n", e); }
    int CreateObject() {
        const int e = Id();
        std::printf("CreateCube %d\n", e);
        GameObject o; o.mesh = e; s->objects.Add(o);
        return e;
    }
    int LoadTexture(const char *path) { const int t = Id(); std::printf("LoadTexture %s %d\n", path, t); return t; }
    void ScaleTexture(int t, float u, float v) { std::printf("ScaleTexture %d %08x %08x\n", t, Bits(u), Bits(v)); }
    void AmbientLight(float r, float g, float b) { std::printf("AmbientLight %08x %08x %08x\n", Bits(r), Bits(g), Bits(b)); }
    void CameraFogRange(float n, float f) { std::printf("CameraFogRange %d %08x %08x\n", s->camera, Bits(n), Bits(f)); }
    void CameraRange(float n, float f) { std::printf("CameraRange %d %08x %08x\n", s->camera, Bits(n), Bits(f)); }
    void CameraFogColor(float r, float g, float b) { std::printf("CameraFogColor %d %08x %08x %08x\n", s->camera, Bits(r), Bits(g), Bits(b)); }
    void CameraZoom(float z) { std::printf("CameraZoom %d %08x\n", s->camera, Bits(z)); }
    void UpdateBlur(float p) { std::printf("UpdateBlur %08x\n", Bits(p)); }
    void RenderWorld() { std::printf("RenderWorld\n"); }
    void UpdateWorld() { std::printf("UpdateWorld\n"); }
    float EntityHandle(int e) const { return static_cast<float>(e); }
    int PlaySound(int snd) { const int ch = snd != 0 ? nextChannel++ : 0; if (snd != 0) pollsLeft[ch] = playingPolls; std::printf("PlaySound %d %d\n", snd, ch); return ch; }
    int EmitSound(int snd, int e) { const int ch = snd != 0 ? nextChannel++ : 0; std::printf("EmitSound %d %d %d\n", snd, e, ch); return ch; }
    void StopChannel(int c) { std::printf("StopChannel %d\n", c); }
    void ChannelVolume(int c, float v) { std::printf("ChannelVolume %d %08x\n", c, Bits(v)); }
    void LoopSound(int snd) { std::printf("LoopSound %d\n", snd); }
    void Cls() { std::printf("Cls\n"); }
    void Flip() { std::printf("Flip\n"); }
    void Delay(int ms) { std::printf("Delay %d\n", ms); }
    void Color(int r, int g, int b) { std::printf("Color %d %d %d\n", r, g, b); }
    void SetFont(int f) { std::printf("SetFont %s\n", f == set_pieces::kFontPretext ? "pretext" : "hud"); }
    void DrawLogo(int x, int y) { std::printf("DrawLogo %d %d\n", x, y); }
    void Text(int x, int y, const char *t, bool cx) { std::printf("Text %d %d %s %d\n", x, y, t, cx ? 1 : 0); }
    int GraphicsWidth() const { return 960; }
    int GraphicsHeight() const { return 544; }
    int LogoWidth() const { return 960; }
    int LogoHeight() const { return 540; }
    void DrawDone(int x, int y) { std::printf("DrawDone %d %d\n", x, y); }
    void DrawIntroImage(int i, int x, int y) { std::printf("DrawIntroImage %d %d %d\n", i, x, y); }
    int DoneWidth() const { return 640; }
    int DoneHeight() const { return 480; }
    int IntroWidth(int) const { return 960; }
    int IntroHeight(int) const { return 540; }
    void PutProgress(const char *what, const char *value) { std::printf("PutINIValue %s %s\n", what, value); }
    void NullEnemy(const char *where) { std::printf("NULL_ENEMY %s\n", where); }

    // enemies: the templates of enemy_loop.h, as the game's host does through game::CreateEnemy / DeleteEnemy
    int CreateEnemy(float x, float y, float z, int tex) { return game::CreateEnemy(*s, *this, x, y, z, tex); }
    void DeleteEnemy(int handle, bool objFirst) {
        Enemy *e = s->enemies.Get(handle);
        if (e == nullptr) return;
        FreeEntity(objFirst ? e->obj : e->collider);
        FreeEntity(objFirst ? e->collider : e->obj);
        DeleteEnemyObject(handle);
    }
    void DeleteEnemyObject(int handle) {
        Enemy *e = s->enemies.Get(handle);
        if (e == nullptr) return;
        std::printf("DEVIATION FreeEntity %d\n", e->soundemitter);
        s->enemies.Delete(handle);
    }
    void TeleportToFloor(int n) { game::TeleportToFloor(*s, *this, n); }
};

static GameState gState;
static Fake gFake;
static Sounds gSnd;
static set_pieces::EventAssets gTex;
static const int gBrightness = 80;

static int Hv(int v) { return v < 0 ? 0 : v; }

static void StateLine(const GameState &s) {
    std::printf("STATE %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", s.PlayerFloor, s.KillTimer, (int)s.DO_ANIMATION,
                (int)s.MUSIC_ON, (int)s.GAME_END, (int)s.CanMove, s.AmbientTimer, s.MatchTimer, s.EndingFogLight,
                (int)s.EndingSceneMod, (int)s.DeepMusicON, (int)s.MusicChannel, (int)s.SoundChannel,
                (int)s.SoundChannelReverb, (int)s.ChaseChannel, (int)s.QUIT);
    std::printf(" %d %d %d %d %d %d %d %d %d %d %d %d", Hv(s.door), Hv(s.door1), Hv(s.door2), Hv(s.btn), Hv(s.btn1),
                Hv(s.btn2), Hv(s.btn3), Hv(s.btn4), Hv(s.btn5), Hv(s.wall), Hv(s.platform1), Hv(s.platform2));
    std::printf(" %08x %08x %08x %08x %08x %08x %08x %08x", Bits(s.BlurTimer), Bits(s.MusicTimer), Bits(s.Stamina),
                Bits(s.camshake), Bits(s.EndingFogRange), Bits(s.SpeedLimit), Bits(s.DropSpeed), Bits(s.ZoomTimer));
    std::printf(" second=%d lower=%d", s.section == Section::Second ? 1 : 0, s.section == Section::Lower ? 1 : 0);
    const int vars[7] = {s.CurrEnemy, s.EnemyMental, s.EnemyRedmist, s.EnemyClothwander, s.EnemyClothwander2,
                         s.EnemyClothwander3, s.EnemyClothwander4};
    std::printf(" vars=");
    for (int k = 0; k < 7; ++k) {
        const Enemy *e = s.enemies.Get(vars[k]);
        std::printf("%s%d", k ? "," : "", e != nullptr ? e->collider : 0);
    }
    std::printf(" enemies=%d", s.enemies.Size());
    for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
        const Enemy &e = *s.enemies.Get(h);
        std::printf(" E:%d,%d,%d,%d,%d,%d,%d,%d,%d,%08x,%08x,%08x", e.obj, e.collider, e.soundemitter, e.oldX, e.oldZ,
                    e.dorotation, e.playerlastx, e.playerlastz, e.playerlastseen, Bits(e.speed), Bits(e.yspeed), Bits(e.steptimer));
    }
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

// the real dispatcher needs a GameContext; only `s` is ever used by the harness' handlers
alignas(16) static unsigned char gDummy[64];
static GameContext MakeContext() {
    return GameContext{gState,
                       *reinterpret_cast<scene::Scene *>(gDummy),
                       *reinterpret_cast<collision::World *>(gDummy),
                       *reinterpret_cast<FloorStack *>(gDummy),
                       gFake.rng,
                       *reinterpret_cast<GameAudio *>(gDummy),
                       gSnd,
                       *reinterpret_cast<const GameResources *>(gDummy),
                       *reinterpret_cast<const PlayerSettings *>(gDummy),
                       *reinterpret_cast<GameLog *>(gDummy)};
}
static set_pieces::Ctx<Fake> Ctx() { return set_pieces::Ctx<Fake>{gState, gFake, gSnd, gTex, gBrightness}; }

namespace game {
void ActElevatorStartAll(GameContext &, const FloorEnv &env) { set_pieces::ElevatorStartAll(Ctx(), env); }
void ActElevatorPlayer(GameContext &, const FloorEnv &env) { set_pieces::ElevatorPlayer(Ctx(), env); }
void Act173_2All(GameContext &, const FloorEnv &env) { set_pieces::Act173_2All(Ctx(), env); }
void Act173_2Player(GameContext &, const FloorEnv &env) { set_pieces::Act173_2Player(Ctx(), env); }
void ActBigStairsRoomAll(GameContext &, const FloorEnv &env) { set_pieces::BigStairsRoomAll(Ctx(), env); }
void ActTransitionAll(GameContext &, const FloorEnv &env) { set_pieces::TransitionAll(Ctx(), env); }
void ActIllusionsAll(GameContext &, const FloorEnv &env) { set_pieces::IllusionsAll(Ctx(), env); }
void ActIllusions2All(GameContext &, const FloorEnv &env) { set_pieces::Illusions2All(Ctx(), env); }
void ActEndingAll(GameContext &, const FloorEnv &env) { set_pieces::EndingAll(Ctx(), env); }
void ActEnding2All(GameContext &, const FloorEnv &env) { set_pieces::Ending2All(Ctx(), env); }
@OTHERS@
} // namespace game

// One tick as game::Run::Impl::Tick runs it: UpdateFloors; if a handler began a loop, its passes, then UpdateFloors again from
// that floor (the resume), and so on.
static long gPasses = 0;
static void Tick54() {
    GameContext g = MakeContext();
    UpdateFloors(g, -1);
    for (int guard = 0; SequencePending(gState) && guard < 8; ++guard) {
        const set_pieces::Ctx<Fake> c = Ctx();
        int floor;
        if (gState.events.ending.whiteout) {
            floor = gState.events.ending.floor;
            while (!set_pieces::EndingWhiteoutPass(c)) ++gPasses;
        } else {
            floor = gState.events.ending_2.floor;
            while (!set_pieces::Ending2CreditsPass(c, floor)) ++gPasses;
        }
        ++gPasses;
        UpdateFloors(g, floor);
    }
}

static void SetInt(GameState &s, const std::string &n, int v) {
    if (n == "PlayerFloor") s.PlayerFloor = v;
    else if (n == "KillTimer") s.KillTimer = v;
    else if (n == "AmbientTimer") s.AmbientTimer = v;
    else if (n == "MatchTimer") s.MatchTimer = v;
    else if (n == "DO_ANIMATION") s.DO_ANIMATION = v != 0;
    else if (n == "MUSIC_ON") s.MUSIC_ON = v != 0;
    else if (n == "GAME_END") s.GAME_END = v != 0;
    else if (n == "CanMove") s.CanMove = v != 0;
    else if (n == "QUIT") s.QUIT = v != 0;
    else if (n == "EndingSceneMod") s.EndingSceneMod = v != 0;
    else if (n == "EndingFogLight") s.EndingFogLight = v;
    else if (n == "DeepMusicON") s.DeepMusicON = v != 0;
    else { std::fprintf(stderr, "set_int %s?\n", n.c_str()); std::exit(3); }
}
static void SetFlt(GameState &s, const std::string &n, float v) {
    if (n == "BlurTimer") s.BlurTimer = v;
    else if (n == "MusicTimer") s.MusicTimer = v;
    else if (n == "Stamina") s.Stamina = v;
    else if (n == "camshake") s.camshake = v;
    else if (n == "DropSpeed") s.DropSpeed = v;
    else if (n == "ZoomTimer") s.ZoomTimer = v;
    else if (n == "shakeZ") s.shakeZ = v;
    else if (n == "side") s.side = v;
    else { std::fprintf(stderr, "set_flt %s?\n", n.c_str()); std::exit(3); }
}
static void SetSound(const std::string &n, int id) {
#define S(x) if (n == #x) { gSnd.x = id; return; }
    S(StoneSFX) S(MusicElevator) S(AmbientCaveSFX) S(RoarSFX) S(TransitionSFX) S(WaitSFX) S(DontlookSFX) S(DontlookSFXReverb)
    S(LightSFX) S(ColumnmoveSFX) S(ChaseSFX) S(Crush1SFX) S(Crush2SFX) S(FireOff) S(FireOn) S(MusicSecondArea) S(EscapeSFX)
    S(LastSecondsOfLifeSFX) S(BellEndingSFX) S(LightsOnSFX) S(EndingSFX) S(RadioEndingSFX) S(intro1SFX) S(intro2SFX) S(SoundSFX) S(SoundSFXReverb)
#undef S
    std::fprintf(stderr, "sound %s?\n", n.c_str());
    std::exit(3);
}

int main(int, char **argv) {
    std::ifstream in(argv[1]);
    std::string line;
    gFake.s = &gState;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string c;
        if (!(ls >> c) || c[0] == '#') continue;
        auto hexf = [&]() { std::string w; ls >> w; return FromBits((unsigned)std::stoul(w, nullptr, 16)); };
        if (c == "section") {
            std::string name;
            ls >> name;
            gState.~GameState();
            new (&gState) GameState();
            gState.section = name == "lower" ? Section::Lower : (name == "second" ? Section::Second : Section::Upper);
            gState.collider = kCollider;
            gState.camera = kCamera;
            gState.MusicChannel = 11;
            gState.SoundChannel = 12;
            gState.ChaseChannel = 13;
            gState.SoundChannelReverb = 14;
            gSnd = Sounds();
            gTex = set_pieces::EventAssets();
            gFake.nextId = 100;
            gFake.nextChannel = 1;
            gFake.salt = 0;
            gFake.mouse = false;
            gFake.introMode = false;
            gFake.keyhitAt = gFake.keyhitN = gFake.playingPolls = 0;
            gFake.pollsLeft.clear();
            std::memset(gFake.px, 0, sizeof gFake.px);
            std::memset(gFake.py, 0, sizeof gFake.py);
            std::memset(gFake.pz, 0, sizeof gFake.pz);
            std::memset(gFake.yawv, 0, sizeof gFake.yawv);
            std::memset(gFake.rollv, 0, sizeof gFake.rollv);
            std::memset(gFake.animv, 0, sizeof gFake.animv);
        } else if (c == "rng") {
            long long seed;
            ls >> seed;
            gFake.rng.Seed((std::int32_t)seed);
        } else if (c == "salt") {
            ls >> gFake.salt;
        } else if (c == "mouse") {
            int v; ls >> v; gFake.mouse = v != 0;
        } else if (c == "keyhit") {
            ls >> gFake.keyhitAt; gFake.keyhitN = 0;
        } else if (c == "playing") {
            ls >> gFake.playingPolls;
        } else if (c == "sound") {
            std::string n; int id; ls >> n >> id; SetSound(n, id);
        } else if (c == "sound_arr") {
            std::string n; int k, id; ls >> n >> k >> id;
            if (n == "HorrorSFX") gSnd.HorrorSFX[k] = id;
            else if (n == "AmbientSFX") gSnd.AmbientSFX[k] = id;
        } else if (c == "tex") {
            std::string n; int id; ls >> n >> id;
            if (n == "mental") gTex.mental = id;
            else if (n == "tex173") gTex.tex173 = id;
            else if (n == "clothwandertex") gTex.clothwandertex = id;
            else if (n == "unknownTex") gTex.unknownTex = id;
            else if (n == "brickwalltexture") gTex.brickwalltexture = id;
            else if (n == "brickwalltexture_a2") gTex.brickwalltexture_a2 = id;
        } else if (c == "set_int") {
            std::string n; int v; ls >> n >> v; SetInt(gState, n, v);
        } else if (c == "set_flt") {
            std::string n; ls >> n; SetFlt(gState, n, hexf());
        } else if (c == "pos") {
            int e; ls >> e;
            gFake.px[e] = hexf(); gFake.py[e] = hexf(); gFake.pz[e] = hexf();
        } else if (c == "rot") {
            int e; ls >> e;
            gFake.yawv[e] = hexf(); gFake.rollv[e] = hexf();
        } else if (c == "floor") {
            int i, a, t; ls >> i >> a >> t;
            gState.plan.floorActions[i] = a;
            gState.plan.floorTimer[i] = t;
        } else if (c == "move_enemy") {
            int k; ls >> k;
            int h = gState.enemies.First();
            for (int i = 1; i < k; ++i) h = gState.enemies.Next(h);
            const Enemy &e = *gState.enemies.Get(h);
            gFake.px[e.collider] = hexf(); gFake.py[e.collider] = hexf(); gFake.pz[e.collider] = hexf();
        } else if (c == "tick") {
            std::printf("CALL UpdateFloors\n");
            Tick54();
        } else if (c == "state") {
            StateLine(gState);
        } else if (c == "intro") {
            int play; ls >> play;
            gFake.introMode = true;
            gFake.keyhitN = 0;
            IntroState st;
            st.playIntro = play != 0;
            int guard = 0;
            while (!IntroStep(st, gState, gFake, gSnd) && ++guard < 100000) {}
            gFake.introMode = false;
        } else {
            std::fprintf(stderr, "unknown command %s\n", c.c_str());
            return 3;
        }
    }
    std::printf("PASSES %ld\n", gPasses);
    return 0;
}
'''


def normalised(cpp_lines):
    """The C++ trace without the lines that mark a DEVIATION(D-143): the sound emitters the original leaks, and without the
    final PASSES counter (the harness' own)."""
    return [x for x in cpp_lines if not x.startswith('DEVIATION ') and not x.startswith('PASSES ')]


# ---------------------------------------------------------------------------------------------------------------------
# scenarios: each drives the twin and returns the script lines
# ---------------------------------------------------------------------------------------------------------------------

def floor_y(i):
    return f32(-1 - (i - 1) * 2)


def stand(d, pf, x, z, y=None):
    """The player on floor `pf` (PlayerFloor pf) at (x, z); the camera 0.58 above."""
    y = f32(-2 * pf - 0.1) if y is None else y
    d.emit(f'pos {et.COLLIDER} {fb(x)} {fb(y)} {fb(z)}')
    d.emit(f'pos {et.CAMERA} {fb(x)} {fb(f32(y + 0.58))} {fb(z)}')
    d.emit(f'set_int PlayerFloor {pf}')


def at(d, entity, pf=None, dx=0.0, dy=0.0, dz=0.0):
    x, y, z = d.twin.pos[entity]
    stand(d, d.g('PlayerFloor') if pf is None else pf, f32(x + dx), f32(z + dz), f32(y + dy))


def start(section='upper', seed=1):
    d = Driver(section, seed)
    d.emit('set_int AmbientTimer 1000')
    d.emit('set_int MatchTimer 20000')
    return d


def run_until(d, cond, limit, per_tick=None):
    n = 0
    while not cond() and n < limit:
        if per_tick:
            per_tick()
        d.tick(state_every=40)
        n += 1
    return n


def scenario_elevator_start(seed, floor=92):
    r = random.Random(seed)
    d = start('upper', seed)
    d.set_floor(floor, 45, 1)
    stand(d, floor, 2.0, -3.0)
    d.ticks(r.randint(2, 6))                            # FloorTimer 1 -> 2: the doors are made, the player not at the spot
    run_until(d, lambda: False, r.randint(3, 20))      # waits
    x, y, z = 5.4, f32(-2 * floor - 0.1), -8.5          # Distance2(5.4, EntityY(collider), -8.5) < 0.4
    stand(d, floor, f32(x + r.uniform(-0.2, 0.2)), f32(z + r.uniform(-0.2, 0.2)), y)
    d.ticks(1850, state_every=100)                      # 3 .. 1850: the doors, the music, the shake
    for n in range(350):                                # 1900: the collider is moved down a shaft: the main loop follows it
        d.refloor()
        d.tick(state_every=100)
    return d.finish()


def scenario_elevator(seed, floor):
    r = random.Random(seed)
    d = start('upper', seed)
    fy = floor_y(floor)
    d.set_floor(floor, 27, 1)
    stand(d, floor, 6.0, -2.0)
    d.ticks(r.randint(2, 5))
    if floor % 2 == 0:
        stand(d, floor, f32(4.5 + r.uniform(-0.3, 0.3)), f32(-9.0 + r.uniform(-0.3, 0.3)), fy)
    else:
        stand(d, floor, f32(3.5 + r.uniform(-0.3, 0.3)), f32(2.0 + r.uniform(-0.3, 0.3)), fy)
    run_until(d, lambda: d.timer(floor) >= 3, 80)       # the wall is out of view: the oracle decides
    d.ticks(130, state_every=20)
    run_until(d, lambda: d.timer(floor) >= 201 or d.timer(floor) == 0, 120)
    if d.g('CurrEnemy'):
        e = d.twin.live(1)
        c = e['collider']
        at(d, c, pf=floor)                              # touching the monster kills (KillTimer = max(KillTimer, 1))
        d.tick()
        d.emit('set_int KillTimer 0')
        stand(d, floor, 6.0, -2.0)
    d.ticks(300, state_every=50)
    return d.finish()


def scenario_173_2(seed, floor):
    r = random.Random(seed)
    d = start('upper', seed)
    fy = floor_y(floor)
    d.set_floor(floor, 30, 1)
    stand(d, floor, 6.0, -2.0)
    d.ticks(2)                                          # part B: FloorTimer 1 -> 2 (the monster, the door, the button)
    run_until(d, lambda: d.timer(floor) == 3, 60)       # part A: the monster in view moves it on
    red = d.twin.live(1)
    for far in (20.0, 11.0, 7.0, 3.0):                  # the voice of the monster by the distance
        x, y, z = d.twin.pos[red['collider']]
        stand(d, floor, f32(x + far), f32(z), f32(y))
        d.ticks(r.randint(3, 6), state_every=3)
    d.emit('mouse 1')
    at(d, d.g('btn1'), dx=0.3)                          # Distance2(btn1) < 1.6
    run_until(d, lambda: d.timer(floor) > 3, 60)
    d.emit('mouse 0')
    d.ticks(160, state_every=40)
    if r.random() < 0.5:                                # the monster reaches the player: FloorTimer = 0, KillTimer
        x, y, z = d.twin.pos[red['collider']]
        stand(d, floor, f32(x + 0.2), f32(z), f32(y))
        d.ticks(2)
    else:                                               # the player goes down a floor: the monster is removed
        d.emit(f'set_int PlayerFloor {floor + 1}')
        d.ticks(2)
    d.ticks(5)
    return d.finish()


def scenario_bigstairsroom(seed, floor):
    r = random.Random(seed)
    d = start('upper', seed)
    fy = floor_y(floor)
    d.set_floor(floor, 31, 1)
    stand(d, floor - 1, 2.0, 2.0)
    d.ticks(r.randint(2, 5))
    d.emit('mouse 1')
    at(d, d.g('btn3'), dx=0.4)
    run_until(d, lambda: d.timer(floor) > 2, 5)
    d.emit('mouse 0')
    d.ticks(r.randint(40, 80), state_every=10)
    if r.random() < 0.5:                                # the monster touches the player
        c = d.twin.live(1)['collider']
        at(d, c, dx=0.1)
        d.ticks(2)
        d.emit('set_int KillTimer 0')
        stand(d, floor - 1, 2.0, 2.0)
    d.ticks(480, state_every=60)
    return d.finish()


def scenario_transition(seed, floor=50):
    r = random.Random(seed)
    d = start('upper', seed)
    fy = floor_y(floor)
    d.set_floor(floor, 43, 1)
    stand(d, floor, 2.0, -3.0)
    d.ticks(r.randint(2, 6))
    stand(d, floor, f32(4.0 + r.uniform(-0.5, 0.5)), f32(-10.0 + r.uniform(-0.5, 0.5)), fy)   # Distance2(4,FloorY,-10) < 2
    d.ticks(1)
    for k in range(r.randint(10, 80)):                  # the shake, the monster turns where it does not see the player
        d.tick(state_every=20)
    e = d.twin.live(1)
    if r.random() < 0.7:
        stand(d, floor, 5.0, -5.0, fy)
        for n in range(40):                             # the walk to the spot the monster last saw the player at
            d.tick(state_every=10)
            e = d.twin.live(1) if d.g('CurrEnemy') else e
            if n % 7 == 3 and d.g('CurrEnemy'):
                x, y, z = d.twin.pos[e['collider']]
                d.emit(f"move_enemy 1 {fb(f32(e['playerlastx']))} {fb(y)} {fb(f32(e['playerlastz']))}")
    run_until(d, lambda: d.timer(floor) >= 300, 330)
    d.ticks(3)
    d.emit('mouse 1')
    at(d, d.g('btn'), pf=floor, dx=0.2)                 # EntityInView(btn) And Distance2(btn) < 0.6 And MouseDown(1)
    run_until(d, lambda: d.timer(floor) > 400, 30)
    d.emit('mouse 0')
    d.ticks(80, state_every=10)
    return d.finish()


def scenario_illusions(seed, which, floor=150):
    r = random.Random(seed)
    d = start('second', seed)
    fy = floor_y(floor)
    d.set_floor(floor, 38 if which == 1 else 39, 1)
    stand(d, floor, 3.0, 4.0)
    d.ticks(2)                                          # FloorTimer 2: four clothwanders
    d.ticks(r.randint(20, 60), state_every=20)
    for k in range(1, 5):                               # push them out of the room: the four turns back
        x, y, z = d.twin.pos[d.twin.live(k)['collider']]
        bad = [(6.0, z), (-1.0, z), (x, 9.0), (x, 0.0)][k - 1]
        d.emit(f'move_enemy {k} {fb(f32(bad[0]))} {fb(y)} {fb(f32(bad[1]))}')
    d.ticks(3)
    while d.timer(floor) != 122 and d.timer(floor) > 0:
        d.tick(state_every=40)
    d.ticks(4, state_every=1)                           # 123: Rand(-1,1)*90 for each, 124 -> 4
    x, y, z = d.twin.pos[d.twin.live(2)['collider']]
    stand(d, floor, f32(x + 1.0), f32(z), f32(y))       # the voice: dist < 1.4 in view, nothing playing (the oracles)
    d.ticks(12, state_every=4)
    if r.random() < 0.4:
        x, y, z = d.twin.pos[d.twin.live(1)['collider']]
        stand(d, floor, f32(x + 0.3), f32(z), f32(y))   # touched
        d.ticks(2)
        d.emit('set_int KillTimer 0')
    ex, ez = (7.5, 5.5) if which == 1 else (0.5, 11.0)
    stand(d, floor, f32(ex), f32(ez), f32(fy - 0.5))    # the exit: every enemy is removed, FloorTimer -1 -> 0
    d.ticks(4, state_every=1)
    return d.finish()


def scenario_ending(seed, jump=False):
    r = random.Random(seed)
    d = start('upper', seed)
    f = 127
    fy = floor_y(f)
    d.set_floor(f, 25, 1)
    d.emit('set_flt Stamina %s' % fb(230))
    stand(d, f, 2.0, -0.25, f32(fy - 1.1))
    d.ticks(5)                                          # FloorTimer 2: the platforms and the five buttons
    d.ticks(r.randint(5, 30))

    def press(btn, target, limit=40):
        """Hold the button on and stand at it until the event has gone on to FloorTimer `target` or more."""
        d.emit('mouse 1')
        at(d, d.g(btn), dx=0.3)
        n = 0
        while 0 < d.timer(f) < target and n < limit:
            d.tick(state_every=30)
            n += 1
        d.emit('mouse 0')

    def wait_for(v, limit=400):
        n = 0
        while d.timer(f) < v and d.timer(f) > 0 and n < limit:
            d.tick(state_every=50)
            n += 1

    if not jump:
        wait_for(201, 400)
        press('btn1', 202)
        wait_for(299, 120)                              # 260: the two monsters
        run_until(d, lambda: d.timer(f) >= 300, 20)
        d.tick()
        press('btn2', 301)
        wait_for(400, 100)
        press('btn3', 401)
        wait_for(500, 100)
        press('btn4', 501)
        wait_for(600, 100)
        stand(d, f, 7.5, 15.5, f32(fy - 1.1))           # on the column: the player follows it down
        d.ticks(40, state_every=10)
        stand(d, f, 2.0, 5.0, f32(fy - 1.1))
        d.emit('floor 127 25 1798')
        d.ticks(6, state_every=2)
        stand(d, f, 7.5, 15.5, f32(fy - 1.1))           # ... and up
        d.ticks(30, state_every=10)
        stand(d, f, 2.0, 5.0, f32(fy - 1.1))
        d.emit('floor 127 25 2998')
        d.ticks(5, state_every=1)                       # 3000: the button of the column again (FloorTimer 500)
        press('btn5', 3500)                                   # the last button, whatever the timer
    else:
        d.emit('floor 127 25 259')
        d.ticks(4, state_every=2)                       # 260: the two monsters
        d.emit('floor 127 25 299')
        d.ticks(3, state_every=1)
        d.emit('floor 127 25 450')
        d.ticks(3)
        press('btn5', 3500)
    d.ticks(r.randint(1, 3))
    if r.random() < 0.5:
        c = d.twin.live(1)['collider']                  # the monsters near: the kill, the 0.1 speed
        at(d, c, dx=0.5)
        d.ticks(2)
        d.emit('set_int KillTimer 0')
    stand(d, f, 2.0, 5.0, f32(fy - 1.1))
    while d.timer(f) < 3799 and d.timer(f) > 0:
        d.tick(state_every=60)
    d.ticks(2, state_every=1)                           # 3800: the white-out of 31 passes, then FloorTimer = 4000
    d.ticks(40, state_every=10)
    d.emit('floor 127 25 4119')
    d.ticks(3, state_every=1)
    d.emit('floor 127 25 4239')
    d.ticks(3, state_every=1)
    d.emit('floor 127 25 4979')
    d.ticks(4, state_every=1)                           # 4980: the second area
    d.emit('floor 127 25 5018')
    d.ticks(5, state_every=1)                           # 5020: the monsters are removed, FloorTimer 0
    d.ticks(3)
    return d.finish()


def scenario_ending_2(seed, jump=False):
    r = random.Random(seed)
    d = start('second', seed)
    f = 163
    fy = floor_y(f)
    d.set_floor(f, 42, 1)
    stand(d, f, 1.0, 3.0, f32(fy - 1.1))
    d.ticks(3)                                          # FloorTimer 1: four monsters, the door, the buttons, the wall
    d.ticks(r.randint(20, 50), state_every=10)          # 3 .. 99: the music fades; Rand(50) per monster per tick
    d.emit('mouse 1')
    run_until(d, lambda: d.timer(f) >= 100, 80)
    at(d, d.g('btn1'), dx=0.3)
    run_until(d, lambda: d.timer(f) > 100, 20)
    d.ticks(60, state_every=20)
    at(d, d.g('btn2'), dx=0.3)
    run_until(d, lambda: d.timer(f) > 200, 20)
    d.emit('mouse 0')
    x, y, z = d.twin.pos[d.twin.live(1)['collider']]
    for k in range(1, 5):                               # push monsters out of the pen: the four turns back; one touches
        mx, my, mz = d.twin.pos[d.twin.live(k)['collider']]
        bad = [(5.0, mz), (-4.0, mz), (mx, 6.5), (mx, 0.2)][k - 1]
        d.emit(f'move_enemy {k} {fb(f32(bad[0]))} {fb(my)} {fb(f32(bad[1]))}')
    d.ticks(r.randint(2, 4))
    d.ticks(70, state_every=20)
    run_until(d, lambda: d.timer(f) >= 300, 80)
    stand(d, f, 0.0, 14.0, f32(fy - 4.0))               # Distance2(0, FloorY-4, 14) < 1 And FloorTimer = 300
    d.ticks(3, state_every=1)
    d.ticks(60, state_every=20)                         # 1000 ..: the fog, the zoom, the three Rand(-0.3,0.3)
    def go(n, every=1):                                 # the main loop sets PlayerFloor from the collider before each tick
        for _ in range(n):
            d.refloor()
            d.tick(state_every=every)

    d.emit('floor 163 42 2018')
    go(4)                                               # 2020: TeleportToFloor(200) (PlayerFloor 100 for the rest of the tick)
    go(30, 10)
    d.emit('floor 163 42 2918')
    go(5)                                               # 2920: the two monsters
    go(30, 10)
    d.emit('floor 163 42 3698')
    go(4)
    d.emit('floor 163 42 3998')
    go(4)
    d.emit('floor 163 42 4588')
    go(6)                                               # 4590, 4591
    d.emit('floor 163 42 5497')
    go(4)                                               # 5500: the credits, to QUIT = False at 9260
    go(3)
    return d.finish()


def scenario_intro(play, keyhit, polls):
    d = start('upper', 1)
    for line in (f'keyhit {keyhit}', f'playing {polls}', f'intro {1 if play else 0}'):
        d.emit(line)
    d.emit('state')
    return d.lines, d.twin.trace


class SetPiecesProof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='events54_')
        harness = Path(cls.tmp) / 'harness.cpp'
        harness.write_text(HARNESS.replace('@OTHERS@', other_handlers()))
        cls.exe = Path(cls.tmp) / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-Wno-unused-function',
               '-ffp-contract=off', f'-I{SRC}', str(harness), str(SRC / 'game' / 'update_floors.cpp'),
               str(SRC / 'game' / 'events' / 'floor_env.cpp'), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o',
               str(cls.exe)]
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError('compiling the set pieces harness failed:\n' + result.stderr[-5000:])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def compare(self, name, lines, twin_trace):
        path = Path(self.tmp) / f'{name}.txt'
        path.write_text('\n'.join(lines) + '\n')
        out = subprocess.run([str(self.exe), str(path)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stderr[-800:])
        cpp = normalised(out.stdout.splitlines())
        twin = [x for x in twin_trace]
        self.assertGreater(len(cpp), 5, name)
        for k, (a, b) in enumerate(zip(twin, cpp)):
            if a != b:
                lo = max(0, k - 6)
                self.fail(f'{name}: first difference at trace line {k}\n  twin: {a}\n  C++ : {b}\n  before it (twin): '
                          + '\n    '.join(twin[lo:k]))
        self.assertEqual(len(twin), len(cpp), f'{name}: the traces differ in length')
        self.assertFalse([x for x in cpp if x.startswith('NULL_ENEMY')], name)
        return cpp

    def counts(self, trace, *heads):
        n = {h: 0 for h in heads}
        for line in trace:
            h = line.split(' ', 1)[0]
            if h in n:
                n[h] += 1
        return n

    # -- the twin itself ----------------------------------------------------------------------------------------------
    def test_the_twin_declares_every_global_the_events_read(self):
        # an undeclared name is silently a new local: UpdateFloors may only have the locals the original really has
        locals_ = et.EventsTwin().it.locals_of['updatefloors']
        for name in ('angle', 'dist', 'light', 'clr', 'distance', 'dx', 'dz', 'brick', 'doortexture', 'soundchannel2'):
            self.assertIn(name, locals_, name)
        self.assertEqual(locals_['angle'], 'float')     # its first use in the function is `angle#` (game.bb:3033)
        self.assertEqual(locals_['soundchannel2'], 'int')   # OB-016: never declared
        for glob in ('door', 'door1', 'door2', 'btn', 'btn1', 'btn2', 'btn3', 'btn4', 'btn5', 'wall', 'platform1', 'platform2',
                     'camshake', 'musicchannel', 'soundchannel', 'soundchannelreverb', 'chasechannel', 'ambienttimer',
                     'matchtimer', 'endingfogrange', 'endingfoglight', 'speedlimit', 'endingscenemod', 'game_end', 'canmove',
                     'quit', 'stamina', 'blurtimer', 'musictimer', 'dropspeed', 'deepmusicon', 'music_on', 'killtimer',
                     'playerfloor', 'currenemy', 'enemymental', 'enemyredmist', 'enemyclothwander', 'enemyclothwander2',
                     'enemyclothwander3', 'enemyclothwander4', 'shakez', 'side', 'brightness', 'do_animation'):
            self.assertNotIn(glob, locals_, glob + ' would be a local of UpdateFloors')

    # -- the events ---------------------------------------------------------------------------------------------------
    def test_elevator_start(self):
        for seed, floor in ((1, 92), (2, 92), (3, 50)):
            lines, trace = scenario_elevator_start(seed, floor)
            cpp = self.compare(f'elevator_start_{seed}', lines, trace)
            n = self.counts(cpp, 'Rnd', 'AmbientLight', 'CreateCube', 'MoveEntity')
            self.assertEqual(n['CreateCube'], 4)              # the two doors of 2912 and 2918, the two of 2969 and 2975
            self.assertEqual(n['Rnd'], 3 * (2000 - 30 + 1))   # the three draws of the shake on every tick from 30 to 2000
            self.assertIn('PlaySound 202 ', '\n'.join(cpp))   # MusicElevator at FloorTimer 31 (3 + 28 ticks)

    def test_elevator(self):
        for seed, floor in ((1, 70), (2, 71), (3, 56), (4, 57)):
            lines, trace = scenario_elevator(seed, floor)
            cpp = self.compare(f'elevator_{seed}', lines, trace)
            joined = '\n'.join(cpp)
            self.assertIn('PlaySound 206 ', joined)           # WaitSFX at 100
            self.assertIn('AmbientLight 437f0000 437f0000 437f0000', joined)   # 255 at 400

    def test_173_2(self):
        for seed, floor in ((1, 60), (2, 61), (3, 70), (4, 71), (5, 80)):
            lines, trace = scenario_173_2(seed, floor)
            cpp = self.compare(f'173_2_{seed}', lines, trace)
            joined = '\n'.join(cpp)
            self.assertIn('EntityFX', joined)
            self.assertRegex(joined, r'ChannelVolume \d+ ')   # the voice by distance (3417-3422)

    def test_bigstairsroom(self):
        for seed, floor in ((1, 60), (2, 61), (3, 70), (4, 72)):
            lines, trace = scenario_bigstairsroom(seed, floor)
            cpp = self.compare(f'bigstairs_{seed}', lines, trace)
            self.assertIn('PlaySound 233 ', '\n'.join(cpp))   # HorrorSFX(3)

    def test_transition(self):
        for seed in (1, 2, 3, 4, 5, 6):
            lines, trace = scenario_transition(seed)
            cpp = self.compare(f'transition_{seed}', lines, trace)
            joined = '\n'.join(cpp)
            self.assertIn('PutINIValue sector Lower', joined)  # 3647
            # 3641 with the float division of D-181 (OB-040): the passes FloorTimer 402 .. 460 fade from 58/60 to 0
            fade = [x.split()[2] for x in cpp if x.startswith('ChannelVolume 11 ')]
            self.assertEqual(fade, [et.hx(f32((460 - ft) / 60)) for ft in range(402, 461)])

    def test_illusions(self):
        for seed in (1, 2, 3):
            for which in (1, 2):
                lines, trace = scenario_illusions(seed, which)
                cpp = self.compare(f'illusions{which}_{seed}', lines, trace)
                n = self.counts(cpp, 'Rand', 'RotateEntity', 'FreeEntity')
                self.assertGreater(n['Rand'], 3)
                self.assertGreater(n['FreeEntity'], 7)

    def test_the_first_ending_through_the_white_out_to_the_second_area(self):
        for seed, jump in ((1, False), (2, True), (3, True)):
            lines, trace = scenario_ending(seed, jump)
            cpp = self.compare(f'ending_{seed}', lines, trace)
            joined = '\n'.join(cpp)
            self.assertEqual(cpp.count('Delay 20'), 31, 'the white-out is 31 passes of Delay 20')
            self.assertIn('PutINIValue area The Second', joined)
            self.assertIn('PlaySound 212 ', joined)           # Crush1SFX at 4000: after the loop
            self.assertLess(joined.index('Delay 20'), joined.index('PlaySound 212 '))
            self.assertIn('second=1', joined)

    def test_the_second_ending_through_the_credits(self):
        for seed in (1, 2):
            lines, trace = scenario_ending_2(seed)
            cpp = self.compare(f'ending2_{seed}', lines, trace)
            joined = '\n'.join(cpp)
            self.assertEqual(cpp.count('Delay 16'), 9261 - 5500)   # While QUIT: 5500 .. 9260
            for sound in ('219', '220', '221', '222'):        # BellEnding, LightsOn, Ending, RadioEnding
                self.assertIn('PlaySound ' + sound + ' ', joined)
            self.assertIn('Text 480 272 Created by JackFastGame 1', joined)
            self.assertIn('Text 480 272 Thank you for playing 1', joined)
            self.assertIn('DrawLogo 0 2', joined)
            self.assertIn('UpdateBlur 40400000', joined)      # UpdateBlur(camera): the handle 3, OB-006
            self.assertIn('Rand 0 0 0', joined)               # OB-005: Rand(-0.3,0.3) is Rand(0,0)

    # -- the intro ----------------------------------------------------------------------------------------------------
    def test_the_done_screen_and_the_intro(self):
        for play, keyhit, polls in ((True, 1, 0), (True, 5, 3), (False, 3, 0), (True, 2, 7)):
            lines, trace = scenario_intro(play, keyhit, polls)
            cpp = self.compare(f'intro_{int(play)}_{keyhit}_{polls}', lines, trace)
            joined = '\n'.join(cpp)
            self.assertIn('DrawDone 160 32', joined)
            if play:
                for i in range(5):
                    self.assertIn(f'DrawIntroImage {i} 0 2', joined)
                self.assertIn('Delay 1500', joined)
                self.assertIn('Delay 200', joined)
                self.assertEqual(joined.count('PlaySound 223 '), 1)
                self.assertEqual(joined.count('PlaySound 224 '), 1)
            else:
                self.assertNotIn('Delay 1500', joined)


class SequenceClockByHand(unittest.TestCase):
    """game/sequence_clock.h: a tick is 50 units of 1/3 ms, a Delay n costs 3n, a Flip 50 (a vertical blank)."""

    def run_clock(self, cost, passes):
        harness = r'''
#include "game/sequence_clock.h"
#include <cstdio>
#include <cstdlib>
int main(int, char **argv) {
    game::SequenceClock clock;
    clock.Start();
    const int delay = std::atoi(argv[1]), flips = std::atoi(argv[2]), passes = std::atoi(argv[3]);
    int n = 0, ticks = 0;
    std::printf("first:");
    for (;; ) {
        ++ticks;
        const int before = clock.Passes();
        const bool done = clock.Tick([&]() { game::PassCost c; c.delayMs = delay; c.flips = flips; c.over = ++n >= passes; return c; });
        if (ticks <= 3) std::printf(" %d", clock.Passes() - before);
        if (done) break;
    }
    std::printf("\nticks=%d passes=%d\n", ticks, clock.Passes());
}
'''
        tmp = tempfile.mkdtemp(prefix='clock_')
        try:
            src = Path(tmp) / 'clock.cpp'
            src.write_text(harness)
            exe = Path(tmp) / 'clock'
            r = subprocess.run([CXX, '-std=c++17', f'-I{SRC}', str(src), '-o', str(exe)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr[-1500:])
            return subprocess.run([str(exe), str(cost[0]), str(cost[1]), str(passes)], capture_output=True,
                                  text=True).stdout.splitlines()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_the_white_out_lasts_31_times_20_ms(self):
        out = self.run_clock((20, 0), 31)
        self.assertEqual(out[0], 'first: 1 1 1')              # the first pass is due at once
        ticks = int(out[1].split('=')[1].split()[0])
        # 31 passes of 60 units: the last one runs at unit 1800 - 60 and its Delay ends at 1860 units = 37.2 ticks
        self.assertIn(ticks, (37, 38))

    def test_the_credits_pass_is_16_ms_without_a_flip_and_32_ms_with_one(self):
        out = self.run_clock((16, 0), 3760)
        ticks = int(out[1].split('=')[1].split()[0])
        self.assertAlmostEqual(ticks / 60.0, 3760 * 0.016, delta=0.3)     # about 60.2 s
        out = self.run_clock((16, 1), 120)
        ticks = int(out[1].split('=')[1].split()[0])
        self.assertAlmostEqual(ticks / 60.0, 120 * (0.016 + 1 / 60.0), delta=0.3)   # the 5500-5620 passes: about 3.9 s


class ForceRules54(unittest.TestCase):
    """Console findings 2, item A: the debug force only puts an event where CreateMap could have put it.

    src/game/event_floors.cpp (EventFloorLegal) is compiled with the real src/game/generation.cpp. Over many seeds and
    the three sections: every floor CreateMap gives one of this step's events is legal for it (the rule never refuses a
    place the original uses), and every floor the rule calls legal is used by some seed (the rule is not wider than
    CreateMap: ranges and parities are exact)."""

    HARNESS = r'''
#include "game/act.h"
#include "game/event_floors.h"
#include "game/generation.h"
#include <cstdio>
#include <set>
#include <map>
using namespace game;
int main() {
    const int acts[] = {ACT_ELEVATOR_START, ACT_ELEVATOR, ACT_ELEVATOR_END, ACT_173_2, ACT_BIGSTAIRSROOM, ACT_TRANSITION,
                        ACT_ILLUSIONS, ACT_ILLUSIONS_2, ACT_ENDING, ACT_ENDING_2};
    std::map<int, std::set<int>> seen;
    static MapPlan plan;
    int bad = 0;
    for (int sec = 0; sec < 3; ++sec) {
        for (int seed = 1; seed <= 4000; ++seed) {
            core::blitz::Random rng;
            rng.Seed(seed);
            plan = MapPlan{};
            CreateMap(rng, static_cast<Section>(sec), plan);
            for (int f = 0; f <= kFloorAmount; ++f) {
                const int a = plan.floorActions[f];
                for (int act : acts) {
                    if (a == act && plan.floorTimer[f] != 0) {
                        seen[act].insert(f);
                        if (!EventFloorLegal(act, f)) { ++bad; std::printf("ILLEGAL act %d floor %d section %d seed %d\n", act, f, sec, seed); }
                    }
                }
            }
        }
    }
    for (int act : acts) {
        for (int f = 0; f <= kFloorAmount; ++f) {
            if (EventFloorLegal(act, f) && !seen[act].count(f)) { ++bad; std::printf("NEVER USED act %d floor %d\n", act, f); }
        }
        std::printf("act %d: %zu floors\n", act, seen[act].size());
    }
    std::printf("NEXT %d %d %d %d\n", NextLegalEventFloor(ACT_ELEVATOR, 1), NextLegalEventFloor(ACT_ELEVATOR, 60), NextLegalEventFloor(ACT_BIGSTAIRSROOM, 61), NextLegalEventFloor(ACT_ILLUSIONS, 152));
    std::printf("bad %d\n", bad);
    return bad == 0 ? 0 : 1;
}
'''

    def test_the_rule_is_what_createmap_does(self):
        if CXX is None:
            self.skipTest('no C++ compiler')
        with tempfile.TemporaryDirectory(prefix='rules54_') as tmp:
            src = Path(tmp) / 'h.cpp'
            src.write_text(self.HARNESS)
            exe = Path(tmp) / 'h'
            cmd = [CXX, '-std=c++17', '-O1', f'-I{SRC}', str(src), str(SRC / 'game/event_floors.cpp'),
                   str(SRC / 'game/generation.cpp'), str(SRC / 'core/blitz_primitives.cpp'), '-o', str(exe)]
            r = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr[-2000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(out.returncode, 0, out.stdout[-3000:])
            self.assertIn('bad 0', out.stdout)
            # the first legal floor below the player: ELEVATOR from 1 -> 52, from 60 -> 60; BIGSTAIRSROOM from 61 -> 62;
            # ILLUSIONS from 152 -> 157 (the floors are 149, 151, 157, 159, 161)
            self.assertIn('NEXT 52 60 62 157', out.stdout)


if __name__ == '__main__':
    unittest.main()
