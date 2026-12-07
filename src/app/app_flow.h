#pragma once

// The app flow (M6 step 6.1, D-150; plan 15 "Game flow and screens", docs/ARCHITECTURE.md "App flow"): the one place
// that knows which state the app is in and owns every transition between them (app_state.h). It sits above the debug
// host (debug/render_test.h), which still draws the world and runs the game's tick, and below main.cpp:
//
//   main.cpp  (pad, lifecycle, threads)
//     -> app::AppFlow   states, the menu's screen stack, Play / Quit, one boot.log line per state change
//          -> debug::RenderTest   the run (game::Run), the renderer, the debug views
//          -> engine/ui           the menu toolkit (pages, screens, touch), drawn through ui::Renderer
//
// THREADS (D-116). The simulation thread (core 1) calls Tick and Publish once per 60 Hz tick / loop pass: the menu's
// logic and the run's tick both live there. The render thread (core 0) never calls into the flow; the host's Frame
// calls the layer hook set by Init, which reads the newest AppView from a triple buffer. Init runs on the main thread
// before the simulation thread starts ticking.
//
// THE RUN is watched, not driven: the flow reads game::Run::CurrentPhase after every tick (intro, playing, paused,
// dead, credits) and maps it to a state, so the run's tick order and logic stay the original's (D-126). Its way out is
// Run::EndRun, used when the pause screen's quit, the death screen's quit or the end of the credits ask for the menu.
//
// SUSPEND / RESUME (PS button, sleep, LiveArea). The lifecycle of main.cpp stops the ticks while the app is paused and
// starts the tick clock again on resume, so no state has a timer of its own that could run on while the app sleeps: the
// menu repeat and the loading steps count ticks. OnResume() starts the touch state and the repeat of the held
// directions afresh. The one stretch that does not poll the system is the map generation of Play (the same as the debug
// restart's, a second or so, on this thread).

#include "app/app_state.h"
#include "app/game_set.h"
#include "debug/render_test.h"
#include "debug/test_input.h"
#include "engine/render/resource_set.h"
#include "platform/log.h"
#include "platform/system_settings.h"

#include <memory>

namespace audio {
class Engine;
}

namespace app {

class AppFlow {
  public:
    explicit AppFlow(debug::RenderTest &host);
    ~AppFlow();
    AppFlow(const AppFlow &) = delete;
    AppFlow &operator=(const AppFlow &) = delete;

    // Main thread, before Init: the engine audio that the Master, Music and Effects volumes go to (M6 step 6.5, D-152).
    // Null: SoLoud did not start, the rows then change nothing.
    void SetAudio(audio::Engine *engine);
    // Main thread, before Init (M6 step 6.6, D-154): the game set (game_set.h). The flow asks it, in the Loading state of Play, to load the game
    // set at the first Play and to replace its language when the setting changed since; the render thread's poll carries the request out.
    void SetGameSet(GameSet *gameSet);

    // Main thread, once, after the host's InitRenderer succeeded (M6 step 6.6: the game's own part, InitGame, comes at the first Play) and
    // before the simulation thread ticks the flow: the menu
    // fonts (from `resources`, the MENU set), the string tables, the registered screens (screen_registry.h), the layer hook of the host; then Boot ->
    // MainMenu. False (a line says why) if something is missing: the caller shows its failure screen (no fallback).
    bool Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log);

    // Simulation thread, once per 60 Hz tick: `input` is the pad as main.cpp maps it (the enter button and the sticks
    // are applied here, not by main).
    void Tick(const debug::TestInput &input);
    // Simulation thread, after the ticks of a loop pass: publishes what the render thread draws.
    void Publish();
    // Simulation thread: the app came back from a suspend.
    void OnResume();

    AppState State() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace app
