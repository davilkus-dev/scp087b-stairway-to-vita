#pragma once

// Helpers shared by the event templates of M5 step 5.3 (events/act_<name>.h). Plain C++ over a state type `S`
// (GameState) and a host `H` (events/small_events_host.h); both are template parameters so that this header and the
// event headers need nothing from game/state.h (state.h includes them through event_state.h).

#include "core/blitz_math.h"
#include "core/blitz_primitives.h"
#include "game/collision_types.h"
#include "game/entities.h"
#include "game/sound_ids.h"

#include <cmath>

namespace game {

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

} // namespace game
