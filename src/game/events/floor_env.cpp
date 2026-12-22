#include "game/events/floor_env.h"

#include "core/blitz_primitives.h"

namespace game {
namespace {

// Floor(i/2.0) = Ceil(i/2.0): the floor number is even (game.bb:2895, 4388).
bool IsEven(int floor) {
    return core::blitz::Floor(static_cast<float>(floor) / 2.0f) == core::blitz::Ceil(static_cast<float>(floor) / 2.0f);
}

FloorEnv Make(int floor, float evenZ, float oddZ) {
    FloorEnv env;
    env.floor = floor;
    env.floorX = 4.0f;                                     // FloorX# = 4
    env.floorY = static_cast<float>(-1 - (floor - 1) * 2); // FloorY# = -1-(i-1)*2
    env.even = IsEven(floor);
    if (env.even) {
        env.floorZ = evenZ;
        env.startX = 7.5f; // StartX = 7.5, DEVIATION(D-182, OB-015): the original stores it in an Int (8)
        env.endX = 0.5f;   // EndX = 0.5 (0 there)
    } else {
        env.floorZ = oddZ;
        env.startX = 0.5f;
        env.endX = 7.5f;
    }
    return env;
}

} // namespace

// game.bb:2891-2903 (part A): FloorZ = -6.75 on an even floor, -0.25 on an odd one.
FloorEnv MakeFloorEnvAll(int i) {
    return Make(i, -6.75f, -0.25f);
}

// game.bb:4386-4394 (part B): FloorZ = -6.5 / -0.5.
FloorEnv MakeFloorEnvPlayer(int playerFloor) {
    return Make(playerFloor, -6.5f, -0.5f);
}

} // namespace game
