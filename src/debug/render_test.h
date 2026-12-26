#pragma once

// DEBUG HOST (M5 step 5.1): since M6 step 6.1 the game boots into the main menu (src/app/app_flow.h) and Play starts the RUN
// (game/run.h) through BeginPlay below; this class stays the host of the render thread, the snapshot exchange, the frame
// statistics and every debug view. The app flow decides which state is on screen; the host draws the world and the run's own
// 2D screens, and the app's menu layer (SetScreenLayer) when the app says so.
//
// Since M6 step 6.3 (D-146, D-153) the host has NO debug chords and NO always-on debug text. In normal play the pad is the game's
// alone (D-105: left stick / D-pad move, right stick look, L sprint (L3 on a PS TV), R or Cross interact, Start pause). Every
// developer tool is reached from the DEBUG MENU, which a hidden four-button hold opens (debug/debug_combo.h:
// L + D-pad Down + Triangle + Square) and a two-button hold closes for good (Select + Start). The host implements debug::Tools
// (debug/debug_state.h), the menu's screens (src/app/screens/debug_*.cpp) call it:
//
//   menu page          entries                                                      host / run call
//   Overlays           HUD lines, stats, counters, input, perf, all off             DebugState::overlays (debug_overlay.h)
//   Player             noclip, jump to a floor (slider, +-1, +-10), kill            Run::DebugSetNoclip, DebugJumpToFloor, DebugKill
//   Run                restart, seed preset, start section                          StartGameRun (seed / section choices)
//   Enemies            preset, spawn (or remove all), kill the player               Run::DebugSetEnemyPreset, DebugSpawnEnemy
//   Events             small floor event (38): choose, force; set piece (11):       Run::DebugSetEvent, DebugForceEvent,
//                      choose, force; ending 1 / 2; next milestone; intro;          DebugSetEventPreset, DebugForceSetPiece,
//                      language of the pictures; skip                               DebugJumpToEnding, DebugAdvanceEvent, ...
//   Test views         the render TEST scene on / off; its views: free camera,      Tools::EnterTestMode / LeaveTestMode,
//                      sign view, WALK, animation view, 2D page, sound page;        SetView; the Mode setting (D-152)
//                      the D-108 profile (the Mode setting of Settings)
//
// While the menu is open the game does not tick (the player stands still, as in the pause); closing it goes on. TEST scene
// (the M3 / M4 scene with all its views): the free camera keeps the sticks, L / R (down / up) and its buttons below; the
// buttons of the other views are in walk_mode.h, anim_view.h, sound_test.h and overlay_test.h and in the text at the
// bottom of the screen while the view is on. Nothing in the game or in the test scene reads Select (but the sound page's stale-handle
// probe) or Start (the pause).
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
// Sign view controls (the debug menu leaves it; the free camera stands still, the fog / ambient state stays):
//   Cross  next test text of this sign        Circle  next fog preset (black game, wide, white 0..4.8, white wide ...)
//   Triangle  next face of the cube (six)     Square  walk away: the camera backs off from 0.25 to 9 units in about 11
//   s Left / Right  previous / next sign floor (1, 2, 41, 59, 60)       Up / Down  closer / farther by 0.25
//
// WALK mode (M4 step 4.1, debug/walk_mode.h): the debug menu puts the player's collider (game.bb:489-491) where the camera is,
// under the real collision world, and walks it with the left stick on the real floors; the menu leaves it. Its buttons are
// listed in walk_mode.h and in the text while it runs.
//
// ANIMATION view (M4 step 4.2, debug/anim_view.h): eight animated enemies (mental.b3d, the game's Animate2 ranges and speeds, the
// five textures) and the spider on the floor of the start room of floor 0 in front of the camera, each placed on the floor
// surface with a pick down and clear of the walls (M6 step 6.3, D-146 item 2); the menu leaves it. The free camera keeps the
// sticks; its buttons are listed in anim_view.h and in the text while it runs.
//
// Controls of the free camera (the caller maps the Vita buttons):
//   left stick move (squared response), right stick look, L down, R up (they speed up while held: about 6 floors/s)
//   Cross  next fog preset            Circle next ambient preset      Triangle the start view of the current place
//   Square floor 0 / endingScene      Down   next CameraZoom           Left / Right CameraRange far 10 / 20 / 5
//   Up     start / cancel the fixed fly-through (walking speed; hold R while pressing Up for 4x). A run first puts the
//   fog,
//          ambient, zoom and range presets back to the game's defaults so that runs are comparable.

#include "debug/anim_view.h"
#include "debug/debug_overlay.h"
#include "debug/debug_state.h"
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
    bool visible = false; // the test scene's text (the "HUD lines" overlay of the debug menu)
    OverlayState overlay; // the 2D test page (debug menu)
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
    // The sign view (debug menu, M3 step 3.6)
    bool signView = false, signWalk = false;
    int signFloor = 0;
    const char *signFace = "";
    float signDist = 0;
    unsigned signGlyphs = 0;
    char signText[16] = {};
    // The WALK mode (debug menu, M4 step 4.1)
    WalkHud walk;
    // The animation view (debug menu, M4 step 4.2)
    AnimHud anim;
    // The engine audio page (debug menu, M4 step 4.3)
    SoundHud sound;
    // M5 step 5.1: the game's run is the default mode; `run` is what its 2D layer draws (game/run_overlay.h)
    bool runMode = false;
    game::RunHud run;
    // M6 step 6.3 (D-153): the debug mode's marker, overlays and numbers (debug_overlay.h)
    DebugHud dbg;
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
    // M6 step 6.6 (D-154): Init in two parts. InitRenderer (boot, main thread, no game resources needed): the scene renderer and its targets,
    // enough for Frame() to draw the menus and the loading screen (the app layer alone, no world). InitGame (the first Play, render thread,
    // after the game set is loaded): the scene, the test floors, the run, the overlays: everything that needs game.pak. Init is both.
    bool InitRenderer(platform::Log &log, platform::ClockProfile profile);
    bool InitGame(const render::ResourceSet &resources, platform::Log &log, platform::ClockProfile profile,
                  platform::EnterButton enterButton);
    bool RendererReady() const { return rendererReady_; }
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
    // Simulation thread. Play: starts a run of `section` (a random seed unless the debug menu forced one), the "SCP done"
    // screen and, if `playIntro`, the intro (game.bb:742-801), and makes the run the mode that ticks. `russian`: the language of
    // the run's pictures. Blocks for the time of the map generation (the debug restart does too).
    void BeginPlay(game::Section section, bool playIntro, bool russian);
    // Simulation thread. Continue (D-197): the saved run of core::RunSave() goes on where it was saved, no intro; otherwise as
    // BeginPlay. False if there is no run to go on with (nothing runs then; game::Run::ContinueSavedRun has removed the save).
    bool BeginContinue(bool russian);
    // Simulation thread. Leaves the run: its entities are freed and its channels stopped (game::Run::EndRun).
    void EndPlay();
    // Simulation thread, after Tick: what the run is doing (Idle also while the debug render test is up), and whether it asked
    // to end since the last call (the pause screen's quit, the death screen's quit, the end of the credits).
    game::Run::Phase RunPhase() const;
    bool TakeQuitToMenu();
    // Simulation thread: one line into boot.log (through the log queue).
    void PostLog(const char *line);

    // --- M6 step 6.3 (D-153): the debug mode. The state (enabled, overlays) lives here, the tools are this class's implementation
    // of debug::Tools; the app flow gives both to the debug menu (app::Services::DebugApi). Simulation thread.
    DebugAccess DebugApi();
    // Debug mode off: the overlays go off, noclip and the test scene are left (back in the run), so that the game is as it
    // is for a player. The app flow calls it when the two-button combination is held and when the run ends.
    void DebugDisable();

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
    bool rendererReady_ = false;
};

} // namespace debug
