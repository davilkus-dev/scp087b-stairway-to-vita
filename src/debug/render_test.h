#pragma once

// DEBUG ONLY (M3 step 3.4): the renderer's test scene on the Vita. Step 3.3 had two floors; step 3.4 stacks 62 of them
// (floors 0..60 and the ending floor 200, debug/test_layout.h) placed exactly as CreateFloor places them, and measures.
// It builds a scene with the Blitz scene graph (src/engine/scene), changes it on the simulation thread (core 1) from
// the pad, and draws the published snapshots on the render thread (core 0) through render::SceneRenderer.
//
// What is in the scene (everything from the packs; nothing is made up except the test row and the room list):
//  - the floors of game::FloorStack: floor 0 = map0 at (0, 0, 0), odd floors turned 180 degrees at (8, -2n, -7), the
//  door
//    and the label cube (game.bb:2042-2054, 2272-2287), endingScene as floor 200 with its lightmaps (game.bb:2742);
//  - the culling layers of docs/IMPLEMENTATION_PLAN.md section 9 (game/floor_stack.h, engine/scene/view_cull.h);
//  - the test row of step 3.3: nine objects in front of the start view (alpha sprite, add-blend sprite, multiply-blend
//    cube, full-bright cube, no-fog cube, double-sided cube with alpha, single-sided cube with alpha, mirrored-scale
//    cube, untextured red cube), spinning slowly through TurnEntity;
//  - the vignette (a multiply sprite, a child of the camera, order -1000, game.bb:663-668).
//
// Controls (the caller maps the Vita buttons):
//   left stick move (squared response), right stick look, L down, R up (they speed up while held: about 6 floors/s)
//   Cross  next fog preset            Circle next ambient preset      Triangle the start view of the current place
//   Square floor 0 / endingScene      Down   next CameraZoom           Left / Right CameraRange far 10 / 20 / 5
//   Select overlay on / off
//   Start  switch the D-108 profile (clocks, vsync interval, MSAA) at once; nothing is written to options.ini
//   Up     start / cancel the fixed fly-through (walking speed; hold R while pressing Up for 4x). A run first puts the
//   fog,
//          ambient, zoom and range presets back to the game's defaults so that runs are comparable.

#include "debug/log_queue.h"
#include "engine/render/mesh.h"
#include "engine/render/resource_set.h"
#include "engine/render/scene_renderer.h"
#include "engine/scene/scene.h"
#include "engine/scene/snapshot_exchange.h"
#include "game/floor_stack.h"
#include "platform/clock_profile.h"
#include "platform/log.h"

#include <cstdint>
#include <memory>

namespace debug {

enum TestButton : std::uint32_t {
    kButtonCross = 1u << 0,
    kButtonCircle = 1u << 1,
    kButtonTriangle = 1u << 2,
    kButtonSquare = 1u << 3,
    kButtonUp = 1u << 4,
    kButtonDown = 1u << 5,
    kButtonLeft = 1u << 6,
    kButtonRight = 1u << 7,
    kButtonSelect = 1u << 8,
    kButtonStart = 1u << 9
};

struct TestInput {
    std::uint32_t pressed = 0;  // TestButton bits that went down since the previous tick
    float moveX = 0, moveY = 0; // left stick, -1..1, y positive = stick down
    float lookX = 0, lookY = 0; // right stick
    bool lHeld = false, rHeld = false;
};

enum class FlyState : std::uint8_t { Idle, Running, Finished, Cancelled };

// What the overlay shows; the simulation thread publishes it through its own triple buffer.
struct HudState {
    float pos[3] = {};
    float yaw = 0, pitch = 0, zoom = 1, nearRange = 0.001f, farRange = 10;
    const char *fog = "";
    const char *ambient = "";
    const char *place = "";
    unsigned ambientPacked = 0;
    bool visible = true; // the overlay text (Select)
    std::uint32_t ticks = 0;
    int playerFloor = 0;
    game::FloorStats floors;
    bool fogDistanceActive = false;
    float fogLimitedFar = 0;
    platform::ClockProfile profile = platform::ClockProfile::Performance; // the profile the simulation thread applied
    std::uint32_t flyRun = 0;
    FlyState flyState = FlyState::Idle;
    int flySpeed = 1;
    int flyFloor = 0;
    float flyDistance = 0, flyTotal = 0;
};

class RenderTest {
  public:
    RenderTest();
    ~RenderTest();

    // Main thread, after the resources are loaded and before the simulation thread calls Tick. Builds the scene and the
    // renderer's target for `profile` (MSAA and vsync interval of render/render_profile.h) and logs the start view.
    // False (logged) if something is missing.
    bool Init(const render::ResourceSet &resources, platform::Log &log, platform::ClockProfile profile);
    bool Ready() const { return ready_; }

    // Simulation thread, once per 60 Hz tick.
    void Tick(const TestInput &input);
    // Simulation thread, after the ticks of one loop pass: culls the floors, publishes the snapshot.
    void Publish();

    // Simulation thread, from its loop (it owns platform.log after the start): a profile switch was asked for with
    // Start. The caller applies the clocks (platform::ApplyClockProfileWithRetry), then calls ClocksApplied; the render
    // thread follows by itself (vsync interval, MSAA target).
    bool TakeClockRequest(platform::ClockProfile &out);
    void ClocksApplied(platform::ClockProfile profile, bool verified);

    // Render thread: writes the lines the simulation queued, draws one frame, swaps.
    void Frame();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool ready_ = false;
};

} // namespace debug
