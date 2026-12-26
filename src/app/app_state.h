#pragma once

// The states of the app (M6 step 6.1, D-150; plan 15 "Game flow and screens"). ONE place owns the transitions between
// them (app_flow.h, AppFlow::Transition), and it writes one line to boot.log for each: "APP: state main_menu -> loading
// (...)".
//
//   Boot      the process is up, the resources are loading (main.cpp); no screen of its own: the plain loading screen
//   of
//             M3 (loading_screen.h) and the black frames before the first menu
//   MainMenu  the menu toolkit's screen stack (engine/ui) over a plain background; the world is not drawn
//   Loading   Play was chosen: scp.jpg with the progress bar while the run's map is made (Run::StartRun)
//   Intro     the "SCP done" picture and the intro of the original (game.bb:742-801), before the first tick of the run
//   Run       the game (also the debug test scenes of M3 / M4, which stay behind their chord until step 6.3)
//   Pause     the original's pause screen (game.bb:887-934: the frozen blurred frame and "PAUSED") with the pause menu
//   of step 6.5
//             (D-152: Resume, Settings, Controls, Quit) drawn over it by the toolkit
//   Death     the death screen (game.bb:5482-5530); the restart is the run's own
//   Credits   the second ending's credits (game.bb:4294-4357); when they are over the app goes to the main menu
//
// Intro, Run, Pause, Death and Credits are what the RUN is doing (game::Run::CurrentPhase): the app watches the run, it
// does not drive it, so the run's tick order and logic stay the original's (D-126). The first ending's white-out is
// part of Run.

#include <cstdint>

namespace app {

enum class AppState : std::uint8_t { Boot, MainMenu, Loading, Intro, Run, Pause, Death, Credits };

// The id of the screen that the app opens, as the root of the screen stack, whenever it enters Pause (M6 step 6.5,
// D-152) and the one the pause menu's "Controls" item opens.
constexpr const char *kPauseMenuScreen = "pause_menu";
// The display-gamma calibration screen (post-port batch 2, D-170): pushed over the main menu on the first launch and by the
// Settings row "Calibrate display gamma".
constexpr const char *kCalibrationScreen = "calibration";
// The notice about the save icon (D-197): pushed over the main menu at every launch.
constexpr const char *kAutosaveNoticeScreen = "autosave_notice";

constexpr const char *StateName(AppState state) {
    switch (state) {
    case AppState::Boot:
        return "boot";
    case AppState::MainMenu:
        return "main_menu";
    case AppState::Loading:
        return "loading";
    case AppState::Intro:
        return "intro";
    case AppState::Run:
        return "run";
    case AppState::Pause:
        return "pause";
    case AppState::Death:
        return "death";
    case AppState::Credits:
        return "credits";
    }
    return "?";
}

// True while the 3D world (or the run's own 2D screens) is what the display shows; false while the app's screen layer
// fills it.
constexpr bool ShowsWorld(AppState state) {
    return state == AppState::Intro || state == AppState::Run || state == AppState::Pause || state == AppState::Death ||
           state == AppState::Credits;
}

} // namespace app
