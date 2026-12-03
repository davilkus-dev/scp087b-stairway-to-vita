#include "game/teleport.h"

#include "game/collision_types.h"

namespace game {

void TeleportToFloor(GameContext &g, int num) {
    GameState &s = g.s;
    // 5538: Local FloorZ#, FloorY#, StartX#, EndX# (floats here, unlike UpdateFloors)
    float floorZ, floorY, startX;
    // 5540: PlayerFloor = max(num/2, 1): integer division, then the float max returned into an Int
    const int half = num / 2;
    s.PlayerFloor = core::blitz::ToInt(core::blitz::Max(static_cast<float>(half), 1.0f));
    floorY = static_cast<float>(-(num - 1) * 2) - 1.0f; // FloorY# = -(num-1)*2-1.0
    if (core::blitz::Floor(static_cast<float>(num) / 2.0f) == core::blitz::Ceil(static_cast<float>(num) / 2.0f)) {
        floorZ = -6.54f;
        startX = 7.2f;
    } else {
        floorZ = -0.31f;
        startX = 0.8f;
    }
    if (num == 200) {
        startX = 1.0f;
        floorZ = 1.2f;
        floorY = floorY - 0.28f;
    }
    g.scene.EntityType(s.collider, hit_map);
    g.scene.PositionEntity(s.collider, startX, floorY, floorZ);
    g.scene.EntityType(s.collider, hit_player);
    s.DropSpeed = 0.0f;
}

} // namespace game
