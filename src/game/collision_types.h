#pragma once

// The collision types and the collision table of the original (M4 step 4.1). Plain C++ over collision::World.
//   game.bb:395-400   Const hit_map = 1, hit_map2 = 5, hit_monster = 2, hit_friendly = 3, hit_invisible = 4, hit_player
//   = 6 game.bb:644-652   the Collisions calls (the one at 516 is commented out)

#include "engine/collision/world.h"

namespace game {

constexpr int hit_map = 1;       // game.bb:395
constexpr int hit_map2 = 5;      // game.bb:396 (EntityType newMesh, hit_map2: game.bb:2194; no rule uses it)
constexpr int hit_monster = 2;   // game.bb:397
constexpr int hit_friendly = 3;  // game.bb:398
constexpr int hit_invisible = 4; // game.bb:399
constexpr int hit_player = 6;    // game.bb:400

// game.bb:644-652, in the original order (the first rule of a pair of types stays, world.cpp:66-69, so the order
// matters for the duplicate `hit_monster, hit_map` at 644 and 651: 644 wins, response 3, and 651 is a no-op). Returns
// the number of calls the world refused (0 for the game's table).
inline int SetupCollisions(collision::World &world) {
    using namespace collision;
    int refused = 0;
    const auto add = [&](int src, int dst, int method, int response) {
        if (!world.Collisions(src, dst, method, response)) {
            ++refused;
        }
    };
    add(hit_monster, hit_map, kMethodPolygon, kResponseSlideXZ);     // game.bb:644
    add(hit_friendly, hit_map, kMethodPolygon, kResponseSlide);      // game.bb:645
    add(hit_player, hit_player, kMethodSphere, kResponseSlideXZ);    // game.bb:647
    add(hit_player, hit_map, kMethodPolygon, kResponseSlide);        // game.bb:648
    add(hit_friendly, hit_monster, kMethodSphere, kResponseSlideXZ); // game.bb:649
    add(hit_monster, hit_friendly, kMethodSphere, kResponseSlideXZ); // game.bb:650
    add(hit_monster, hit_map, kMethodPolygon, kResponseSlide);       // game.bb:651 (the rule of 644 stays)
    add(hit_invisible, hit_map, kMethodPolygon, kResponseSlide);     // game.bb:652
    return refused;
}

} // namespace game
