#pragma once

// DEBUG HOST (M5 step 5.1): since M6 step 6.1 the game boots into the main menu (src/app/app_flow.h) and Play starts the RUN
// (game/run.h) through BeginPlay below; this class stays the host of the render thread, the snapshot exchange, the frame
// statistics and every debug view. The app flow decides which state is on screen; the host draws the world and the run's own
// 2D screens, and the app's menu layer (SetScreenLayer) when the app says so. Two modes:
//   RUN mode (the default)  the real game. Pad: left stick / D-pad move, right stick look, L sprint (L3 on a PS TV), R
//   or
//       Cross interact, Start pause. Debug chords with SELECT HELD (the player stands still while it is down):
//         Select + Up / Down      jump to the floor -1 / +1: Up = up the stairs (a lower number), Down = deeper
//         (TeleportToFloor, game.bb:5537)
//         Select + Right / Left   jump +10 (deeper) / -10 (up)
//         Select + Cross          restart the run (same section; the same seed when one is forced, else a new MilliSecs
//         seed) Select + Circle         next seed preset (random, 1, 2, 3, 12345, 87087, 20261203) and restart Select +
//         Square         next start section (upper, lower, second) and restart Select + Triangle       the debug lines
//         on / off
//         Select + L / R / Start  (M5 step 5.2) L = next enemy preset (mental slow / fast / still, 173 still / trick /
//                                 charge, eyekiller, clothwander, unknown, REMOVE ALL); R = spawn the preset 2.5 units
//                                 in front of the player (or remove every enemy); Start = kill the player
//                                 (KillTimer = max(1, KillTimer), the fall death's own line)
//         Select + R + Left / Right / Up  (M5 step 5.3) Left / Right = the previous / next of the 38 small floor
//                                 events, Up = force it on the floor below the player (FloorActions, FloorTimer and
//                                 the room of that floor as CreateMap makes them) and teleport to the floor above it
//         Select + L + Cross / Circle / Square / Triangle  (M5 step 5.4) next set-piece preset / force it on the floor
//                                 below with its room / jump to the first ending (floor 127) / to the second (163)
//         Select + R + Cross / Circle / Square / Triangle  (M5 step 5.4) next milestone of the running event / the
//                                 "SCP done" screen and the intro / language of the pictures / skip the loop or intro
//
//       THE COMBINED TABLE (steps 5.1 to 5.4; nothing here uses Select + L + Up / Down, the PSVShell overlay's key):
//         held with Select          D-pad Up/Down/Left/Right   Cross          Circle        Square         Triangle
//         none                      5.1 floor -1/+1/-10/+10    5.1 restart    5.1 seed      5.1 section   5.1 HUD
//         L (and not R)             nothing                    5.4 next set   5.4 force it  5.4 ending 1  5.4 ending 2
//                                                              piece                        (floor 127)   (floor 163)
//         R (and not L)             5.3 Left/Right event -/+,  5.4 next       5.4 SCP done  5.4 language  5.4 skip
//                                   Up force it; Down nothing  milestone      + intro
//         L + R                     nothing                    nothing        nothing       nothing       mode switch
//         Start                     5.2 kill the player (with or without a shoulder)
//         L alone, then let go      5.2 next enemy preset       R alone, then let go   5.2 spawn it
//       The two let-go chords of 5.2 act only when NOTHING else was pressed while the shoulder was held (no face
//       button, no D-pad, no Start, not the other shoulder), so Select + R + Up (5.3) or Select + R + Cross (5.4) never
//       also spawns, and no face-button chord with L or R reaches 5.1's restart / seed / section / HUD (those run only
//       when neither shoulder is held).
//         L + R + Triangle        to the RENDER TEST mode (and back)
//   TEST mode: the M3 / M4 test scene below with all its views (free camera, fly-through, sign view R + Select, WALK
//       R + Triangle, animation view L + Triangle, 2D page L + Select, sound page L + R + Square, profile switch Start,
//       overlay Select). No chord of either mode collides with the other: the run's chords need Select held, the test's
//       view chords use L or R with a single face button, and the mode switch is L + R + Triangle in both.
//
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
// Sign view controls (R + Select again leaves it; the free camera stands still, the fog / ambient state stays):
//   Cross  next test text of this sign        Circle  next fog preset (black game, wide, white 0..4.8, white wide ...)
//   Triangle  next face of the cube (six)     Square  walk away: the camera backs off from 0.25 to 9 units in about 11
//   s Left / Right  previous / next sign floor (1, 2, 41, 59, 60)       Up / Down  closer / farther by 0.25
//
// WALK mode (M4 step 4.1, debug/walk_mode.h): R + Triangle puts the player's collider (game.bb:489-491) where the
// camera is, under the real collision world, and walks it with the left stick on the real floors; R + Triangle again
// leaves. Its buttons are listed in walk_mode.h and in the overlay while it runs.
//
// ANIMATION view (M4 step 4.2, debug/anim_view.h): L + Triangle shows eight animated enemies (mental.b3d, the game's
// Animate2 ranges and speeds, the five textures) and the spider on floor 0 in front of the camera; L + Triangle again
// leaves. The free camera keeps the sticks; its buttons are listed in anim_view.h and in the overlay while it runs.
//
// Controls (the caller maps the Vita buttons):
//   left stick move (squared response), right stick look, L down, R up (they speed up while held: about 6 floors/s)
//   Cross  next fog preset            Circle next ambient preset      Triangle the start view of the current place
//   Square floor 0 / endingScene      Down   next CameraZoom           Left / Right CameraRange far 10 / 20 / 5
//   Select overlay on / off          L + Select  the 2D layer test page (overlay_test.h; M3 step 3.5)
//   Start  switch the D-108 profile (clocks, vsync interval, MSAA) at once; the new profile is saved as the Mode setting of the save data (M6 step 6.2)
//   R + Triangle  the WALK mode (M4 step 4.1; debug/walk_mode.h)
//   L + R + Square  the engine audio test page (M4 step 4.3; debug/sound_test.h)
//   R + Select  the sign view (M3 step 3.6): the camera in front of one face of a floor's sign, see the controls below
//   Up     start / cancel the fixed fly-through (walking speed; hold R while pressing Up for 4x). A run first puts the
//   fog,
//          ambient, zoom and range presets back to the game's defaults so that runs are comparable.

#include "debug/anim_view.h"
#include "debug/log_queue.h"
#include "debug/overlay_test.h"
#include "debug/sound_test.h"
#include "debug/test_input.h"
#include "debug/walk_mode.h"
#include "engine/render/mesh.h"
#include "engine/render/resource_set.h"
#include "engine/render/scene_renderer.h"
#include "engine/scene/scene.h"
#include "engine/scene/snapshot_exchange.h"
#include "game/floor_stack.h"
#include "game/run.h"
#include "game/section.h"
#include "game/run_hud.h"
#include "game/run_overlay.h"
#include "platform/clock_profile.h"
#include "platform/log.h"

#include <cstdint>
#include <memory>

namespace debug {

enum class FlyState : std::uint8_t { Idle, Running, Finished, Cancelled };

// What the overlay shows; the simulation thread publishes it through its own triple buffer.
struct HudState {
    float pos[3] = {};
    float yaw = 0, pitch = 0, zoom = 1, nearRange = 0.001f, farRange = 10;
    const char *fog = "";
    const char *ambient = "";
    const char *place = "";
    unsigned ambientPacked = 0;
    bool visible = true;  // the overlay text (Select)
    OverlayState overlay; // the 2D test page (L + Select)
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
    // The sign view (R + Select, M3 step 3.6)
    bool signView = false, signWalk = false;
    int signFloor = 0;
    const char *signFace = "";
    float signDist = 0;
    unsigned signGlyphs = 0;
    char signText[16] = {};
    // The WALK mode (R + Triangle, M4 step 4.1)
    WalkHud walk;
    // The animation view (L + Triangle, M4 step 4.2)
    AnimHud anim;
    // The engine audio page (L + R + Square, M4 step 4.3)
    SoundHud sound;
    // M5 step 5.1: the game's run is the default mode; `run` is what its 2D layer draws (game/run_overlay.h)
    bool runMode = false;
    game::RunHud run;
};

// M6 step 6.1 (D-150): the app's own layer over the host's frame, set by the app flow. `poll` runs first in every Frame, on
// the render thread, before the run's snapshot is read: it takes the newest state of the app and says whether the layer
// fills the display (a menu, the loading screen): then the 3D world is not drawn (an empty scene is) and neither are the
// run's 2D screens. `draw` runs inside the overlay hook, after post_final, in every frame: it draws the layer, or nothing.
struct ScreenLayer {
    bool (*poll)(void *user) = nullptr;
    void (*draw)(void *user) = nullptr;
    void *user = nullptr;
};

class RenderTest {
  public:
    RenderTest();
    ~RenderTest();

    // Main thread, after the resources are loaded and before the simulation thread calls Tick. Builds the scene and the
    // renderer's target for `profile` (MSAA and vsync interval of render/render_profile.h) and logs the start view.
    // False (logged) if something is missing.
    bool Init(const render::ResourceSet &resources, platform::Log &log, platform::ClockProfile profile,
              platform::EnterButton enterButton);
    bool Ready() const { return ready_; }
    // M4 step 4.3: the audio engine the sound page plays through (null: audio did not start). Main thread, before Init.
    void SetAudio(audio::Engine *engine);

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

    // --- M6 step 6.1: the app flow's entry points (src/app/app_flow.h; docs/ARCHITECTURE.md "App flow")
    // Main thread, before the render loop: the app's screen layer.
    void SetScreenLayer(const ScreenLayer &layer);
    // True if the run could be built (Init logged a FAIL line if not); the debug render test is shown instead then.
    bool RunReady() const;
    // Simulation thread. Play: starts a run of `section` (a random seed unless a debug chord forced one), the "SCP done"
    // screen and, if `playIntro`, the intro (game.bb:742-801), and makes the run the mode that ticks. `russian`: the language of
    // the run's pictures. Blocks for the time of the map generation (the debug restart does too).
    void BeginPlay(game::Section section, bool playIntro, bool russian);
    // Simulation thread. Leaves the run: its entities are freed and its channels stopped (game::Run::EndRun).
    void EndPlay();
    // Simulation thread, after Tick: what the run is doing (Idle also while the debug render test is up), and whether it asked
    // to end since the last call (the pause screen's quit, the death screen's quit, the end of the credits).
    game::Run::Phase RunPhase() const;
    bool TakeQuitToMenu();
    // Simulation thread: one line into boot.log (through the log queue).
    void PostLog(const char *line);

    // --- M6 step 6.5 (D-152): what the app's settings reach
    // The game's run, for the app flow (pause menu requests, the player's settings): the simulation thread only. Null
    // before Init.
    game::Run *GameRun();
    // Any thread: the display gamma of the player's Settings (post_final, plan 8 item 8), 0.8..1.6; the render thread
    // applies it in its next frame. In the debug render test the page's own gamma preset multiplies it (1.0 in the
    // run).
    void SetDisplayGamma(float gamma);
    // Simulation thread: the clock profile the Mode setting asks for. True when it is in force already; false when a
    // switch was started or is still under way (call again next tick: the app flow compares every tick, so a request
    // that was refused while another switch ran is made again). The clocks are applied by main.cpp's loop
    // (TakeClockRequest) as for the debug switch.
    bool RequestProfile(platform::ClockProfile profile);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool ready_ = false;
};

} // namespace debug
