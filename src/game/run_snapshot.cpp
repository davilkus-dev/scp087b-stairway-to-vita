#include "game/run_snapshot.h"

#include "game/glimpses.h"
#include "game/objects.h"

#include <cmath>
#include <cstring>

namespace game {
namespace {

using core::b3d::Transform;
using core::b3d::Vec3;

// One list of fields for both directions: an archive writes or reads each value it is given.
class Writer {
  public:
    static constexpr bool kReading = false;
    Writer(std::uint8_t *out, std::size_t capacity) : out_(out), capacity_(capacity) {}
    void U8(int v) { Put(static_cast<std::uint32_t>(v), 1, v >= 0 && v <= 255); }
    void Do(int &v) { Put(static_cast<std::uint32_t>(v), 4, true); }
    void Do(bool &v) { Put(v ? 1u : 0u, 1, true); }
    void Do(float &v) {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        Put(bits, 4, std::isfinite(v));
    }
    void Small(int &v, int limit) { Put(static_cast<std::uint32_t>(v), 1, v >= 0 && v < limit && limit <= 256); }
    void Small(std::uint8_t &v, int limit) { Put(v, 1, v < limit); }
    void Raw(std::uint32_t &v) { Put(v, 4, true); }
    void Fail() { ok_ = false; }
    bool Ok() const { return ok_; }
    std::size_t Size() const { return at_; }

  private:
    void Put(std::uint32_t v, std::size_t bytes, bool valid) {
        if (!valid || at_ + bytes > capacity_) {
            ok_ = false;
            return;
        }
        for (std::size_t i = 0; i < bytes; ++i) {
            out_[at_++] = static_cast<std::uint8_t>(v >> (8 * i));
        }
    }
    std::uint8_t *out_;
    std::size_t capacity_, at_ = 0;
    bool ok_ = true;
};

class Reader {
  public:
    static constexpr bool kReading = true;
    Reader(const std::uint8_t *data, std::size_t size, std::size_t at) : data_(data), size_(size), at_(at) {}
    void Do(int &v) { v = static_cast<int>(Get(4)); }
    void Do(bool &v) {
        const std::uint32_t b = Get(1);
        ok_ = ok_ && b <= 1;
        v = b == 1;
    }
    void Do(float &v) {
        const std::uint32_t bits = Get(4);
        std::memcpy(&v, &bits, sizeof v);
        if (!std::isfinite(v)) {
            v = 0;
            ok_ = false;
        }
    }
    void Small(int &v, int limit) {
        v = static_cast<int>(Get(1));
        if (v >= limit) {
            v = 0;
            ok_ = false;
        }
    }
    void Small(std::uint8_t &v, int limit) {
        int wide = 0;
        Small(wide, limit);
        v = static_cast<std::uint8_t>(wide);
    }
    void Raw(std::uint32_t &v) { v = Get(4); }
    void Fail() { ok_ = false; }
    bool Ok() const { return ok_; }
    std::size_t At() const { return at_; }

  private:
    std::uint32_t Get(std::size_t bytes) {
        if (at_ + bytes > size_) {
            ok_ = false;
            return 0;
        }
        std::uint32_t v = 0;
        for (std::size_t i = 0; i < bytes; ++i) {
            v |= static_cast<std::uint32_t>(data_[at_++]) << (8 * i);
        }
        return v;
    }
    const std::uint8_t *data_;
    std::size_t size_, at_;
    bool ok_ = true;
};

template <class A> void Do(A &a, Vec3 &v) {
    a.Do(v.x);
    a.Do(v.y);
    a.Do(v.z);
}
template <class A> void Do(A &a, Transform &t) {
    Do(a, t.m.i);
    Do(a, t.m.j);
    Do(a, t.m.k);
    Do(a, t.v);
}

// --- the Globals. Every field of GameState is here or in the list of what is left out:
//   left out, because a safe point fixes it: KillTimer 0, DeathScreen, IsPaused false, QUIT true, the enemies and the
//     variables that name them (Null), EndingSceneMod false, eventFloor / eventAct (outside a handler), the endings' loops, the
//     events' own monsters (attention, goright, trick1, trick2);
//   left out, because every tick or the settings write it: MouseDown1, Sensitivity;
//   left out, because it cannot be kept: the channels;
//   elsewhere: balance (its column), the entities (Refs), the map (Map).
template <class A> void Globals(A &a, GameState &s) {
    a.Do(s.mouselook_x_inc);
    a.Do(s.mouselook_y_inc);
    for (float &v : s.mouse_x_speed) {
        a.Do(v);
    }
    for (float &v : s.mouse_y_speed) {
        a.Do(v);
    }
    a.Do(s.user_camera_pitch);
    a.Do(s.up);
    a.Do(s.side);
    a.Do(s.STAMINA_MAX);
    a.Do(s.Stamina);
    a.Do(s.StaminaOverload);
    a.Do(s.StaminaTimer);
    a.Do(s.BlurTimer);
    a.Do(s.FogTimer);
    a.Do(s.ColliderXRadius);
    a.Do(s.ColliderYRadius);
    a.Do(s.ColliderYRadiusCrouch);
    a.Do(s.camshake);
    a.Do(s.ColliderDefaultY);
    a.Do(s.DropSpeed);
    a.Do(s.shake2coeff);
    a.Do(s.shakeZ);
    a.Do(s.shakeX);
    a.Do(s.shake);
    a.Do(s.PlayerFloor);
    a.Do(s.EndingFogRange);
    a.Do(s.EndingFogLight);
    a.Do(s.SpeedLimit);
    a.Do(s.GameStarted);
    a.Do(s.GAME_END); // ACT_ENDING sets it on every tick, from any floor (3825)
    a.Do(s.PauseTimer);
    a.Do(s.PauseBool);
    a.Do(s.steptimer);
    a.Do(s.breathtimer);
    a.Do(s.crouchtimer);
    a.Do(s.IsCrouched);
    a.Do(s.RestartGame);
    a.Do(s.MusicTimer);
    a.Do(s.ZoomTimer);
    a.Do(s.collider_oldy);
    a.Do(s.AmbientTimer);
    a.Do(s.DeepMusicON);
    a.Do(s.DebugMode);
    a.Do(s.introtimer);
    a.Do(s.CanMove);
    a.Do(s.SensTimer);
    a.Do(s.MatchTimer);
    a.Do(s.MUSIC_ON);
    a.Do(s.elapsedloops);
    a.Do(s.VisibilityTimer);
    a.Do(s.PlayingAs);
    a.Do(s.Act);
    a.Do(s.isFlying);
    a.Do(s.ChatOpened);
    a.Do(s.AFKMode);
    a.Do(s.MoveForw);
    a.Do(s.MoveBack);
    a.Do(s.MoveLeft);
    a.Do(s.MoveRight);
    a.Do(s.MoveShift);
    a.Do(s.MouseHit1);
    a.Do(s.MouseHit2);
    int section = static_cast<int>(s.section);
    a.Small(section, kSectionCount);
    s.section = static_cast<Section>(section);
    a.Small(s.DirListShift, 60);
    for (int i = 0; i < 60; ++i) {
        a.Small(s.DirList[i], 128); // seven flags (server.bb:56)
        a.Do(s.DirListAngle[i]);
        a.Do(s.MemX[i]);
        a.Do(s.MemY[i]);
        a.Do(s.MemZ[i]);
    }
    a.Do(s.DO_ANIMATION);
    // the events' own counters (D-195)
    a.Do(s.events.mental_trap.stared);
    a.Do(s.events.mental_trap.lost);
    a.Do(s.events.wait.lost);
    a.Do(s.events.transition.lost);
    a.Do(s.events.ending.liftWaited);
}

template <class A> void Map(A &a, MapPlan &plan) {
    for (int i = 0; i < kFloorSlots; ++i) {
        a.Small(plan.floorActions[i], kActCount);
        // most timers are 0: one byte then, five otherwise
        bool running = plan.floorTimer[i] != 0;
        a.Do(running);
        if (running) {
            a.Do(plan.floorTimer[i]);
        } else {
            plan.floorTimer[i] = 0;
        }
        FloorPlan &f = plan.floors[i];
        int room = static_cast<int>(f.room);
        a.Small(room, static_cast<int>(Room::kCount));
        f.room = static_cast<Room>(room);
        if (f.room == Room::None) {
            continue;
        }
        a.Do(f.hasSign);
        a.Small(f.signLength, kSignTextCapacity); // the last byte stays the terminator
        for (int k = 0; k < f.signLength; ++k) {
            std::uint8_t c = static_cast<std::uint8_t>(f.sign[k]);
            a.Small(c, 256);
            f.sign[k] = static_cast<char>(c);
        }
    }
    int length = static_cast<int>(strnlen(plan.mapString, kMapStringCapacity - 1));
    a.Do(length);
    if (length < 0 || length >= kMapStringCapacity) {
        a.Fail();
        return;
    }
    for (int k = 0; k < length; ++k) {
        std::uint8_t c = static_cast<std::uint8_t>(plan.mapString[k]);
        a.Small(c, 256);
        plan.mapString[k] = static_cast<char>(c);
    }
}

// The textures an event can put on what it leaves behind; the ids of the scene are not stored.
int TextureList(const GameResources &res, scene::TextureId (&out)[8]) {
    int n = 0;
    out[n++] = scene::kNoTexture;
    out[n++] = res.brickwalltexture;
    out[n++] = res.brickwalltexture_a2;
    out[n++] = res.whitetexture;
    out[n++] = res.signButton;
    out[n++] = res.elevatorBrick;
    out[n++] = res.brickwallWait;
    out[n++] = res.doorTexture;
    return n;
}

template <class A> void Texture(A &a, const GameResources &res, scene::TextureId &t) {
    scene::TextureId list[8];
    const int n = TextureList(res, list);
    int k = 0;
    if constexpr (!A::kReading) {
        while (k < n && list[k] != t) {
            ++k;
        }
        if (k == n) {
            a.Fail(); // a texture this format does not know
            k = 0;
        }
    }
    a.Small(k, n);
    t = list[k];
}

template <class A> void Entity(A &a, const GameResources &res, scene::EntityState &e, bool textured) {
    a.Do(e.visible);
    Do(a, e.pos);
    Do(a, e.scl);
    a.Do(e.rot.w);
    Do(a, e.rot.v);
    for (float &c : e.color) {
        a.Do(c);
    }
    a.Do(e.alpha);
    a.Do(e.blend);
    a.Do(e.fx);
    if (textured) { // the door, the label and the camera keep the ones they are made with
        for (scene::TextureId &t : e.texture) {
            Texture(a, res, t);
        }
    }
    a.Do(e.collisionType);
    if (e.collisionType < 0 || e.collisionType >= collision::kMaxCollisionTypes) {
        a.Fail();
        e.collisionType = 0;
    }
    Do(a, e.radii);
    a.Do(e.pickGeometry);
    a.Do(e.obscurer);
    Do(a, e.prevTform);
    Do(a, e.velocity);
}

void WriteEntity(Writer &w, GameContext &g, scene::EntityId id, bool textured) {
    scene::EntityState e;
    if (!g.scene.ReadState(id, e)) {
        w.Fail();
        return;
    }
    Entity(w, g.res, e, textured);
}

// Reads the state of an entity that exists, over what it has now.
void ReadEntity(Reader &r, GameContext &g, scene::EntityId id, bool textured) {
    scene::EntityState e;
    if (!g.scene.ReadState(id, e)) {
        r.Fail();
        return;
    }
    Entity(r, g.res, e, textured);
    if (r.Ok()) {
        g.scene.WriteState(id, e);
    }
}

constexpr int kMaxLeft = 64; // entities that events left standing (a run makes about 30 at most)
enum LeftKind { kLeftObject = 0, kLeftRadio = 1, kLeftSpider = 2, kLeftKinds = 3 };

// The Globals that name an entity of the map or of an event (game.bb:501, 504, 588, 623).
int EntityVariables(GameState &s, scene::EntityId *(&out)[16]) {
    int n = 0;
    for (scene::EntityId *v : {&s.btn, &s.btn1, &s.btn2, &s.btn3, &s.btn4, &s.btn5, &s.wall, &s.door, &s.door1, &s.door2,
                               &s.platform1, &s.platform2, &s.label, &s.spider, &s.CurrObject, &s.Radio}) {
        out[n++] = v;
    }
    return n;
}

// What a variable names: 0 nothing (also an entity that is gone), 1 the door, 2 the label of CreateMap, 3 + k the k-th left one.
constexpr int kRefFirstLeft = 3;

bool IsLive(const scene::Scene &scene, scene::EntityId e) {
    return e != scene::kNoEntity && scene.Alive(e);
}

// Which music goes on after a load: 0 the game's own rule starts it (game.bb:1008-1025), 1 the cave of the elevator's end
// (2983), which nothing would start again because MUSIC_ON is off from there on.
bool CaveMusic(const GameState &s) {
    return !s.MUSIC_ON && s.PlayerFloor > 124;
}

} // namespace

std::size_t WriteRunSnapshot(GameContext &g, const RunExtras &extras, std::uint8_t *out, std::size_t capacity) {
    Writer w(out, capacity);
    GameState &s = g.s;
    if (s.enemies.Size() != 0 || s.KillTimer != 0) {
        return 0;
    }
    int seed = extras.seed;
    bool classic = extras.classic;
    int rng = g.rng.SeedValue();
    w.Do(seed);
    w.Do(classic);
    w.Do(rng);
    Globals(w, s);
    Map(w, s.plan);

    // --- the scene
    int lo = g.floors.Window().Lo(), hi = g.floors.Window().Hi();
    w.Do(lo);
    w.Do(hi);
    WriteEntity(w, g, s.collider, false);
    int contacts = g.world.CountCollisions(s.collider);
    w.Small(contacts, collision::kMaxHits + 1);
    for (int i = 1; i <= contacts; ++i) {
        float y = g.world.CollisionY(s.collider, i);
        w.Do(y);
    }
    WriteEntity(w, g, s.camera, false);
    const scene::CameraSettings *camera = g.scene.Camera(s.camera);
    float lens[5] = {camera->zoom, camera->nearRange, camera->farRange, camera->fogNear, camera->fogFar};
    for (float &v : lens) {
        w.Do(v);
    }
    for (float c : camera->fogColor) {
        w.Do(c);
    }
    std::uint32_t ambient = g.scene.Ambient();
    w.Raw(ambient);
    Vec3 emitter(g.scene.EntityX(s.SoundEmitter), g.scene.EntityY(s.SoundEmitter), g.scene.EntityZ(s.SoundEmitter));
    Do(w, emitter);
    WriteEntity(w, g, extras.door, false);
    WriteEntity(w, g, extras.label, false);

    // the glimpses that are still there
    int glimpses = s.glimpses.Size();
    w.Small(glimpses, kMaxGlimpseEntries + 1);
    for (int k = 0; k < glimpses; ++k) {
        const scene::EntityId obj = s.glimpses[k].obj;
        scene::EntityState e;
        int texture = 0;
        if (!g.scene.ReadState(obj, e)) {
            return 0;
        }
        while (texture < 4 && g.res.GlimpseTextures[texture] != e.texture[0]) {
            ++texture;
        }
        w.Small(texture, 4);
        Do(w, e.pos);
        Do(w, e.prevTform.v); // the origin until the first UpdateWorld
    }

    // what events left standing, in creation order: the objects of CreateObject, then the radio and the spider
    scene::EntityId left[kMaxLeft];
    int kinds[kMaxLeft];
    int count = 0;
    const auto add = [&](scene::EntityId e, int kind) {
        if (count >= kMaxLeft) {
            w.Fail();
            return;
        }
        left[count] = e;
        kinds[count++] = kind;
    };
    for (int k = 0; k < s.objects.Size(); ++k) {
        if (IsLive(g.scene, s.objects[k].mesh)) { // TRAP frees its block and leaves the entry (3510)
            add(s.objects[k].mesh, kLeftObject);
        }
    }
    if (IsLive(g.scene, s.Radio)) {
        add(s.Radio, kLeftRadio);
    }
    if (IsLive(g.scene, s.spider)) {
        add(s.spider, kLeftSpider);
    }
    w.Small(count, kMaxLeft + 1);
    for (int k = 0; k < count; ++k) {
        w.Small(kinds[k], kLeftKinds);
        WriteEntity(w, g, left[k], true);
    }
    scene::EntityId *variables[16];
    const int n = EntityVariables(s, variables);
    for (int v = 0; v < n; ++v) {
        const scene::EntityId e = *variables[v];
        int ref = 0;
        if (e == extras.door) {
            ref = 1;
        } else if (e == extras.label) {
            ref = 2;
        } else {
            for (int k = 0; k < count; ++k) {
                if (left[k] == e) {
                    ref = kRefFirstLeft + k;
                }
            }
        }
        w.Small(ref, kRefFirstLeft + kMaxLeft);
    }
    return w.Ok() ? w.Size() : 0;
}

bool RunSnapshotReader::ReadRunState(GameContext &g, RunExtras &extras) {
    Reader r(data_, size_, at_);
    int rng = 0;
    r.Do(extras.seed);
    r.Do(extras.classic);
    r.Do(rng);
    Globals(r, g.s);
    Map(r, g.s.plan);
    if (!r.Ok() || g.s.PlayerFloor < 0 || g.s.PlayerFloor > kFloorAmount) {
        return false;
    }
    g.rng.Restore(rng);
    g.s.balance = BalanceFor(extras.classic);
    at_ = r.At();
    return true;
}

bool RunSnapshotReader::ReadRunScene(GameContext &g, const RunExtras &extras) {
    Reader r(data_, size_, at_);
    GameState &s = g.s;
    int lo = 0, hi = 0;
    r.Do(lo);
    r.Do(hi);
    ReadEntity(r, g, s.collider, false);
    int contacts = 0;
    float contactY[collision::kMaxHits] = {};
    r.Small(contacts, collision::kMaxHits + 1);
    for (int i = 0; i < contacts; ++i) {
        r.Do(contactY[i]);
    }
    ReadEntity(r, g, s.camera, false);
    float lens[5] = {}, fog[3] = {};
    for (float &v : lens) {
        r.Do(v);
    }
    for (float &c : fog) {
        r.Do(c);
    }
    std::uint32_t ambient = 0;
    r.Raw(ambient);
    Vec3 emitter;
    Do(r, emitter);
    ReadEntity(r, g, extras.door, false);
    ReadEntity(r, g, extras.label, false);

    int glimpses = 0;
    r.Small(glimpses, kMaxGlimpseEntries + 1);
    for (int k = 0; k < glimpses && r.Ok(); ++k) {
        int texture = 0;
        Vec3 pos, prev;
        r.Small(texture, 4);
        Do(r, pos);
        Do(r, prev);
        if (!r.Ok() || !CreateGlimpse(g, pos.x, pos.y, pos.z, g.res.GlimpseTextures[texture])) {
            return false;
        }
        const scene::EntityId obj = s.glimpses[s.glimpses.Size() - 1].obj;
        g.scene.Object(obj)->prevTform.v = prev;
    }

    int count = 0;
    scene::EntityId left[kMaxLeft];
    r.Small(count, kMaxLeft + 1);
    for (int k = 0; k < count && r.Ok(); ++k) {
        int kind = 0;
        r.Small(kind, kLeftKinds);
        scene::EntityId e = scene::kNoEntity;
        if (kind == kLeftObject) {
            e = CreateObject(g);
        } else if (kind == kLeftRadio && g.res.radioMesh != nullptr) {
            e = g.scene.CreateModel(g.res.radioMesh);
            g.scene.SetModelGeometry(e, g.res.radioGeometry);
        } else if (kind == kLeftSpider && g.res.spiderMesh != nullptr) {
            e = g.scene.LoadAnimMesh(g.res.spiderMesh, nullptr);
        }
        if (e == scene::kNoEntity) {
            return false;
        }
        left[k] = e;
        ReadEntity(r, g, e, true);
    }
    scene::EntityId *variables[16];
    const int n = EntityVariables(s, variables);
    int refs[16] = {};
    for (int v = 0; v < n; ++v) {
        r.Small(refs[v], kRefFirstLeft + kMaxLeft);
        if (refs[v] >= kRefFirstLeft + count) {
            r.Fail();
        }
    }
    if (!r.Ok() || r.At() != size_ || lo > hi || lo < s.PlayerFloor - 16 || hi > s.PlayerFloor + 16) {
        return false;
    }
    for (int v = 0; v < n; ++v) {
        *variables[v] = refs[v] == 0   ? scene::kNoEntity
                        : refs[v] == 1 ? extras.door
                        : refs[v] == 2 ? extras.label
                                       : left[refs[v] - kRefFirstLeft];
    }
    g.scene.PositionEntity(s.SoundEmitter, emitter.x, emitter.y, emitter.z);
    g.scene.CameraZoom(s.camera, lens[0]);
    g.scene.CameraRange(s.camera, lens[1], lens[2]);
    g.scene.CameraFogRange(s.camera, lens[3], lens[4]);
    g.scene.CameraFogColor(s.camera, fog[0] * 255.0f, fog[1] * 255.0f, fog[2] * 255.0f);
    g.scene.RestoreAmbient(ambient);
    g.world.RestoreContacts(s.collider, contactY, contacts);
    g.floors.RestoreWindow(lo, hi);
    if (CaveMusic(s)) {
        g.audio.LoopSound(g.snd.AmbientCaveSFX);
        s.MusicChannel = g.audio.PlaySound(g.snd.AmbientCaveSFX);
    }
    at_ = r.At();
    return true;
}

} // namespace game
