#pragma once

// The Types of game.bb:444-470 (ENEMIES, GLIMPSES, FLOORS, OBJECTS) as fixed pools with the semantics of Blitz's
// `Each`: iteration in insertion order, and the current element may be deleted inside the loop. No heap allocation; the
// pool sizes are stated in docs/ARCHITECTURE.md (enemies 16 = the animator pool of the scene, glimpses 93 =
// floors 8..100, objects 128). M5 step 5.1 creates GLIMPSES and OBJECTS (CreateGlimpse, CreateObject); step 5.2 adds
// the ENEMIES, which are kept in a HandlePool because the original holds them in variables (CurrEnemy, EnemyMental,
// ...).

#include "engine/scene/scene.h"

namespace game {

// Insertion-ordered list of up to N small items. `Add` returns nullptr when full (the caller logs). `Erase(k)` removes
// element k and keeps the order; a loop that erases does not advance:
//     for (int k = 0; k < list.Size();) { if (kill) list.Erase(k); else ++k; }
template <class T, int N> class FixedList {
  public:
    int Size() const { return count_; }
    T &operator[](int k) { return items_[k]; }
    const T &operator[](int k) const { return items_[k]; }
    T *Add(const T &item) {
        if (count_ >= N) {
            return nullptr;
        }
        items_[count_] = item;
        return &items_[count_++];
    }
    void Erase(int k) {
        for (int j = k + 1; j < count_; ++j) {
            items_[j - 1] = items_[j];
        }
        --count_;
    }
    void Clear() { count_ = 0; }
    static constexpr int Capacity() { return N; }

  private:
    T items_[N];
    int count_ = 0;
};

// A pool of up to N objects of a Blitz Type that other variables point to (`Global CurrEnemy.ENEMIES`, `EnemyMental`,
// ...). Blitz semantics, written down from reference/blitz3d/bbruntime/basic.cpp:
//   * `New T` links the object at the END of the Type's list (_bbObjNew: insertObj(o, &type->used)); `Each` walks that
//     list in order and skips objects that were deleted (_bbObjNext: `while (!obj->fields)`).
//   * `Delete o` clears `o->fields` and drops the list's reference, but an object that a variable still points to stays
//     allocated, so a variable that holds a deleted object keeps pointing at that dead object: `v <> Null` is False
//     (_bbObjCompare compares `fields`, which is 0 for a dead object and for Null) and the slot is not handed to a
//     later `New` while some variable refers to it. Reading a field of it stops the program ("Object does not exist").
// The port's handle is therefore a serial number that is never reused inside one pool: Get(h) answers nullptr for Null
// (-1), for a deleted object and for any stale copy of its handle, whatever was created since. Iteration is
//     for (int h = pool.First(); h >= 0; h = pool.Next(h)) { T &o = *pool.Get(h); ... }
// and Next(h) may be asked of a handle that the body deleted (the next live element after it in creation order).
// Creating objects inside the loop is allowed: they are visited, as in Blitz. No heap allocation; the item is
// value-initialised by Create (Blitz zeroes the fields of a new object).
template <class T, int N> class HandlePool {
  public:
    static constexpr int kNull = -1;
    // `New T`. kNull when all N slots are in use (the caller logs it: the original has no limit).
    int Create() {
        for (int k = 0; k < N; ++k) {
            if (!live_[k]) {
                live_[k] = true;
                serial_[k] = next_;
                items_[k] = T();
                ++count_;
                return next_++;
            }
        }
        return kNull;
    }
    // The object a handle names, nullptr for Null, a deleted object, or a handle this pool never gave out.
    T *Get(int h) {
        const int k = Find(h);
        return k < 0 ? nullptr : &items_[k];
    }
    const T *Get(int h) const {
        const int k = Find(h);
        return k < 0 ? nullptr : &items_[k];
    }
    bool Alive(int h) const { return Find(h) >= 0; }
    // `Delete o`. Deleting Null or a dead object does nothing (_bbObjDelete returns on `!fields`).
    void Delete(int h) {
        const int k = Find(h);
        if (k >= 0) {
            live_[k] = false;
            --count_;
        }
    }
    // Delete Each T.
    void Clear() {
        for (int k = 0; k < N; ++k) {
            live_[k] = false;
        }
        count_ = 0;
    }
    // `For o = Each T`: the first live handle, kNull for an empty list.
    int First() const { return After(-1); }
    // The live handle created after `h` (which may be dead), kNull at the end of the list.
    int Next(int h) const { return After(h); }
    int Size() const { return count_; }
    static constexpr int Capacity() { return N; }

  private:
    int Find(int h) const {
        if (h < 0) {
            return -1;
        }
        for (int k = 0; k < N; ++k) {
            if (live_[k] && serial_[k] == h) {
                return k;
            }
        }
        return -1;
    }
    int After(int h) const {
        int best = -1;
        for (int k = 0; k < N; ++k) {
            if (live_[k] && serial_[k] > h && (best < 0 || serial_[k] < serial_[best])) {
                best = k;
            }
        }
        return best < 0 ? kNull : serial_[best];
    }

    T items_[N];
    bool live_[N] = {};
    int serial_[N] = {};
    int next_ = 0; // serials are never reused; ~2e9 creations to wrap, the run makes a few hundred
    int count_ = 0;
};

// game.bb:444-457 Type ENEMIES. Entity ids instead of handles. The field types are the ones the original declares: `#`
// Fields are 32-bit floats, a Field without a suffix is an Int (dorotation, playerlastseen).
// DEVIATION(D-182, OB-017): the original also declares oldX, oldZ, playerlastx and playerlastz without `#` although
// every access spells them with it; the compiler types an access by the FIELD (varnode.cpp:103-110), so the player's
// last seen position was rounded to whole units (game.bb:3033-3041 and more walk to it). Here the four are floats.
struct Enemy {
    scene::EntityId obj = scene::kNoEntity;      // the animated mesh
    scene::EntityId collider = scene::kNoEntity; // the pivot with radii 0.2 / 0.5 and type hit_player
    float yspeed = 0;
    float speed = 0;
    float oldX = 0, oldZ = 0; // game.bb:449-450
    int dorotation = 0;
    float steptimer = 0;
    scene::EntityId soundemitter = scene::kNoEntity;
    float playerlastx = 0, playerlastz = 0; // game.bb:454-455
    int playerlastseen = 0;
    // Port only (OB-045, game/leftover_enemies.h): the floor and event that created it; -1: not an event (debug
    // spawner).
    int homeFloor = -1;
    int homeAct = 0;
};

// game.bb:459-461 Type GLIMPSES.
struct Glimpse {
    scene::EntityId obj = scene::kNoEntity;
};

// game.bb:467-469 Type OBJECTS. (FLOORS, 463-465, is game::FloorStack's floor entry.)
struct GameObject {
    scene::EntityId mesh = scene::kNoEntity;
};

// The animator pool of the scene (scene::kMaxAnimInstances) is the real limit: LoadAnimMesh fails with the 17th live
// mental.b3d entity. docs/ARCHITECTURE.md "Enemies" counts what the events can keep alive at once.
constexpr int kMaxEnemies = 16;
constexpr int kMaxGlimpseEntries = 93;
constexpr int kMaxObjects = 128;

} // namespace game
