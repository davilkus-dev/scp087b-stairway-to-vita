#pragma once

// PlayerFloor = (-EntityY(collider)-0.3)/2+0.1, an Int variable (game.bb:827, 1032): the Float expression is converted
// to an Int with nearest-even rounding. Header only so that the player's loop (player_loop.h) compiles on the host
// without the scene. M3 step 3.4 put it in floor_placement; M5 step 5.1 moved the body here.

#include "core/blitz_primitives.h"

namespace game {

inline int PlayerFloorAtY(float colliderY) {
    return core::blitz::ToInt((-colliderY - 0.3f) / 2.0f + 0.1f);
}

} // namespace game
