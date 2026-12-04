#pragma once

// Helpers shared by ALL the event templates: M5 step 5.3 (events/act_<name>.h, namespace game) and M5 step 5.4 (the set
// pieces and the endings: events/elevator_loop.h, room_events_loop.h, ending_loop.h, namespace game::set_pieces). One
// header for both steps (the combined build of PR 45): plain C++ over a state type `S` (GameState) and a host `H`
// (events/small_events_host.h for 5.3, events/event_host.h for 5.4); both are template parameters so that this header
// and the event headers need nothing from game/state.h (state.h includes them through event_state.h). The 5.4 loop
// headers include game/state.h themselves (they are not part of that chain).
//
// ONE POLICY FOR A NULL OR DELETED ENEMY (D-144 item 1, D-145 item 10). Blitz stops the program on a field of Null or
// of a deleted object ("Object does not exist"). The port leaves that statement out and logs the source line once:
// 5.3's `Obj(s, h, handle, line)` calls `h.NullObject(line)`, 5.4's `Ctx::Need(handle, where)` calls
// `h.NullEnemy(where)`; both hosts write the same line (`GAME: event touched a deleted enemy at <where> ...`), once per
// place. A deleted enemy reads as Null in both (`s.enemies.Get(handle)` answers nullptr). Nothing else is skipped.

#include "core/blitz_math.h"
#include "core/blitz_primitives.h"
#include "engine/scene/scene.h"
#include "game/collision_types.h"
#include "game/entities.h"
#include "game/events/floor_env.h"
#include "game/sound_ids.h"

#include <cmath>

namespace game {

struct GameState;

// `KillTimer = max(KillTimer,1)` (or `max(1,KillTimer)`: the same value). max# is a Float function and KillTimer an
// Int.
template <class S> inline void KillPlayer(S &s) {
    s.KillTimer = core::blitz::ToInt(core::blitz::Max(static_cast<float>(s.KillTimer), 1.0f));
}

// game.bb:5341 Distance2#(x1#, y1#, z1#): the distance from the point to the player's collider.
template <class S, class H> inline float Distance2(S &s, H &h, float x, float y, float z) {
    return core::blitz::Distance2(x, y, z, h.EntityX(s.collider), h.EntityY(s.collider), h.EntityZ(s.collider));
}

// `Distance2(EntityX(e\collider), EntityY(e\collider), EntityZ(e\collider))`
template <class S, class H> inline float DistanceTo(S &s, H &h, const Enemy &e) {
    return Distance2(s, h, h.EntityX(e.collider), h.EntityY(e.collider), h.EntityZ(e.collider));
}

// DEVIATION(D-144): the skip below. Blitz stops the program on a field of Null; the port skips the statement and logs
// it. The enemy an object variable names (`CurrEnemy\field`). Blitz stops the program when the variable is Null or
// points at a deleted object ("Object does not exist"); here the caller gets nullptr, the host logs the source line
// (once) and the caller skips the statement (D-144 item 1). `line` is the game.bb line of the access.
template <class S, class H> inline Enemy *Obj(S &s, H &h, int handle, int line) {
    Enemy *e = s.enemies.Get(handle);
    if (e == nullptr) {
        h.NullObject(line); // DEVIATION(D-144): skipped, not stopped
    }
    return e;
}

// `FreeEntity E\collider : FreeEntity E\obj : Delete E` (objFirst: `FreeEntity E\obj` first, as the sites of
// SUDDEN_ATTACK, TRICK3 and HALLWAYTRAP spell it). Does nothing for Null or a dead enemy (the original would stop).
template <class S, class H> inline void FreeEnemy(S &s, H &h, int handle, int line, bool objFirst = false) {
    Enemy *e = Obj(s, h, handle, line);
    if (e == nullptr) {
        return;
    }
    const Enemy dead = *e;
    if (objFirst) {
        h.FreeEntity(dead.obj);
        h.FreeEntity(dead.collider);
    } else {
        h.FreeEntity(dead.collider);
        h.FreeEntity(dead.obj);
    }
    h.FreeEnemyEmitter(dead.soundemitter); // DEVIATION(D-143): the original leaks the emitter pivot
    s.enemies.Delete(handle);              // Delete E
}

// `Delete E` alone (the caller already freed the entities itself).
template <class S, class H> inline void DeleteEnemyAfterFree(S &s, H &h, int handle) {
    Enemy *e = s.enemies.Get(handle);
    if (e == nullptr) {
        return;
    }
    h.FreeEnemyEmitter(e->soundemitter); // DEVIATION(D-143)
    s.enemies.Delete(handle);
}

// `AmbientLight Brightness, Brightness, Brightness`
template <class H> inline void AmbientBrightness(H &h) {
    const float b = static_cast<float>(h.Brightness());
    h.AmbientLight(b, b, b);
}

// `AmbientLight Max(BRIGHTNESS-50,10), Max(BRIGHTNESS-50,10), Max(BRIGHTNESS-50,10)`: Max is the Float function of
// game.bb:1874, the three arguments are the same pure expression.
template <class H> inline void AmbientDim(H &h) {
    const float dim = core::blitz::Max(static_cast<float>(h.Brightness() - 50), 10.0f);
    h.AmbientLight(dim, dim, dim);
}

// ---- M5 step 5.4: the context of the set pieces
// ----------------------------------------------------------------------

// The Host interface the set pieces call (names as in Blitz; an entity is a scene::EntityId, a texture a TextureId):
//   int   Rand(int from, int to)   float Rnd(float from, float to)              the call ORDER is part of the result
//   float EntityX/Y/Z/Yaw/Roll(e)  float AnimTime(e)   bool EntityVisible(a, b)   bool EntityInView(e, camera)
//   bool  MouseDown1()                                      MouseDown(1): interact, R or Cross (D-105)
//   void  PositionEntity / MoveEntity / TranslateEntity / TurnEntity / RotateEntity (e, x, y, z or p, y, r)
//   void  ScaleEntity(e, x, y, z)  void EntityType(e, type)  void EntityTexture(e, tex)  void EntityFX(e, fx)
//   void  SetAnimTime(e, t)        (Animate2 needs it and AnimTime)
//   void  CameraRange(near, far)   void CameraFogRange(near, far)   void CameraFogColor(r, g, b)   void CameraZoom(z)
//         (all on the camera of the run)
//   void  AmbientLight(r, g, b)
//   TextureId LoadTexture(const char *path)   void ScaleTexture(tex, u, v)      the original's LoadTexture calls
//   EntityId CreateObject()        CreateObject(): a cube that is also entered in the OBJECTS list
//   int   CreateEnemy(x, y, z, tex)    enemy handle or -1 (Null)       void DeleteEnemy(handle, bool objFirst)
//         (`FreeEntity e\collider : FreeEntity e\obj : Delete e`, or obj first as game.bb:3632 does)
//   ChannelId PlaySound(snd)   ChannelId EmitSound(snd, e)   void StopChannel(ch)   void ChannelVolume(ch, v)
//   bool  ChannelPlaying(ch)   void LoopSound(snd)
//   void  UpdateWorld()  void RenderWorld()  void UpdateBlur(float power)  float EntityHandle(e)   the loops of the
//   endings void  Cls() / Flip() / Color(r, g, b) / SetFont(which) / DrawLogo() / Text(x, y, text, centreX)  int
//   GraphicsWidth() /
//         GraphicsHeight() / LogoWidth() / LogoHeight()   the credits' 2D commands (one frame at a time)
//   void  Delay(int ms)   the original's Delay: the game's host only notes it (the run's clock charges it)
//   void  PutProgress(what)   the original's PutINIValue of the options.ini (game.bb:3647, 4041): logged and kept in
//   memory void  NullEnemy(const char *where)   an enemy variable that is Null where the original reads a field of it
// plus what enemy_loop.h's CreateEnemy / death_loop.h's TeleportToFloor need (CreatePivot, LoadMentalMesh,
// EntityRadius, FreeEntity ...) when the host uses those templates.
//
// Floats are 32-bit and every expression keeps the original's operand order and the type of each operand (the build
// uses -ffp-contract=off). A Field or variable without a `#` is an Int: a float stored there is rounded to nearest
// even.

namespace set_pieces {

// The texture handles that the original keeps in Globals (game.bb:496-497, 625-629). The textures that the events load
// themselves (`LoadTexture("GFX\sign.jpg")` ...) come from Host::LoadTexture.
struct EventAssets {
    scene::TextureId mental = scene::kNoTexture, tex173 = scene::kNoTexture, clothwandertex = scene::kNoTexture,
                     unknownTex = scene::kNoTexture;
    scene::TextureId brickwalltexture = scene::kNoTexture, brickwalltexture_a2 = scene::kNoTexture;
};

template <class H, class S> struct CtxT {
    S &s;
    H &h;
    const Sounds &snd;
    const EventAssets &tex;
    int Brightness; // BRIGHTNESS (game.bb:46): the options.ini value the lights are scaled by

    // Function Distance2#(x1#, y1#, z1#) (game.bb:5341-5346): the distance of the point to the player's collider.
    float D2(float x, float y, float z) const {
        return core::blitz::Distance2(x, y, z, h.EntityX(s.collider), h.EntityY(s.collider), h.EntityZ(s.collider));
    }
    // Distance2(EntityX(e), EntityY(e), EntityZ(e)) of an entity: the three reads of the call's arguments.
    float D2Of(scene::EntityId e) const { return D2(h.EntityX(e), h.EntityY(e), h.EntityZ(e)); }
    // `Object variable` of an enemy: the enemy a handle names, nullptr for Null (a deleted enemy reads as Null too). A
    // field of Null stops the original ("Object does not exist"); the port tells the host and the caller leaves the
    // statement out: the same policy as `Obj` above (the header comment), `where` is the game.bb line as text.
    Enemy *E(int handle) const { return s.enemies.Get(handle); }
    Enemy *Need(int handle, const char *where) const {
        Enemy *e = s.enemies.Get(handle);
        if (e == nullptr) {
            h.NullEnemy(where);
        }
        return e;
    }
};

// The context of the 5.4 handlers: the state is `GameState` (named only here, so that this header stays free of
// state.h).
template <class H> using Ctx = CtxT<H, GameState>;

// `KillTimer = max(KillTimer, 1)` (game.bb:3403, 3489, 4067 ...): Max is the float function, the result is stored in an
// Int.
template <class H> inline void KillAtLeast1(const Ctx<H> &c) {
    c.s.KillTimer = core::blitz::ToInt(core::blitz::Max(static_cast<float>(c.s.KillTimer), 1.0f));
}

// `KillTimer = max(1, KillTimer)` (game.bb:3653, 3727 ...): the same with the arguments the other way round. Max keeps
// n2 when they are equal, and the values are equal as numbers, so it is the same result; the order is kept as written.
template <class H> inline void KillAtLeast1B(const Ctx<H> &c) {
    c.s.KillTimer = core::blitz::ToInt(core::blitz::Max(1.0f, static_cast<float>(c.s.KillTimer)));
}

// Enemy ids by the original's variable names, for readability.
inline void SetSpeed(Enemy *e, float v) {
    if (e != nullptr) {
        e->speed = v;
    }
}

} // namespace set_pieces

} // namespace game
