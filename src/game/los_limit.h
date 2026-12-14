#pragma once

// The distance limit of the enemies' line-of-sight checks (post-port fix C3 / A5, D-163). A plain header: the number and
// the one rule that uses it; SceneHost::EnemyVisible applies it, tests/los_limit_63.py computed it.

namespace game {

// DEVIATION(D-163): EntityVisible(enemy\collider, camera) at game.bb:1975, 1981 and 1985 answers "not visible" without
// the geometry test when the two points are farther apart than this. The longest unobstructed line that a camera and an
// enemy inside the building can have is 32.8 units, 34.1 with the margin of the sampling grid (tests/los_limit_63.py,
// from the real rooms; the runs, the reasoning and the margin are in D-163), so no result of the original in normal play
// changes; an enemy that fell out of the building (a line that grows by the fall every tick and meets every floor of
// the stack, D-139 item 6) is cut.
constexpr float kEnemyLosLimit = 40.0f;

// Is the segment from (ax, ay, az) to (bx, by, bz) longer than the limit? Squared, in 32-bit floats; no square root,
// and no change of any value the game keeps.
constexpr bool BeyondEnemyLosLimit(float ax, float ay, float az, float bx, float by, float bz) {
    const float dx = bx - ax, dy = by - ay, dz = bz - az;
    return dx * dx + dy * dy + dz * dz > kEnemyLosLimit * kEnemyLosLimit;
}

} // namespace game
