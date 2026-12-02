#pragma once

// DEBUG ONLY (M3 step 3.3): the renderer's test scene on the Vita. Replaces the M3 step 3.2 resource screens. It builds
// a scene with the Blitz scene graph (src/engine/scene), changes it on the simulation thread (core 1) from the pad, and
// draws the published snapshots on the render thread (core 0) through render::SceneRenderer.
//
// What is in the scene (everything from the packs; nothing is made up except the test row):
//  - floor 0 as game.bb places it (CopyMesh(map0) at 0,0,0, game.bb:2038-2041) and floor 1 (map1, turned 180 degrees
//    at 8,-2,-7, game.bb:2043-2046), the door and the label cube (game.bb:2271-2285);
//  - the test row: nine objects in front of the start view (alpha sprite, add-blend sprite, multiply-blend cube,
//    full-bright cube, no-fog cube, double-sided cube with alpha, single-sided cube with alpha, mirrored-scale cube,
//    untextured red cube), spinning slowly through TurnEntity;
//  - the vignette (a multiply sprite, a child of the camera, order -1000, game.bb:663-668);
//  - endingScene with its lightmaps as floor 200 (game.bb:2742, 2257), switched with Square.
//
// Controls (the caller maps the Vita buttons): left stick moves, right stick looks, L / R move down / up,
// Cross = next fog preset, Circle = next ambient preset, Triangle = the start view, Square = floor 0 / endingScene,
// D-pad up = vignette on / off, D-pad down = next CameraZoom, D-pad left / right = previous / next CameraRange far,
// Select = overlay text on / off.

#include "debug/log_queue.h"
#include "engine/render/mesh.h"
#include "engine/render/resource_set.h"
#include "engine/render/scene_renderer.h"
#include "engine/scene/scene.h"
#include "engine/scene/snapshot_exchange.h"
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
    kButtonSelect = 1u << 8
};

struct TestInput {
    std::uint32_t pressed = 0;  // TestButton bits that went down since the previous tick
    float moveX = 0, moveY = 0; // left stick, -1..1, y positive = stick down
    float lookX = 0, lookY = 0; // right stick
    bool lHeld = false, rHeld = false;
};

// What the overlay shows; the simulation thread publishes it through its own triple buffer.
struct HudState {
    float pos[3] = {};
    float yaw = 0, pitch = 0, zoom = 1, nearRange = 0.001f, farRange = 10;
    const char *fog = "";
    const char *ambient = "";
    const char *scene = "";
    unsigned ambientPacked = 0;
    bool vignette = true;
    bool visible = true; // the overlay text (Select)
    std::uint32_t ticks = 0;
};

class RenderTest {
  public:
    RenderTest();
    ~RenderTest();

    // Main thread, after the resources are loaded and before the simulation thread calls Tick. Builds the scene and
    // the renderer's target (`msaaSamples`: 1, 2 or 4) and logs the start view. False (logged) if something is missing.
    bool Init(const render::ResourceSet &resources, platform::Log &log, int msaaSamples);
    bool Ready() const { return ready_; }

    // Simulation thread, once per 60 Hz tick.
    void Tick(const TestInput &input);
    // Simulation thread, after the ticks of one loop pass: publishes the snapshot.
    void Publish();

    // Render thread: writes the lines the simulation queued, draws one frame, swaps.
    void Frame();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool ready_ = false;
};

} // namespace debug
