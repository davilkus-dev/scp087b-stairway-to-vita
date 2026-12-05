#include "debug/walk_mode.h"

#include "debug/test_layout.h"
#include "game/collision_types.h"
#include "game/floor_placement.h"
#include "platform/log.h"
#include "platform/runtime.h"

#include <cmath>
#include <cstdio>

namespace debug {
namespace {

constexpr float kColliderXRadius = 0.2f;   // game.bb:431
constexpr float kColliderYRadius = 0.72f;  // game.bb:432
constexpr float kEyeAboveCollider = 0.58f; // game.bb:1859
// The start of the game: PositionEntity collider, -2.5, ColliderDefaultY, -0.5 (game.bb:805; ColliderDefaultY = -1.0,
// game.bb:435). NOT game.bb:489 (-2.5, -1.3, -0.5): that is only where the pivot is made, before the intro. With the
// y radius 0.72 and the floor of map0 at y = -2.0, a collider at -1.3 starts 0.02 inside the floor and the engine,
// like Blitz (collision.cpp:205, Collision::update ignores a plane the sphere starts more than 0.001 behind), lets it
// fall through; at -1.0 it lands at y = -1.276.
constexpr float kStartX = -2.5f, kStartY = -1.0f, kStartZ = -0.5f;
// Floors other than 0 have no floor at map0's start point (only map0 has one there), but 34 of the 36 rooms of the
// first area have a floor at y = -2.0 (local) under this point of the stair landing.
constexpr float kLandingX = 0.5f, kLandingZ = -1.0f;
constexpr float kRespawnPickDown = -40.0f; // game.bb:5466: LinePick(x, y, z, 0.0, -40.0, 0.0, 0.0)
// The collider rests this far above the floor plane at the game's start (ColliderDefaultY - (-2.0)). The respawn
// pick of game.bb:5467-5468 puts it at PickedY + 0.5, which is 0.22 inside the floor for this ellipsoid: the original
// gets away with it because it does not ResetEntity (game.bb:5465, 5469 are commented out) and sweeps in from the old
// position; the walker teleports with a reset, where the engine lets such a collider fall through (as at -1.3). So the
// settle keeps the start's height above the picked floor: DEVIATION(D-139 step 4.1b), debug walker only.
constexpr float kAboveFloor = 1.0f;
constexpr float kForward = 0.02f, kBackward = 0.016f, kSide = 0.012f; // game.bb:1127, 1133, 1191, 1197
constexpr float kSprint = 1.7f;                                       // game.bb:1044
constexpr float kGravity = 0.004f;                                    // game.bb:1216
constexpr float kLookSpeed = 2.0f;                                    // degrees per tick, as the free camera
constexpr float kEnemyXRadius = 0.2f, kEnemyYRadius = 0.5f;           // game.bb:2025
constexpr float kPivotAhead = 1.5f;
constexpr std::uint32_t kWindowTicks = 60;

// The sticks arrive with the fixed dead zone already applied (platform/stick.h, M5 step 5.1: one dead zone for the
// whole product, none of its own here).
float Deadzone(float v) {
    return v;
}

} // namespace

WalkMode::WalkMode(scene::Scene &scene) : scene_(scene), world_(scene) {}

bool WalkMode::Init(scene::EntityId camera, scene::EntityId probe, platform::Log &log) {
    camera_ = camera;
    probe_ = probe;
    collider_ = scene_.CreatePivot(); // game.bb:489
    pivot_ = scene_.CreatePivot();    // an enemy's collider (game.bb:2023-2025)
    if (collider_ == scene::kNoEntity || pivot_ == scene::kNoEntity) {
        log.Write("WALK: FAIL no entity for the collider\n");
        return false;
    }
    scene_.EntityRadius(collider_, kColliderXRadius, kColliderYRadius); // game.bb:491
    scene_.EntityRadius(pivot_, kEnemyXRadius, kEnemyYRadius);          // game.bb:2025
    const int refused = game::SetupCollisions(world_);                  // game.bb:644-652
    log.Write(
        "WALK: init collisions_table=%s refused=%d radii=%.2f/%.2f enemy_radii=%.2f/%.2f (game.bb:431-432, 2025)\n",
        refused == 0 ? "ok" : "FAIL", refused, static_cast<double>(kColliderXRadius),
        static_cast<double>(kColliderYRadius), static_cast<double>(kEnemyXRadius), static_cast<double>(kEnemyYRadius));
    return refused == 0;
}

void WalkMode::Respawn(WalkPose &pose, LogQueue &queue, FloorLookup floors) {
    // Floor 0 keeps the game's start (game.bb:805, -2.5, -1.0, -0.5 in the floor's frame). Every other floor puts the
    // collider on the stair landing (0.5, -1.0) at the same height, then settles it on the floor found under it with
    // the drop-to-floor LinePick of game.bb:5466-5468. An odd floor is the even layout turned half a turn about
    // (4, y, -3.5): x -> 8 - x, z -> -7 - z (floor_placement.h). The pick sees hidden floors too (D-139 item 6), so the
    // target floor need not be inside the floor window yet.
    const game::FloorPlacement p = game::PlaceFloor(floor_);
    const bool gameStart = floor_ == 0;
    const float lx = gameStart ? kStartX : kLandingX, lz = gameStart ? kStartZ : kLandingZ;
    float x = lx + p.x, z = lz + p.z;
    if (p.turnYaw != 0.0f) {
        x = p.x - lx;
        z = p.z - lz;
    }
    float y = kStartY + p.y;
    const char *room = debug::RoomForFloor(floor_) != nullptr ? debug::RoomForFloor(floor_) : "?";
    if (gameStart) {
        queue.Push("WALK: respawn floor=%d room=%s game start %.3f,%.3f,%.3f", floor_, room, static_cast<double>(x),
                   static_cast<double>(y), static_cast<double>(z));
    } else {
        const scene::EntityId hit = world_.LinePick(x, y, z, 0.0f, kRespawnPickDown, 0.0f);
        const int hitFloor = hit != scene::kNoEntity && floors.of != nullptr ? floors.of(floors.user, hit) : -1;
        if (hitFloor == floor_) {
            y = world_.PickedY() + kAboveFloor;
            queue.Push("WALK: respawn floor=%d room=%s landing %.3f,%.3f,%.3f floor under it at y=%.3f", floor_, room,
                       static_cast<double>(x), static_cast<double>(y), static_cast<double>(z),
                       static_cast<double>(world_.PickedY()));
        } else if (hit == scene::kNoEntity) {
            queue.Push("WALK: respawn floor=%d room=%s no floor under the landing (pick down %.0f from y=%.3f: miss)",
                       floor_, room, static_cast<double>(-kRespawnPickDown), static_cast<double>(y));
        } else {
            queue.Push("WALK: respawn floor=%d room=%s no floor under the landing (pick down %.0f from y=%.3f hit "
                       "floor %d at y=%.3f)",
                       floor_, room, static_cast<double>(-kRespawnPickDown), static_cast<double>(y), hitFloor,
                       static_cast<double>(world_.PickedY()));
        }
    }
    scene_.PositionEntity(collider_, x, y, z);
    scene_.ResetEntity(collider_); // nothing to sweep: a teleport (the original does the same at game.bb:5558-5561)
    dropSpeed_ = 0;                // game.bb:5557 (TeleportToFloor)
    onFloor_ = false;
    pose.x = x;
    pose.y = y + kEyeAboveCollider;
    pose.z = z;
    // facing as the start of the original: -90 degrees (game.bb:819), turned with an odd floor
    pose.yaw = p.turnYaw != 0.0f ? 90.0f : -90.0f;
    pose.pitch = 0;
    scene_.RotateEntity(collider_, 0, pose.yaw, 0);
}

bool WalkMode::FloorBelow(float x, float fromY, float z, float drop, float &hitY) {
    if (world_.LinePick(x, fromY, z, 0.0f, -drop, 0.0f) == scene::kNoEntity) {
        return false;
    }
    hitY = world_.PickedY();
    return true;
}

float WalkMode::WallAhead(float x, float y, float z, float dx, float dz, float maxDist) {
    if (world_.LinePick(x, y, z, dx * maxDist, 0.0f, dz * maxDist) == scene::kNoEntity) {
        return maxDist;
    }
    const float hx = world_.PickedX() - x, hz = world_.PickedZ() - z;
    const float d = std::sqrt(hx * hx + hz * hz);
    return d < maxDist ? d : maxDist;
}

void WalkMode::MarkFloor(scene::EntityId floor) {
    world_.SetPickWhenHidden(floor, true); // D-139 item 6: picks see the floors the window hides
}

void WalkMode::Enter(const WalkPose &pose, int floornum) {
    active_ = true;
    floor_ = floornum;
    scene_.EntityType(collider_, game::hit_player); // game.bb:490: sets the type and resets the entity
    scene_.PositionEntity(collider_, pose.x, pose.y - kEyeAboveCollider, pose.z);
    scene_.RotateEntity(collider_, 0, pose.yaw, 0);
    scene_.ResetEntity(collider_);
    dropSpeed_ = 0;
    onFloor_ = false;
    windowStartTick_ = 0;
    updatesTimed_ = 0;
    updateUsSum_ = 0;
    updateUsMax_ = 0;
    (void)world_.TakeStats();
}

void WalkMode::Leave(WalkPose &pose) {
    active_ = false;
    pose.x = scene_.EntityX(collider_);
    pose.y = scene_.EntityY(collider_) + kEyeAboveCollider;
    pose.z = scene_.EntityZ(collider_);
    scene_.EntityType(collider_, 0);
    scene_.EntityType(pivot_, 0);
    pivotPlaced_ = false;
}

void WalkMode::PlacePivot(const WalkPose &pose) {
    // 1.5 units in front of the walker along its yaw, at the collider's height (a Blitz yaw of 0 looks along +Z,
    // turning left: x = -sin, z = cos).
    scene_.EntityType(pivot_, game::hit_player); // game.bb:2024
    scene_.PositionEntity(pivot_, scene_.EntityX(collider_), scene_.EntityY(collider_), scene_.EntityZ(collider_));
    scene_.RotateEntity(pivot_, 0, pose.yaw, 0);
    scene_.MoveEntity(pivot_, 0, 0, kPivotAhead);
    scene_.ResetEntity(pivot_);
    pivotPlaced_ = true;
}

void WalkMode::Probe(LogQueue &queue, FloorLookup floors) {
    // LinePick straight down from the collider (the picks of game.bb use the same call with the camera's direction).
    const float x = scene_.EntityX(collider_), y = scene_.EntityY(collider_), z = scene_.EntityZ(collider_);
    const collision::Stats before = world_.PeekStats();
    const scene::EntityId hit = world_.LinePick(x, y, z, 0, -4.0f, 0);
    const collision::Stats after = world_.PeekStats();
    pickFloor_ = -1;
    pickDist_ = -1;
    if (hit != scene::kNoEntity) {
        pickDist_ = y - world_.PickedY();
        pickFloor_ = floors.of != nullptr ? floors.of(floors.user, hit) : -1;
    }
    pivotVisible_ = pivotPlaced_ && world_.EntityVisible(camera_, pivot_);
    pivotInView_ = pivotPlaced_ && world_.EntityInView(pivot_, camera_);
    doorInView_ = probe_ != scene::kNoEntity && world_.EntityInView(probe_, camera_);
    queue.Push(
        "WALK: probe pick_down=%s dist=%.3f floor=%d tri=%u boxes=%u hidden=%u | pivot placed=%d visible=%d in_view=%d "
        "| door in_view=%d",
        hit != scene::kNoEntity ? "hit" : "miss", static_cast<double>(pickDist_), pickFloor_,
        hit != scene::kNoEntity ? static_cast<unsigned>(world_.PickedTriangle()) : 0u,
        static_cast<unsigned>(after.pickBoxTests - before.pickBoxTests),
        static_cast<unsigned>(after.pickHiddenBoxTests - before.pickHiddenBoxTests), pivotPlaced_ ? 1 : 0,
        pivotVisible_ ? 1 : 0, pivotInView_ ? 1 : 0, doorInView_ ? 1 : 0);
}

void WalkMode::Tick(const TestInput &in, WalkPose &pose, int everyNth, std::uint32_t tick, LogQueue &queue,
                    FloorLookup floors, int lastFloor) {
    if (!active_) {
        return;
    }
    everyNth_ = everyNth < 1 ? 1 : everyNth;

    // Buttons (the caller has taken R+Triangle, Start and Select).
    if ((in.pressed & kButtonLeft) != 0 && floor_ > 0) {
        --floor_;
        Respawn(pose, queue, floors);
    }
    if ((in.pressed & kButtonRight) != 0 && floor_ < lastFloor) {
        ++floor_;
        Respawn(pose, queue, floors);
    }
    if ((in.pressed & kButtonCross) != 0) {
        Respawn(pose, queue, floors);
    }
    if ((in.pressed & kButtonSquare) != 0) {
        PlacePivot(pose);
    }
    if ((in.pressed & kButtonDown) != 0) {
        scene_.EntityType(pivot_, 0);
        pivotPlaced_ = false;
    }
    if ((in.pressed & kButtonCircle) != 0) {
        Probe(queue, floors);
    }

    // Look: the right stick (the original's MouseLook, game.bb:1853, turns the collider and tilts the camera).
    pose.yaw -= Deadzone(in.lookX) * kLookSpeed;
    pose.pitch += Deadzone(in.lookY) * kLookSpeed;
    if (pose.pitch > 89.0f) {
        pose.pitch = 89.0f;
    }
    if (pose.pitch < -89.0f) {
        pose.pitch = -89.0f;
    }
    if (pose.yaw > 180.0f) {
        pose.yaw -= 360.0f;
    }
    if (pose.yaw < -180.0f) {
        pose.yaw += 360.0f;
    }
    scene_.RotateEntity(collider_, 0, pose.yaw, 0);

    // game.bb:1127-1197 (forward 0.02, back 0.016, sideways 0.012, all times speedMultiplier)
    const float speedMultiplier = in.lHeld ? kSprint : 1.0f;
    const float mx = Deadzone(in.moveX), my = Deadzone(in.moveY);
    if (my < 0) {
        scene_.MoveEntity(collider_, 0, 0, kForward * speedMultiplier * -my);
    } else if (my > 0) {
        scene_.MoveEntity(collider_, 0, 0, -kBackward * speedMultiplier * my);
    }
    if (mx != 0) {
        scene_.MoveEntity(collider_, kSide * speedMultiplier * mx, 0, 0);
    }

    // game.bb:1216-1218
    dropSpeed_ = dropSpeed_ - kGravity;
    scene_.MoveEntity(collider_, 0, dropSpeed_, 0);

    // game.bb:1219 and the framelimit hook (game.bb:986-995): UpdateWorld every tick in Performance, every second tick
    // in Battery saver.
    if (tick % static_cast<std::uint32_t>(everyNth_) == 0) {
        const std::uint64_t t0 = platform::MonotonicMicros();
        world_.UpdateWorld();
        const std::uint64_t us = platform::MonotonicMicros() - t0;
        updateUsSum_ += us;
        ++updatesTimed_;
        if (us > updateUsMax_) {
            updateUsMax_ = static_cast<std::uint32_t>(us);
        }
    }

    // game.bb:1221-1225 and 1237-1254 (the kill timer is not ported: a fall faster than -0.18 only resets the speed)
    onFloor_ = false;
    const int count = world_.CountCollisions(collider_);
    for (int i = 1; i <= count; ++i) {
        if (world_.CollisionY(collider_, i) < scene_.EntityY(collider_) - 0.1f) {
            onFloor_ = true;
        }
    }
    if (dropSpeed_ < -0.18f) {
        dropSpeed_ = 0.0f;
    }
    if (onFloor_) {
        dropSpeed_ = 0;
    }

    // game.bb:1859: the camera follows the collider
    pose.x = scene_.EntityX(collider_);
    pose.y = scene_.EntityY(collider_) + kEyeAboveCollider;
    pose.z = scene_.EntityZ(collider_);

    if (pivotPlaced_) {
        pivotVisible_ = world_.EntityVisible(camera_, pivot_);
        pivotInView_ = world_.EntityInView(pivot_, camera_);
    }
    if (probe_ != scene::kNoEntity) {
        doorInView_ = world_.EntityInView(probe_, camera_);
    }

    if (++windowStartTick_ >= kWindowTicks) {
        windowStartTick_ = 0;
        lastSecond_ = world_.TakeStats();
        lastAvgUs_ = updatesTimed_ != 0 ? static_cast<std::uint32_t>(updateUsSum_ / updatesTimed_) : 0;
        lastMaxUs_ = updateUsMax_;
        updatesTimed_ = 0;
        updateUsSum_ = 0;
        updateUsMax_ = 0;
        const collision::Stats &s = lastSecond_;
        queue.Push(
            "WALK: floor=%d at=%d y=%.3f drop=%.3f ground=%d coll=%d | upd=%u/%dtick avg=%uus max=%uus | sweeps=%u "
            "passes=%u cand=%u rej=%u tri=%u/%u hits=%u lim=%u",
            floor_, game::PlayerFloorAtY(scene_.EntityY(collider_)), static_cast<double>(scene_.EntityY(collider_)),
            static_cast<double>(dropSpeed_), onFloor_ ? 1 : 0, count, s.updates, everyNth_, lastAvgUs_, lastMaxUs_,
            s.sweeps, s.passes, s.candidates, s.broadRejected, s.trianglesTested, s.leafTriangles, s.collisions,
            s.hitLimit);
    }
}

void WalkMode::Fill(WalkHud &out) const {
    out.active = active_;
    out.floor = floor_;
    out.colliderY = scene_.EntityY(collider_);
    out.dropSpeed = dropSpeed_;
    out.collisions = world_.CountCollisions(collider_);
    out.onFloor = onFloor_;
    out.everyNthTick = everyNth_;
    out.pivotPlaced = pivotPlaced_;
    out.pivotVisible = pivotVisible_;
    out.pivotInView = pivotInView_;
    out.doorInView = doorInView_;
    out.pickDist = pickDist_;
    out.pickFloor = pickFloor_;
    out.updateAvgUs = lastAvgUs_;
    out.updateMaxUs = lastMaxUs_;
    out.second = lastSecond_;
    out.recordsUsed = world_.RecordsUsed();
}

} // namespace debug
