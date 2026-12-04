#pragma once

// What the set pieces of M5 step 5.4 (ELEVATOR_START, ELEVATOR, 173_2, BIGSTAIRSROOM, TRANSITION, ILLUSIONS,
// ILLUSIONS_2, ENDING, ENDING_2) share: the context a handler receives and a few helpers. The handlers are function
// templates over a `Host` that is the Blitz command set (like player_loop.h and enemy_loop.h): game::Run instantiates
// them with game::EventHost (events/event_host.h: the scene, the audio, the RNG), tests/test_events_54.py with a
// recording host and compares every command and every Rand / Rnd call with the original text run by tests/bb_interp.py
// (tests/events_twin_54.py). D-126: logic exact, proven.
//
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

#include "core/blitz_math.h"
#include "core/blitz_primitives.h"
#include "game/collision_types.h"
#include "game/events/floor_env.h"
#include "game/sound_ids.h"
#include "game/state.h"

namespace game::set_pieces {

// The texture handles that the original keeps in Globals (game.bb:496-497, 625-629). The textures that the events load
// themselves (`LoadTexture("GFX\sign.jpg")` ...) come from Host::LoadTexture.
struct EventAssets {
    scene::TextureId mental = scene::kNoTexture, tex173 = scene::kNoTexture, clothwandertex = scene::kNoTexture,
                     unknownTex = scene::kNoTexture;
    scene::TextureId brickwalltexture = scene::kNoTexture, brickwalltexture_a2 = scene::kNoTexture;
};

template <class H> struct Ctx {
    GameState &s;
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
    // statement out (docs/ARCHITECTURE.md "Enemies").
    Enemy *E(int handle) const { return s.enemies.Get(handle); }
    Enemy *Need(int handle, const char *where) const {
        Enemy *e = s.enemies.Get(handle);
        if (e == nullptr) {
            h.NullEnemy(where);
        }
        return e;
    }
};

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

} // namespace game::set_pieces
