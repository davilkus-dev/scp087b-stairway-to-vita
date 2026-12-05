#pragma once

// DEBUG ONLY (M4 step 4.1): the WALK mode of the render test. It puts the player's collider (game.bb:489-491: a pivot
// of type hit_player with the radii 0.2 / 0.72) into the floor stack and moves it the way the original's main loop does
// (game.bb:1127-1218: MoveEntity with the stick, gravity -0.004 per tick, UpdateWorld), so the owner can walk on the
// real floors, along walls and over steps and see what collision::World does on the console. It is a test harness, not
// the player: no stamina, no crouching, no head bob, no sound, no kill timer. Everything it calls is a command the game
// uses.
//
// Pad (the caller maps the Vita buttons; walk mode takes the buttons the free camera used):
//   (debug menu)   enter / leave walk mode (leaving puts the free camera at the walker's eye)
//   left stick     walk: forward 0.02 per tick, back 0.016, sideways 0.012 at full deflection (game.bb:1127, 1133,
//   1191,
//                  1197)
//   L held         sprint x1.7 (game.bb:1044)
//   right stick    look (yaw and pitch, as the free camera)
//   Cross          respawn at this floor's start. Floor 0: the game's start (game.bb:805: -2.5, ColliderDefaultY -1.0,
//                  -0.5 of the floor). Every other floor: the stair landing (0.5, -1.0 of the floor) at the same
//                  height, settled on the floor under it by the drop-to-floor LinePick (game.bb:5466); a room with no
//                  floor there is logged. dropspeed 0 and ResetEntity on every respawn (step 4.1b)
//   Circle         probes: LinePick straight down from the walker, EntityVisible and EntityInView of the test pivot and
//                  the door, written to boot.log (once per press)
//   Square         put the test pivot (a second hit_player collider, radii 0.2 / 0.5 like an enemy's,
//   game.bb:2024-2025)
//                  1.5 units in front of the walker, at its height; walking into it is the sphere-vs-sphere rule (1, 3)
//   Left / Right   previous / next floor of the layout (0..60): the walker is respawned at the start of that floor
//   Down           pivot away (type 0)
//   Up             nothing (reserved: the fly-through is a free camera feature)
//   (Start and Select are not read: the debug menu has the profile switch)

#include "debug/log_queue.h"
#include "debug/test_input.h"
#include "engine/collision/world.h"
#include "engine/scene/scene.h"

#include <cstdint>

namespace platform {
class Log;
}

namespace debug {

// The camera pose the render test owns (it publishes it to the HUD and the culling); walk mode reads and writes it.
struct WalkPose {
    float x = 0, y = 0, z = 0;
    float yaw = 0, pitch = 0;
};

// What the overlay shows about the walker; filled by WalkMode::Fill.
struct WalkHud {
    bool active = false;
    int floor = 0;
    float colliderY = 0, dropSpeed = 0;
    int collisions = 0;   // CountCollisions(collider) of the last UpdateWorld that touched it
    bool onFloor = false; // CollidedFloor of game.bb:1221-1225
    int everyNthTick = 1; // UpdateWorld rhythm (updateWorldEveryNthTick)
    bool pivotPlaced = false;
    bool pivotVisible = false, pivotInView = false, doorInView = false;
    float pickDist = -1;                            // length of the last LinePick down (-1: none yet / a miss)
    int pickFloor = -1;                             // the floor the last pick hit (-1: none)
    std::uint32_t updateAvgUs = 0, updateMaxUs = 0; // UpdateWorld wall time over the last second
    collision::Stats second;                        // counters of the last second
    int recordsUsed = 0;
};

class WalkMode {
  public:
    explicit WalkMode(scene::Scene &scene);

    // Creates the collider and the test pivot, sets the game's collision table. False (logged) if the world refused a
    // rule. `probe` is a mesh entity (the door) whose EntityInView is shown. Both must outlive this object's use.
    bool Init(scene::EntityId camera, scene::EntityId probe, platform::Log &log);

    bool Active() const { return active_; }
    // The debug menu's Test views. Enter puts the collider under the pose's eye (game.bb:1859: eye = collider + 0.58); Leave sets the
    // type 0 so nothing sweeps any more. `floornum` is the ROOM index (0..the last floor), not PlayerFloor, which is
    // room + 1 on a floor; the caller converts it (render_test.cpp).
    void Enter(const WalkPose &pose, int floornum);
    void Leave(WalkPose &pose);

    // One 60 Hz tick of walking. `everyNth` is render::SettingsFor(profile).updateWorldEveryNthTick. `floorOf` maps a
    // scene entity to a floor number (-1 when it is none), for the pick report. Pushes its once-a-second line to
    // `queue`.
    struct FloorLookup {
        int (*of)(void *user, scene::EntityId e) = nullptr;
        void *user = nullptr;
    };
    void Tick(const TestInput &in, WalkPose &pose, int everyNth, std::uint32_t tick, LogQueue &queue,
              FloorLookup floors, int lastFloor);

    // Marks a floor entity as one that picks and line-of-sight tests also test while the floor window hides it
    // (collision::World::SetPickWhenHidden; sweeps keep the window). Call it for every floor of the layout.
    void MarkFloor(scene::EntityId floor);

    // The current floor number of the walker (the floor whose start it was respawned at, moved by Left / Right).
    int Floor() const { return floor_; }
    scene::EntityId Collider() const { return collider_; }
    void Fill(WalkHud &out) const;

    const collision::World &World() const { return world_; }

    // M6 step 6.3 (D-146 item 2): the picks of the collision world for placing things on the floors (the animation view). Both see the
    // floors the window hides (MarkFloor). FloorBelow: LinePick straight down from (x, fromY, z), at most `drop` units; false on
    // a miss. WallAhead: LinePick sideways from (x, y, z) along (dx, dz) (a unit direction), at most `maxDist`; the distance to
    // what it hits, or `maxDist` for a clear way.
    bool FloorBelow(float x, float fromY, float z, float drop, float &hitY);
    float WallAhead(float x, float y, float z, float dx, float dz, float maxDist);

  private:
    void Respawn(WalkPose &pose, LogQueue &queue, FloorLookup floors);
    void PlacePivot(const WalkPose &pose);
    void Probe(LogQueue &queue, FloorLookup floors);

    scene::Scene &scene_;
    collision::World world_;
    scene::EntityId camera_ = scene::kNoEntity, probe_ = scene::kNoEntity;
    scene::EntityId collider_ = scene::kNoEntity, pivot_ = scene::kNoEntity;
    bool active_ = false;
    int floor_ = 0;
    float dropSpeed_ = 0;
    bool onFloor_ = false;
    bool pivotPlaced_ = false, pivotVisible_ = false, pivotInView_ = false, doorInView_ = false;
    float pickDist_ = -1;
    int pickFloor_ = -1;
    int everyNth_ = 1;
    // the second window
    std::uint32_t windowStartTick_ = 0, updatesTimed_ = 0;
    std::uint64_t updateUsSum_ = 0;
    std::uint32_t updateUsMax_ = 0, lastAvgUs_ = 0, lastMaxUs_ = 0;
    collision::Stats lastSecond_;
};

} // namespace debug
