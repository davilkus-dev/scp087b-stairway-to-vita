#include "debug/fly_path.h"

#include "game/floor_placement.h"

#include <cmath>

namespace debug {

namespace {

float NormalizeYaw(float yaw) {
    while (yaw > 180.0f) {
        yaw -= 360.0f;
    }
    while (yaw <= -180.0f) {
        yaw += 360.0f;
    }
    return yaw;
}

// A point of a floor's own frame (see the header) turned into the world by the placement of game.bb:2050-2053.
struct LocalPoint {
    float x, y, z, yaw;
};
constexpr LocalPoint kFloorPoints[] = {
    {0.5f, -0.42f, -0.5f, -90.0f}, // corridor start
    {7.5f, -0.42f, -0.5f, -90.0f}, // corridor end
    {7.5f, -0.42f, -1.0f, 180.0f}, // turned onto the stairs (the right turn happens on this half unit)
    {7.5f, -2.42f, -5.0f, 180.0f}, // bottom of the stairs
    {7.5f, -2.42f, -5.5f, 180.0f}, // landing
};

} // namespace

void FlyPath::Add(float x, float y, float z, float yaw, int floor) {
    if (count_ >= kMaxPoints) {
        return;
    }
    points_[count_] = {x, y, z, NormalizeYaw(yaw), floor};
    cumulative_[count_] = 0.0f;
    if (count_ > 0) {
        const Point &p = points_[count_ - 1];
        const float dx = x - p.x, dy = y - p.y, dz = z - p.z;
        cumulative_[count_] = cumulative_[count_ - 1] + std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    ++count_;
}

FlyPath::FlyPath() {
    // The start view (game.bb:805-806, 1859): x -2.5, eye 0.58 above the collider at y -1, z -0.5, yaw -90.
    Add(-2.5f, -1.0f + 0.58f, -0.5f, -90.0f, 0);
    for (int floor = 0; floor < kFlyLastFloor; ++floor) {
        const game::FloorPlacement place = game::PlaceFloor(floor);
        for (const LocalPoint &p : kFloorPoints) {
            // Even floors: the local frame shifted by y; odd floors: turned half a turn about (4, y, -3.5).
            const bool turned = place.turnYaw != 0.0f;
            const float x = turned ? place.x - p.x : place.x + p.x;
            const float z = turned ? place.z - p.z : place.z + p.z;
            Add(x, place.y + p.y, z, turned ? p.yaw + 180.0f : p.yaw, floor);
        }
    }
    // The corridor start of the last floor is the turning point.
    const game::FloorPlacement last = game::PlaceFloor(kFlyLastFloor);
    const bool turned = last.turnYaw != 0.0f;
    const LocalPoint &first = kFloorPoints[0];
    Add(turned ? last.x - first.x : last.x + first.x, last.y + first.y, turned ? last.z - first.z : last.z + first.z,
        turned ? first.yaw + 180.0f : first.yaw, kFlyLastFloor);
    oneWay_ = cumulative_[count_ - 1];

    // The way back: the same points in reverse order, each looking the way it now moves (half a turn from the way
    // down). The turn at the bottom is made on the first unit back, like the corners of the way down.
    for (int i = count_ - 2; i >= 0; --i) {
        const Point p = points_[i];
        Add(p.x, p.y, p.z, p.yaw + 180.0f, p.floor);
    }
    total_ = cumulative_[count_ - 1];
}

FlyPose FlyPath::At(float distance) const {
    if (distance <= 0.0f) {
        const Point &p = points_[0];
        return {p.x, p.y, p.z, p.yaw, p.floor};
    }
    if (distance >= total_) {
        const Point &p = points_[count_ - 1];
        return {p.x, p.y, p.z, p.yaw, p.floor};
    }
    int i = 1;
    while (i < count_ - 1 && cumulative_[i] < distance) {
        ++i;
    }
    const Point &a = points_[i - 1], &b = points_[i];
    const float span = cumulative_[i] - cumulative_[i - 1];
    const float t = span > 0.0f ? (distance - cumulative_[i - 1]) / span : 1.0f;
    float turn = b.yaw - a.yaw; // the shorter way round
    if (turn > 180.0f) {
        turn -= 360.0f;
    } else if (turn < -180.0f) {
        turn += 360.0f;
    }
    FlyPose pose;
    pose.x = a.x + (b.x - a.x) * t;
    pose.y = a.y + (b.y - a.y) * t;
    pose.z = a.z + (b.z - a.z) * t;
    pose.yaw = NormalizeYaw(a.yaw + turn * t);
    pose.floor = t < 0.5f ? a.floor : b.floor;
    return pose;
}

} // namespace debug
