#pragma once

// The Types of game.bb:444-470 (ENEMIES, GLIMPSES, FLOORS, OBJECTS) as fixed pools with the semantics of Blitz's
// `Each`: iteration in insertion order, and the current element may be deleted inside the loop. No heap allocation; the
// pool sizes are stated in docs/ARCHITECTURE.md (enemies 16 = the animator pool of the scene, glimpses 93 =
// floors 8..100, objects 128). M5 step 5.1 creates GLIMPSES and OBJECTS (CreateGlimpse, CreateObject); ENEMIES are
// filled by step 5.2.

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

// game.bb:444-457 Type ENEMIES. Entity ids instead of handles. The field types are the ones the original declares: `#`
// Fields are 32-bit floats, a Field without a suffix is an Int (oldX, oldZ, dorotation, playerlast*); step 5.2 checks
// every use of them against the original (enemy\oldX = EntityX(...) stores an integer there).
struct Enemy {
    scene::EntityId obj = scene::kNoEntity;      // the animated mesh
    scene::EntityId collider = scene::kNoEntity; // the pivot with radii 0.2 / 0.5 and type hit_player
    float yspeed = 0;
    float speed = 0;
    int oldX = 0, oldZ = 0; // untyped Fields (game.bb:449-450)
    int dorotation = 0;
    float steptimer = 0;
    scene::EntityId soundemitter = scene::kNoEntity;
    int playerlastx = 0, playerlastz = 0;
    int playerlastseen = 0;
};

// game.bb:459-461 Type GLIMPSES.
struct Glimpse {
    scene::EntityId obj = scene::kNoEntity;
};

// game.bb:467-469 Type OBJECTS. (FLOORS, 463-465, is game::FloorStack's floor entry.)
struct GameObject {
    scene::EntityId mesh = scene::kNoEntity;
};

constexpr int kMaxEnemies = 16;
constexpr int kMaxGlimpseEntries = 93;
constexpr int kMaxObjects = 128;

} // namespace game
