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
        env.startX = core::blitz::ToInt(7.5f); // StartX = 7.5 (an Int variable): 8
        env.endX = core::blitz::ToInt(0.5f);   // EndX = 0.5: 0
    } else {
        env.floorZ = oddZ;
        env.startX = core::blitz::ToInt(0.5f); // 0
        env.endX = core::blitz::ToInt(7.5f);   // 8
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
