#pragma once

// DEBUG ONLY (M3 step 3.4): the fixed fly-through path of the measurements (D-108 evidence). A camera path, not a walk:
// there is no collision, and rooms other than `map` may have walls where the path goes. Its only purpose is that every
// run draws the same views in the same order at the same speed, so runs under the two profiles can be compared.
//
// The path follows the stair centreline of the standard hallway `map.x` (docs/SOURCE_MAP.md, "Stacked floors"), which
// every floor is built around: in the floor's own frame (before the placement of game.bb:2050-2053)
//   corridor  (0.5, -0.5) -> (7.5, -0.5)   along +x, eye 1.58 above the slab at y = -2 (the start view: -0.42)
//   turn right onto the stairs, (7.5, -1.0) -> (7.5, -5.0), 2 units down over 4 (16 treads of 0.25 x 0.125)
//   landing   (7.5, -5.5), then the next floor's corridor starts one unit further (x -> 8 - x, z -> -7 - z for odd
//   floors)
// Floor 0 starts at the start view of game.bb:805-806 (-2.5, -0.5), the door side. The path goes down to the corridor
// of floor kFlyLastFloor, turns round there and comes back the same way, looking the way it moves.
//
// Speed: the original's walking speed, MoveEntity 0.02 per tick (game.bb:1131, speedMultiplier 1.0), 1.2 units/s.
// One way is about 13.5 units per floor, so a run at walking speed takes about 7.5 minutes each way.

namespace debug {

constexpr int kFlyLastFloor = 40;
constexpr float kFlyWalkSpeed = 0.02f; // units per tick at walking speed

struct FlyPose {
    float x = 0, y = 0, z = 0;
    float yaw = 0; // degrees, Blitz convention
    int floor = 0; // the floor whose corridor or stairs the pose is on (the floor counter of the HUD)
};

class FlyPath {
  public:
    FlyPath();
    float TotalLength() const { return total_; } // down and back, in units
    float OneWayLength() const { return oneWay_; }
    // The pose after `distance` units from the start view. Clamped to [0, TotalLength()].
    FlyPose At(float distance) const;
    int PointCount() const { return count_; }

  private:
    static constexpr int kMaxPoints = 512;
    struct Point {
        float x, y, z, yaw;
        int floor;
    };
    void Add(float x, float y, float z, float yaw, int floor);
    Point points_[kMaxPoints];
    float cumulative_[kMaxPoints]; // distance from the start to each point
    int count_ = 0;
    float total_ = 0, oneWay_ = 0;
};

} // namespace debug
