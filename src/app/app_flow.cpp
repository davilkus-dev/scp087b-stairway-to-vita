#include "app/app_flow.h"

#include "app/app_draw.h"
#include "app/app_view.h"
#include "app/language.h"
#include "app/save_icon.h"
#include "app/screen_registry.h"
#include "app/services.h"
#include "core/run_save.h"
#include "core/save_data.h"
#include "core/string_table.h"
#include "debug/debug_combo.h"
#include "engine/assets/string_file.h"
#include "engine/audio/audio.h"
#include "engine/render/memory_monitor.h"
#include "engine/scene/snapshot_exchange.h"
#include "engine/ui/screen.h"
#include "engine/ui/ui_renderer.h"
#include "platform/runtime.h"
#include "platform/stick.h"
#include "platform/touch.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace app {
namespace {

// Loading: the screen is shown for this many ticks before the map generation blocks the thread, so that at least a few
// frames of it reach the display (the render thread draws the last published view while the generation runs).
constexpr int kLoadingShowTicks = 3;

// M6 step 6.3: with debug mode on, a Start press waits this long (4 ticks, 67 ms) to see whether Select makes it Select + Start.
constexpr int kStartHoldTicks = 4;
// ... and a press of Triangle, Square or D-pad Down (buttons of the enable hold that the test scene's views also read) waits this long (8
// ticks, 133 ms) to see whether the other buttons of the hold follow: if they do, the press never reaches the view. Only with debug mode on.
constexpr int kComboHoldTicks = 8;

// M6 step 6.6 (D-154): the first-playthrough control hints (D-105): shown for 12.5 s (750 ticks counted while the run is in the Run state) at the
// start of the very first run, with a short fade at both ends.
constexpr int kHintTicks = 750; // 12.5 s (owner, 2026-12-07: 2.5 times the first 5 s)
constexpr int kHintFadeInTicks = 20;
constexpr int kHintFadeOutTicks = 40;
// Play waits at most this long (120 s of ticks) for the render thread to load the game set or switch its language.
constexpr int kGameSetWaitMaxTicks = 60 * 120;

// The finger as edges (ui::Touch): down this tick, up this tick, and the last place it was seen.
struct TouchTracker {
    bool wasDown = false;
    int lastX = 0, lastY = 0;
    ui::Touch Update(const platform::TouchPoint &point) {
        ui::Touch t;
        t.down = point.down;
        t.pressed = point.down && !wasDown;
        t.released = !point.down && wasDown;
        if (point.down) {
            lastX = point.x;
            lastY = point.y;
        }
        t.x = lastX;
        t.y = lastY;
        wasDown = point.down;
        return t;
    }
    void Reset() { wasDown = false; }
};

} // namespace

struct AppFlow::Impl : public Services {
    explicit Impl(debug::RenderTest &h) : host(h) {}

    debug::RenderTest &host;
    platform::Log *bootLog = nullptr;
    platform::EnterButton enter = platform::EnterButton::Cross;

    ui::Renderer uiRenderer;
    ui::FontSet fonts;
    core::StringTable strings[2]; // 0 English, 1 Russian; read-only after Init (both threads read them)
    ui::ScreenStack stack;
    AppDraw draw;
    // M6 step 6.6
    GameSet *gameSet = nullptr;
    bool gameSetRequested = false;
    std::uint64_t playPressedUs = 0; // M7 step 7.4: when the Loading state began (the Play press), for the time to the first gameplay frame
    int gameSetWaitTicks = 0;
    int hintTicks = -1; // -1: no hints; otherwise the ticks they have been up
    // M6 step 6.3 (D-153): the debug menu is a stack of its own (it opens over the run, where the main menu's stack is empty, and over
    // the main menu), and the two combinations that switch debug mode are watched here, before the state's own tick.
    ui::ScreenStack debugStack;
    debug::ComboWatcher combo;
    int startDelay = 0; // debug mode on: a Start press waits this many ticks for a Select that would make it the "off" combination
    struct DeferredPress {
        std::uint32_t bit;
        int ticks;
    } deferred[3] = {{debug::kButtonTriangle, 0}, {debug::kButtonSquare, 0}, {debug::kButtonDown, 0}};

    AppState state = AppState::Boot;
    bool systemRussian =
        false; // the system language, read once in Init: what the language setting "Auto" means (plan 16)
    bool playRequested = false;
    // M7 (D-159): Play fades the menu music out (1 s) BEFORE the loading screen: the menu stays on screen, taking no input, until the
    // engine reports the music silent or kPlayFadeMaxTicks have passed.
    static constexpr int kPlayFadeMaxTicks = 75; // 1.25 s: the 1 s fade plus the control thread's 4 ms steps and a margin
    int playFadeTicks = 0;
    char playReason[64] = {};
    game::Section playSection = game::Section::Upper;
    bool playContinues = false; // D-197: the Play under way is the saved run's Continue
    SaveIcon saveIcon;          // D-197
    int loadingTicks = 0;
    float loadingProgress = 0.0f;
    std::uint32_t ticks = 0;
    TouchTracker touch;
    // M6 step 6.5 (D-152)
    audio::Engine *audioEngine = nullptr; // null: SoLoud did not start
    core::SaveSettings applied;           // what ApplySettings last handed to the consumers
    bool appliedValid = false;
    bool crossMask =
        false; // the Cross that confirmed a menu item must not become the game's "interact" when it goes on

    // simulation thread -> render thread
    scene::TripleBuffer<AppView> view;
    const AppView *shown = nullptr; // render thread only

    // --- Services (what the screens may ask)
    void RequestPlay(game::Section section) override {
        playRequested = true;
        playContinues = false;
        playSection = section;
    }
    void RequestContinue() override {
        if (core::RunSave().HasRun()) {
            playRequested = true;
            playContinues = true;
        }
    }
    debug::DebugAccess DebugApi() override { return host.DebugApi(); }
    // The language of the menus is the Language setting of the save data (core::Save(), step 6.2): the one copy lives
    // there. Auto follows the system language (Russian systems: ru, every other: en, as the damaged-save notice does).
    bool Russian() const override { return LanguageIsRussian(core::Save().Settings().language, systemRussian); }
    void SetRussian(bool r) override {
        if (r == Russian()) {
            return;
        }
        core::SaveSettings settings = core::Save().Settings();
        settings.language = static_cast<std::uint8_t>(r ? core::Language::Russian : core::Language::English);
        core::Save().SetSettings(settings); // written at the next commit moment (leaving Settings), not here
        Logf("APP: language of the menus is now %s (saved language setting)", r ? "ru" : "en");
    }
    void Log(const char *line) override { host.PostLog(line); }
    // --- Services of step 6.5
    bool InGame() const override { return state == AppState::Pause; }
    void ResumeGame() override {
        if (game::Run *run = host.GameRun()) {
            run->RequestResume();
        }
    }
    void QuitToMenu() override {
        if (game::Run *run = host.GameRun()) {
            run->RequestQuit();
        }
    }

    void Logf(const char *format, ...) const __attribute__((format(printf, 2, 3))) {
        char line[192];
        va_list args;
        va_start(args, format);
        std::vsnprintf(line, sizeof line, format, args);
        va_end(args);
        host.PostLog(line);
    }

    ui::Context MakeContext() { return ui::Context{stack, strings[Russian() ? 1 : 0], fonts}; }
    ui::Context MakeDebugContext() { return ui::Context{debugStack, strings[Russian() ? 1 : 0], fonts}; }

    // --- THE transition: the only place that changes `state`, and one boot.log line for each change
    void Transition(AppState to, const char *reason) {
        if (to == state) {
            return;
        }
        Logf("APP: state %s -> %s (%s)", StateName(state), StateName(to), reason);
        const AppState from = state;
        state = to;
        if (from == AppState::Loading && (to == AppState::Intro || to == AppState::Run)) { // M7 step 7.4: plan 14's goal is under 5 s
            Logf("APP: Play to the first frame of the %s: %u ms (goal: under 5000; includes the map generation)", StateName(to),
                 static_cast<unsigned>((platform::MonotonicMicros() - playPressedUs) / 1000));
        }
        if (to == AppState::Run && from == AppState::Intro && core::Save().Settings().controlHintsShown == 0) {
            hintTicks = 0; // the very first run: the control hints (D-105)
            Logf("APP: the first run: the control hints are shown for 12.5 s");
        } else if (to == AppState::MainMenu) {
            hintTicks = -1; // left before they were over: not counted as shown
        }
        if (to == AppState::MainMenu && from == AppState::Credits && audioEngine != nullptr) {
            creditsExit = audioEngine->MusicNow();
            creditsExitTicks = kCreditsExitLogTicks;
        }
        if (to == AppState::MainMenu && from != AppState::Boot) { // M7 step 7.3 (D-157): the render thread writes the MEM: line
            render::memory_monitor::Request("returned to the main menu");
            if (audioEngine != nullptr) { // D-176: what the game's streamed music cost during the run that just ended
                char line[400];
                audioEngine->DescribeGameStreams(line, sizeof line, "run ended, back in the main menu");
                Logf("%s", line);
            }
        }
        if (to == AppState::MainMenu) {
            OpenMainMenu();
        } else if (to == AppState::Loading) {
            if (audioEngine != nullptr) { // M7 (D-159): what the streamed music cost so far (the control thread counts it)
                for (int slot = 0; slot < 2; ++slot) {
                    const audio::MusicStats m = audioEngine->MenuMusicStats(slot);
                    Logf("APP: music stream %d: reads %u (%.1f KiB), errors %u, reopens %u, longest read %u us, last start %u us; "
                         "crossfaded loops %u",
                         slot, m.reads, static_cast<double>(m.bytes) / 1024.0, m.readErrors, m.reopens, m.maxReadUs, m.lastStartUs,
                         audioEngine->MenuMusicLoops());
                }
            }
            playPressedUs = platform::MonotonicMicros();
            loadingTicks = 0;
            loadingProgress = 0.0f;
            gameSetRequested = false;
            gameSetWaitTicks = 0;
        } else if (to == AppState::Pause) {
            OpenPauseMenu();
        } else if (from == AppState::Pause) { // the game goes on (or ends): the pause menu closes
            ClosePauseMenu();
        }
    }

    // M6 step 6.5 (D-152): the pause menu is the root of the screen stack while the state is Pause, drawn over the
    // run's own frozen frame and "PAUSED" (the host draws the world, the layer hook draws the stack after it).
    void OpenPauseMenu() {
        ui::Context ctx = MakeContext();
        stack.Clear();
        stack.Push(kPauseMenuScreen);
        stack.ApplyPending(ctx);
    }
    void ClosePauseMenu() {
        ui::Context ctx = MakeContext();
        stack.Clear();
        stack.ApplyPending(ctx);
        if (game::Run *run = host.GameRun()) {
            run->SetPauseTitleShown(true);
        }
    }

    void OpenMainMenu() {
        ui::Context ctx = MakeContext();
        stack.Clear();
        stack.Push(kMainMenuScreen);
        stack.ApplyPending(ctx);
        playRequested = false;
    }

    // D-197: one short message about the saved run over the main menu (`text`: a string-table key), closed with OK.
    void PushSavedRunMessage(const char *text) {
        Logf("APP: message on the main menu: %s", text);
        ui::Context ctx = MakeContext();
        ui::ConfirmSpec spec;
        spec.title = "ui.saved.title";
        spec.text = text;
        spec.yes = "ui.ok";
        spec.no.clear(); // a notice: one button
        ui::PushConfirm(stack, std::move(spec));
        stack.ApplyPending(ctx);
    }

    // --- the pad as the menu's input: the enter button decides confirm and cancel (D-105)
    ui::UiInput BuildInput(const debug::TestInput &in) {
        ui::UiInput u;
        const auto bit = [&](debug::TestButton b, ui::Dir d) {
            if ((in.held & b) != 0) {
                u.held = static_cast<std::uint8_t>(u.held | d);
            }
        };
        bit(debug::kButtonUp, ui::kUp);
        bit(debug::kButtonDown, ui::kDown);
        bit(debug::kButtonLeft, ui::kLeft);
        bit(debug::kButtonRight, ui::kRight);
        // The left stick as one direction at a time (the dominant axis), once it is past the press threshold of the
        // movement keys (platform/stick.h): a stick resting off the centre never moves the menu. y is positive down.
        platform::StickValue stick;
        stick.x = in.moveX;
        stick.y = in.moveY;
        if (stick.magnitude() >= platform::kMovePressThreshold) {
            if (std::fabs(stick.x) > std::fabs(stick.y)) {
                u.held = static_cast<std::uint8_t>(u.held | (stick.x < 0 ? ui::kLeft : ui::kRight));
            } else {
                u.held = static_cast<std::uint8_t>(u.held | (stick.y < 0 ? ui::kUp : ui::kDown));
            }
        }
        const debug::TestButton enterBit =
            enter == platform::EnterButton::Circle ? debug::kButtonCircle : debug::kButtonCross;
        const debug::TestButton backBit =
            enter == platform::EnterButton::Circle ? debug::kButtonCross : debug::kButtonCircle;
        u.confirm = (in.pressed & enterBit) != 0;
        u.cancel = (in.pressed & backBit) != 0;
        u.start = (in.pressed & debug::kButtonStart) != 0;
        u.touch = touch.Update(platform::PeekTouch()); // menus only (D-113): never read while the game runs
        return u;
    }

    // --- M6 step 6.3 (D-153): debug mode. Called first in every tick with the pad of the tick, which it may change: with debug
    // mode on, Select held swallows the Start press (Select + Start is the "off" combination, not the pause). Returns true when
    // the debug menu is open: it takes the tick and the run waits (no state ticks).
    void OpenDebugMenu(debug::DebugAccess &api) {
        ui::Context ctx = MakeDebugContext();
        debugStack.Clear();
        debugStack.Push("debug_menu");
        debugStack.ApplyPending(ctx);
        api.state.menuOpen = true;
        api.tools.FreezeRun(true);
        // A16 (D-186): over the pause screen the pause menu is put away and the run's own pause is left, without a
        // tick: the debug menu holds the run, and every tool works as from play
        game::Run *run = host.GameRun();
        if (state == AppState::Pause && run != nullptr && run->DebugHoldPause()) {
            core::Save().Commit(); // the pause menu goes away without its Settings page's own leaving
            ObservePhase("the debug menu opened over the pause menu");
        }
    }
    // The pause that the debug menu put away comes back (with the pause menu), unless one of its tools ended it. Not
    // while the test scene is up: then the pause waits for the next time the menu closes over the run.
    bool ReturnHeldPause(debug::DebugAccess &api) {
        game::Run *run = host.GameRun();
        if (api.tools.TestMode() || run == nullptr || !run->DebugReturnPause()) {
            return false;
        }
        ObservePhase("the debug menu closed: the pause screen is back");
        return true;
    }
    void CloseDebugMenu(debug::DebugAccess &api) {
        if (!api.state.menuOpen) {
            return;
        }
        ui::Context ctx = MakeDebugContext();
        debugStack.Clear();
        debugStack.ApplyPending(ctx);
        api.state.menuOpen = false;
        ReturnHeldPause(api); // before the run is let go: its voices stay paused
        api.tools.FreezeRun(false);
    }
    bool TickDebug(debug::TestInput &in) {
        debug::DebugAccess api = host.DebugApi();
        debug::DebugState &dbg = api.state;
        dbg.inWorld = ShowsWorld(state);
        // M6 step 6.6: not while the boot or the loading screen is up, and in the main menu only once the game set is loaded (the first Play):
        // the debug menu's tools need the host's game part, which is built then (the combination does nothing before)
        const bool canOpen = (state == AppState::MainMenu && gameSet != nullptr && gameSet->Loaded()) || ShowsWorld(state);
        const debug::ComboEvent event = combo.Update(debug::HeldMask(in), dbg.enabled);
        // Select + Start is the "off" combination, not the pause. With debug mode on a Start press is held back for a few ticks (the two
        // buttons of one press rarely reach the pad in the same 1/60 s) and dropped if Select is down by then or arrives meanwhile;
        // with debug mode off nothing is touched: Start is the pause at once.
        if (!dbg.enabled) {
            startDelay = 0;
        } else {
            const bool selectDown = (in.held & debug::kButtonSelect) != 0;
            const bool startPressed = (in.pressed & debug::kButtonStart) != 0;
            if (startPressed) {
                in.pressed &= ~static_cast<std::uint32_t>(debug::kButtonStart);
                in.game.pauseHit = false;
                startDelay = selectDown ? 0 : kStartHoldTicks;
            } else if (selectDown) {
                startDelay = 0;
            } else if (startDelay > 0 && --startDelay == 0) {
                in.pressed |= debug::kButtonStart; // it was a plain Start: the pause, a few ticks late
                in.game.pauseHit = true;
            }
        }
        if (!dbg.enabled) {
            for (DeferredPress &d : deferred) {
                d.ticks = 0;
            }
        } else {
            // The buttons of the enable hold must not act on the view that is up (the test scene reads Triangle, Square and Down) while
            // the owner is still putting the hold together: two of the four held, or the hold complete, cancels the waiting presses.
            int formed = 0;
            const std::uint32_t held = debug::HeldMask(in);
            for (std::uint32_t bits = held & debug::kEnableCombo; bits != 0; bits &= bits - 1) {
                ++formed;
            }
            const bool cancel = event == debug::ComboEvent::Enable || formed >= 2;
            for (DeferredPress &d : deferred) {
                if (cancel) {
                    d.ticks = 0;
                    in.pressed &= ~d.bit;
                } else if ((in.pressed & d.bit) != 0) {
                    in.pressed &= ~d.bit;
                    d.ticks = kComboHoldTicks;
                } else if (d.ticks > 0 && --d.ticks == 0) {
                    in.pressed |= d.bit; // a plain press: delivered late
                }
            }
        }
        if (event == debug::ComboEvent::Disable) {
            const bool wasOpen = dbg.menuOpen;
            host.DebugDisable(); // first: noclip and the test scene are left while the menu, if open, still holds the
                                 // run
            CloseDebugMenu(api);
            const bool back = !wasOpen && ReturnHeldPause(api); // held while the test scene was up with the menu closed
            Logf("DEBUG: debug mode off (%s held)", debug::kDisableComboText);
            // the tick is not the game's while the menu goes away or the pause comes back: the two buttons of this
            // press must not reach the pause menu (Start resumes)
            return wasOpen || back;
        }
        if (event == debug::ComboEvent::Enable && canOpen && !dbg.menuOpen) {
            if (!dbg.enabled) {
                dbg.enabled = true;
                Logf("DEBUG: debug mode on (%s held), state %s", debug::kEnableComboText, StateName(state));
            }
            OpenDebugMenu(api);
            return true; // the buttons of the combination are not the menu's input this tick
        }
        if (!dbg.menuOpen) {
            return false;
        }
        ui::Context ctx = MakeDebugContext();
        debugStack.Tick(ctx, BuildInput(in));
        if (debugStack.Empty()) { // the root page was left (cancel, or its Close entry)
            CloseDebugMenu(api);
        }
        return true;
    }

    // --- one tick of each state
    void TickMenu(const debug::TestInput &in) {
        if (playFadeTicks > 0) { // Play was chosen: the music fades out, then the loading screen
            if (--playFadeTicks == 0 || audioEngine == nullptr || audioEngine->MenuMusicSilent()) {
                playFadeTicks = 0;
                Transition(AppState::Loading, playReason);
            }
            return;
        }
        ui::Context ctx = MakeContext();
        stack.Tick(ctx, BuildInput(in));
        if (stack.Empty() && !playRequested) { // a screen popped the root: never leave the player on an empty menu
            Logf("APP: the screen stack was empty in the main menu: it is opened again");
            OpenMainMenu();
        }
        if (playRequested) {
            playRequested = false;
            if (playContinues) {
                std::snprintf(playReason, sizeof playReason, "Continue: the saved run, floor %u",
                              static_cast<unsigned>(core::RunSave().Info().floor));
            } else {
                std::snprintf(playReason, sizeof playReason, "Play: section %s", game::SectionName(playSection));
            }
            if (audioEngine != nullptr && !audioEngine->MenuMusicSilent()) {
                playFadeTicks = kPlayFadeMaxTicks; // M7 (D-159): MusicWanted() is Off from now on
                Logf("APP: Play: the menu music fades out before the loading screen");
            } else {
                Transition(AppState::Loading, playReason);
            }
        }
    }

    // M7 (D-159): the music plays while the main menu (or a screen of it, or the debug menu opened there) is up, and not while Play is
    // fading it out; and during the ending-2 credits. Never in the loading screen, the intro, the run, the pause menu or death.
    // DEVIATION(D-159), DEVIATION(D-178): the port plays the menu's track under the original's credits (game.bb:4294-4357) too, from its start,
    // after a delay and under the radio speech (game/credits_music.h; presentation only: the credits' own sounds and logic are
    // untouched). When the credits end the main menu takes the same voice over: Credits -> Menu does not restart it.
    // Post-port batch 2 (D-170, owner 2026-12-14): the first-launch gamma calibration screen is silent; the menu music starts when it
    // closes into the main menu. The Settings re-open path is not "first launch" (calibrationDone is 1 by then): the music goes on.
    bool FirstLaunchCalibrationUp() const {
        return core::Save().Settings().calibrationDone == 0 && std::strcmp(stack.TopId(), kCalibrationScreen) == 0;
    }
    // D-197: so is the notice about the save icon, which every launch shows first.
    bool AutosaveNoticeUp() const { return std::strcmp(stack.TopId(), kAutosaveNoticeScreen) == 0; }
    audio::MusicMode MusicWanted() const {
        if (state == AppState::MainMenu && playFadeTicks == 0 && !AutosaveNoticeUp() && !playRequested && !FirstLaunchCalibrationUp()) {
            return audio::MusicMode::Menu;
        }
        return state == AppState::Credits && CreditsCue().play ? audio::MusicMode::Credits : audio::MusicMode::Off;
    }
    game::credits_music::Cue CreditsCue() const {
        const game::Run *run = state == AppState::Credits ? host.GameRun() : nullptr;
        return run != nullptr ? run->CreditsMusicCue() : game::credits_music::Cue{};
    }
    float MusicLevel() const { return state == AppState::Credits ? CreditsCue().level : 1.0f; }

    // C10 (D-178): the one line that shows the credits' music was not restarted by the return to the menu: its voice and stream
    // time at the change of state and half a second later.
    static constexpr int kCreditsExitLogTicks = 30;
    int creditsExitTicks = 0;
    audio::Engine::MusicPosition creditsExit;
    void LogCreditsExit() {
        if (creditsExitTicks <= 0 || --creditsExitTicks > 0 || audioEngine == nullptr) {
            return;
        }
        const audio::Engine::MusicPosition now = audioEngine->MusicNow();
        Logf("APP: credits -> main_menu music: voice %u at %.2f s before, voice %u at %.2f s after 0.5 s (%s)",
             static_cast<unsigned>(creditsExit.voice), creditsExit.seconds, static_cast<unsigned>(now.voice), now.seconds,
             creditsExit.voice == 0 ? "it had not started: the menu starts it"
             : creditsExit.voice == now.voice && now.seconds >= creditsExit.seconds ? "the same voice: not restarted"
                                                                                    : "ANOTHER VOICE: it was restarted");
    }

    void TickLoading() {
        if (++loadingTicks <= kLoadingShowTicks) {
            return; // the loading screen reaches the display first
        }
        // M6 step 6.6 (D-154): the game set is loaded at the FIRST Play (the boot loads the menu set only), and when the Language setting
        // differs from what is loaded the next Play replaces the language pictures and sounds (game_set.h); the render thread does the work
        // behind the loading screen. Later Plays find the set resident and only regenerate the map.
        if (gameSet != nullptr) {
            const bool needLoad = !gameSet->Loaded();
            // game.bb:730 loads the intro's sounds and pictures unless the option meant there, `skipintro`, is on (OB-004)
            const bool wantIntro = core::Save().Settings().skipIntro == 0;
            const bool needIntro = !needLoad && wantIntro && !gameSet->IntroLoaded();
            if (needLoad || gameSet->LoadedRussian() != Russian() || needIntro) {
                if (!gameSetRequested) {
                    gameSetRequested = true;
                    gameSetWaitTicks = 0;
                    Logf(needLoad ? "APP: the first Play: loading the game set (%s)" : "APP: Play after a setting changed: loading pictures and sounds (%s)",
                         Russian() ? "ru" : "en");
                    gameSet->SetIntroWanted(wantIntro);
                    gameSet->Request(Russian());
                }
                if (!gameSet->Finished() && ++gameSetWaitTicks < kGameSetWaitMaxTicks) {
                    return;
                }
                if (!gameSet->Finished() || !gameSet->Succeeded()) {
                    Logf("APP: the game set did not finish (%s)", gameSet->Finished() ? "failed" : "timed out");
                    if (needLoad || !gameSet->Loaded()) { // nothing to play with: back to the menu
                        Transition(AppState::MainMenu, "the game set could not be loaded");
                        if (playContinues) {
                            PushSavedRunMessage("ui.saved.failed");
                        }
                        return;
                    }
                }
            }
        }
        if (playContinues) { // D-197: no map generation, no intro, no control hints: the saved run goes on
            ApplySettings(true);
            if (!host.BeginContinue(Russian())) {
                host.EndPlay();
                Transition(AppState::MainMenu, "the saved run could not be continued");
                PushSavedRunMessage("ui.saved.failed");
                return;
            }
            loadingProgress = 1.0f;
            ObservePhase("loaded: the saved run goes on");
            return;
        }
        // The map generation of game.bb:707-849 (Run::StartRun, a second or so on this thread): the bar shows 0 until
        // it is done, then 1 (it is one step; the per-step progress of the boot's loading is step 6.6's)
        // The intro runs for the first area's upper sector unless the player asked to skip it: `skipintro` of
        // game.bb:761, the Skip intro setting of the save data (step 6.5 puts it in the Settings; the default is off)
        const bool upper = playSection == game::Section::Upper;
        const bool playIntro = upper && core::Save().Settings().skipIntro == 0;
        ApplySettings(true); // the player's Brightness, sensitivity and invert reach the run before it starts
        host.BeginPlay(playSection, playIntro, Russian());
        loadingProgress = 1.0f;
        ObservePhase("loaded: the run is built");
    }

    void TickRun(const debug::TestInput &in) {
        if (state == AppState::Run && hintTicks >= 0 && ++hintTicks >= kHintTicks) {
            hintTicks = -1; // shown: the flag is set and committed (D-149 layout, the byte controlHintsShown)
            core::SaveSettings settings = core::Save().Settings();
            settings.controlHintsShown = 1;
            core::Save().SetSettings(settings);
            core::Save().Commit();
            Logf("APP: the control hints were shown (controlHintsShown saved)");
        }
        debug::TestInput runInput = in;
        if (state == AppState::Pause) {
            TickPauseMenu(in);
            // The pause screen's keys belong to the menu (D-152): Start resumes, the enter button confirms, the D-pad
            // moves. The run's own pass of the loop reads none of them (Resume and Quit come through Run::RequestResume
            // / RequestQuit).
            runInput.game.pauseHit = false;
            runInput.game.quitHeld = false;
            crossMask = true;
        }
        if (crossMask && state != AppState::Pause && (in.held & debug::kButtonCross) == 0) {
            crossMask = false; // the Cross is up again: the game's interact reads it as before
        }
        if (crossMask) {
            runInput.game.interact = in.rHeld; // R still interacts; a Cross that began in the menu does not
        }
        host.Tick(runInput);
        if (host.TakeQuitToMenu()) {
            host.EndPlay();
            core::Save()
                .Commit(); // the end of a run is a commit moment (core/save_data.h): the deepest floor, the counters
            Transition(AppState::MainMenu, "the run ended: the pause or death screen's quit, or the credits are over");
            return;
        }
        ObservePhase(nullptr);
    }

    // The pause menu's tick (M6 step 6.5): the stack with the pad as the menu's input, and "PAUSED" hidden while the
    // Settings or Controls page is on top of it (a confirmation dialog over the menu itself keeps the title).
    void TickPauseMenu(const debug::TestInput &in) {
        if (stack.Empty() && !stack.HasPending()) {
            OpenPauseMenu();
        }
        ui::Context ctx = MakeContext();
        stack.Tick(ctx, BuildInput(in));
        if (game::Run *run = host.GameRun()) {
            const bool dialogOverMenu = stack.Depth() == 2 && std::strcmp(stack.TopId(), "confirm") == 0;
            run->SetPauseTitleShown(stack.Depth() <= 1 || dialogOverMenu);
        }
    }

    // M6 step 6.5 (D-152, plan 15.3): every Settings row is applied AT ONCE. The screens only write
    // core::Save().Settings(); this reads it every tick (a handful of compares) and hands what changed to whoever uses
    // it, on this thread. The Mode row is level-triggered: it asks again every tick until the clock profile is in force
    // (a switch under way refuses). Nothing is stored here: the one copy of every setting is core::Save(); `applied`
    // only remembers what was handed on.
    void ApplySettings(bool force) {
        const core::SaveSettings &s = core::Save().Settings();
        const bool first = force || !appliedValid;
        if (first || s.gammaX100 != applied.gammaX100) {
            host.SetDisplayGamma(static_cast<float>(s.gammaX100) / 100.0f); // post_final, D-137 item 9, D-148 item 6
        }
        if (audioEngine != nullptr && (first || s.volMaster != applied.volMaster || s.volMusic != applied.volMusic ||
                                       s.volEffects != applied.volEffects)) {
            audioEngine->SetMasterVolume(static_cast<float>(s.volMaster) / 100.0f);
            audioEngine->SetGroupVolume(audio::SoundGroup::Music, static_cast<float>(s.volMusic) / 100.0f);
            audioEngine->SetGroupVolume(audio::SoundGroup::Effects, static_cast<float>(s.volEffects) / 100.0f);
        }
        if (first || s.brightness != applied.brightness || s.lookSensitivity != applied.lookSensitivity ||
            s.invertLookY != applied.invertLookY) {
            if (game::Run *run = host.GameRun()) {
                run->SetPlayerSettings(s.brightness, s.lookSensitivity, s.invertLookY != 0);
            }
        }
        if (first || s.powerMode != applied.powerMode) {
            Logf("APP: settings applied: mode %s, gamma %.2f, brightness %d, sensitivity %.2f, invert %d, volumes "
                 "%u/%u/%u",
                 s.powerMode == static_cast<std::uint8_t>(core::PowerMode::BatterySaver) ? "battery saver"
                                                                                         : "performance",
                 static_cast<double>(s.gammaX100) / 100.0, static_cast<int>(s.brightness),
                 static_cast<double>(s.lookSensitivity), static_cast<int>(s.invertLookY),
                 static_cast<unsigned>(s.volMaster), static_cast<unsigned>(s.volMusic),
                 static_cast<unsigned>(s.volEffects));
        }
        applied = s;
        appliedValid = true;
        host.RequestProfile(s.powerMode == static_cast<std::uint8_t>(core::PowerMode::BatterySaver)
                                ? platform::ClockProfile::BatterySaver
                                : platform::ClockProfile::Performance);
    }

    // The state the run's own phase maps to (app_state.h). Idle while in a Run state is the debug render test.
    void ObservePhase(const char *firstReason) {
        const game::Run::Phase phase = host.RunPhase();
        AppState to = AppState::Run;
        const char *why = "the game goes on";
        switch (phase) {
        case game::Run::Phase::Intro:
            to = AppState::Intro;
            why = "the done screen / the intro (game.bb:742-801)";
            break;
        case game::Run::Phase::Paused:
            to = AppState::Pause;
            why = "the pause screen opened (game.bb:887-934)";
            break;
        case game::Run::Phase::Dead:
            to = AppState::Death;
            why = "the death screen (game.bb:5482-5530)";
            break;
        case game::Run::Phase::Credits:
            to = AppState::Credits;
            why = "the credits (game.bb:4294-4357)";
            break;
        case game::Run::Phase::Playing:
            why = state == AppState::Intro
                      ? "the intro is over: the first tick of the run"
                      : (state == AppState::Pause ? "the pause screen closed" : "the death screen's restart");
            break;
        case game::Run::Phase::WhiteOut:
            why = "the first ending's white-out is part of the run";
            break;
        case game::Run::Phase::Idle:
            why = "the debug render test (debug menu: Test views)";
            break;
        }
        if (firstReason != nullptr) {
            why = firstReason;
        }
        Transition(to, why);
    }

    // --- the render thread's side
    bool Poll() {
        if (gameSet != nullptr) {
            gameSet->RenderStep(); // M6 step 6.6: a pending load of the game set or language switch runs here, on the render thread
        }
        if (view.Acquire()) {
            shown = &view.Front();
        }
        return shown == nullptr || !ShowsWorld(shown->state);
    }
    void DrawLayer() {
        if (shown == nullptr) {
            return;
        }
        if (shown->state == AppState::MainMenu) {
            // M7 (D-159): the main menu and every screen opened from it (section selector, settings, credits, manual; the debug menu
            // when it is opened there) stand on the hallway picture; never the pause menu or the debug menu over the run (the world
            // is behind those).
            draw.DrawMenuBackground(platform::MonotonicMicros());
        }
        if (shown->debugMenu || shown->hints || shown->saveIcon || shown->state == AppState::MainMenu ||
            shown->state == AppState::Pause) { // Pause: over the run's own frame; hints, save icon: over the run
            uiRenderer.Draw(shown->ui);
        } else if (shown->state == AppState::Loading) {
            draw.DrawLoading(shown->loading, shown->russian);
        }
    }
    static bool PollThunk(void *user) { return static_cast<Impl *>(user)->Poll(); }
    static void DrawThunk(void *user) { static_cast<Impl *>(user)->DrawLayer(); }

    // M6 step 6.6 (D-154, D-105): the first-playthrough control hints. Small and quiet (owner, 2026-12-07): the SMALL menu font (24 px) only,
    // in the TOP-LEFT corner 24 px from the edges, one compact row per action: the button symbol(s) in a left column of fixed width (the widest
    // symbol group), the action word to the right, the rows 4 px apart, on a light translucent backing (alpha 90, 10 px of padding). Fades in
    // over 1/3 s and out over 2/3 s. About 390 x 160 px in English.
    void BuildHints(ui::DrawList &out) {
        struct Row {
            const char *symbols;
            const char *action;
        };
        static const Row kRows[5] = {{"ui.hints.sym.move", "ui.hints.act.move"},
                                     {"ui.hints.sym.look", "ui.hints.act.look"},
                                     {"ui.hints.sym.sprint", "ui.hints.act.sprint"},
                                     {"ui.hints.sym.interact", "ui.hints.act.interact"},
                                     {"ui.hints.sym.pause", "ui.hints.act.pause"}};
        constexpr int kMargin = 24, kPad = 10, kGap = 16, kRowGap = 4;
        const core::StringTable &table = strings[Russian() ? 1 : 0];
        float alpha = 1.0f;
        if (hintTicks < kHintFadeInTicks) {
            alpha = static_cast<float>(hintTicks) / static_cast<float>(kHintFadeInTicks);
        } else if (hintTicks > kHintTicks - kHintFadeOutTicks) {
            alpha = static_cast<float>(kHintTicks - hintTicks) / static_cast<float>(kHintFadeOutTicks);
        }
        alpha = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
        int symbolWidth = 0, actionWidth = 0;
        for (const Row &row : kRows) {
            const char *sym = table.Get(row.symbols);
            const char *act = table.Get(row.action);
            if (sym != nullptr) {
                symbolWidth = std::max(symbolWidth, fonts.Width(ui::FontId::Small, sym));
            }
            if (act != nullptr) {
                actionWidth = std::max(actionWidth, fonts.Width(ui::FontId::Small, act));
            }
        }
        const int rowHeight = fonts.Height(ui::FontId::Small);
        const int width = kPad + symbolWidth + kGap + actionWidth + kPad;
        const int height = kPad + 5 * rowHeight + 4 * kRowGap + kPad;
        out.Fill(kMargin, kMargin, width, height, ui::Color{0, 0, 0, static_cast<std::uint8_t>(90.0f * alpha)});
        const ui::Color symbolInk{255, 255, 255, static_cast<std::uint8_t>(255.0f * alpha)};
        const ui::Color actionInk{215, 215, 215, static_cast<std::uint8_t>(235.0f * alpha)};
        int y = kMargin + kPad;
        for (const Row &row : kRows) {
            const char *sym = table.Get(row.symbols);
            const char *act = table.Get(row.action);
            if (sym != nullptr) {
                out.Text(ui::FontId::Small, kMargin + kPad, y, sym, symbolInk);
            }
            if (act != nullptr) {
                out.Text(ui::FontId::Small, kMargin + kPad + symbolWidth + kGap, y, act, actionInk);
            }
            y += rowHeight + kRowGap;
        }
    }

    void PublishView() {
        AppView &v = view.Back();
        v.state = state;
        v.loading = loadingProgress;
        v.russian = Russian();
        v.ui.Clear();
        v.debugMenu = host.DebugApi().state.menuOpen;
        v.hints = false;
        if (v.debugMenu) { // M6 step 6.3: the debug menu: over the world (dimmed), or alone in the main menu; it covers the pause menu
            if (ShowsWorld(state)) {
                v.ui.Fill(0, 0, ui::kScreenWidth, ui::kScreenHeight, ui::Color{0, 0, 0, 150});
            }
            ui::Context ctx = MakeDebugContext();
            debugStack.Draw(v.ui, ctx);
        } else if (state == AppState::MainMenu || state == AppState::Pause) {
            ui::Context ctx = MakeContext();
            stack.Draw(v.ui, ctx);
        } else if (state == AppState::Run && hintTicks >= 0) {
            v.hints = true;
            BuildHints(v.ui);
        }
        v.saveIcon = ShowsWorld(state) && saveIcon.Visible();
        if (v.saveIcon) { // D-197: last, over the hints, the pause menu or the debug menu, in the corner none of them uses
            constexpr int kSize = SaveIcon::kSize, kMargin = SaveIcon::kMargin;
            v.ui.Picture(ui::ImageId::SaveIcon, ui::kScreenWidth - kMargin - kSize, ui::kScreenHeight - kMargin - kSize,
                         kSize, kSize, ui::Color{255, 255, 255, static_cast<std::uint8_t>(saveIcon.Alpha())});
        }
        view.Publish();
    }
};

AppFlow::AppFlow(debug::RenderTest &host) : impl_(std::make_unique<Impl>(host)) {}
AppFlow::~AppFlow() = default;

AppState AppFlow::State() const {
    return impl_->state;
}

void AppFlow::SetAudio(audio::Engine *engine) {
    impl_->audioEngine = engine;
}

void AppFlow::SetGameSet(GameSet *gameSet) {
    impl_->gameSet = gameSet;
}

bool AppFlow::Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log) {
    Impl &d = *impl_;
    d.bootLog = &log;
    d.enter = enterButton;
    log.Write("APP: state boot (the resources are loaded, the app flow starts)\n");
    if (!d.uiRenderer.Init(resources, log)) {
        return false;
    }
    d.fonts = d.uiRenderer.Fonts();
    static const char *const kStringFiles[2] = {"app0:assets/strings/en.txt", "app0:assets/strings/ru.txt"};
    for (int i = 0; i < 2; ++i) {
        if (!assets::LoadStringTable(kStringFiles[i], d.strings[i], log)) {
            return false;
        }
        d.strings[i].SetEnterSymbol(enterButton == platform::EnterButton::Circle ? core::kSymbolCircle
                                                                                 : core::kSymbolCross);
    }
    if (!d.draw.Init(d.strings[0], d.strings[1], log) || !d.draw.InitMenuBackground(resources, log)) {
        return false;
    }
    d.systemRussian = platform::SystemLanguageIsRussian();
    log.Write("APP: menu language %s (saved setting %u: 0 auto, 1 en, 2 ru; the system language is %s)\n",
              d.Russian() ? "ru" : "en", static_cast<unsigned>(core::Save().Settings().language),
              d.systemRussian ? "Russian" : "not Russian");
    // The screens: every file that registered one (screen_registry.h). A duplicate id is a bug of the build, not a
    // choice.
    Services &services = d;
    for (const RegisteredScreen &r : RegisteredScreens()) {
        const ScreenFactory factory = r.factory;
        if (!d.stack.Register(r.id, [factory, &services]() { return factory(services); }) ||
            !d.debugStack.Register(r.id, [factory, &services]() { return factory(services); })) {
            log.Write("APP: FAIL two files registered the screen id \"%s\"\n", r.id);
            log.Flush();
            return false;
        }
    }
    if (!d.stack.Has(kMainMenuScreen)) {
        log.Write("APP: FAIL no screen with the id \"%s\" (the root of the menu) is registered\n", kMainMenuScreen);
        log.Flush();
        return false;
    }
    {
        char ids[160] = "";
        for (const RegisteredScreen &r : RegisteredScreens()) {
            std::snprintf(ids + std::strlen(ids), sizeof ids - std::strlen(ids), "%s%s", ids[0] != '\0' ? "," : "",
                          r.id);
        }
        log.Write("APP: %u screens registered: %s\n", static_cast<unsigned>(RegisteredScreens().size()), ids);
    }
    d.stack.SetLogger([&d](const char *line) { d.host.PostLog(line); });
    d.debugStack.SetLogger([&d](const char *line) { d.host.PostLog(line); }); // M6 step 6.3

    debug::ScreenLayer layer;
    layer.poll = &Impl::PollThunk;
    layer.draw = &Impl::DrawThunk;
    layer.user = &d;
    d.host.SetScreenLayer(layer);
    d.ApplySettings(true); // the saved gamma, volumes and Mode are in force from the first frame of the menu

    // Boot -> the main menu. The run is built at the first Play (game_set.h), so there is nothing to wait for here.
    d.Transition(AppState::MainMenu, "boot finished: the main menu is the first screen");
    // What a launch shows over the main menu before it can be used; the LAST one pushed is seen first: the notice about
    // the save icon (every launch), the display gamma calibration (the first launch), then what the boot found out about
    // a saved run that cannot be continued (once: the files have been replaced, platform/save_data.cpp).
    const core::RunLoad savedRun = core::RunSave().TakeNotice();
    if (savedRun == core::RunLoad::Damaged || savedRun == core::RunLoad::OtherVersion) {
        d.PushSavedRunMessage(savedRun == core::RunLoad::Damaged ? "ui.saved.damaged" : "ui.saved.version");
    }
    // Post-port batch 2 (D-170, TODO C2): the display-gamma calibration screen opens ONCE, over the main menu, before the
    // player can do anything else: `calibrationDone` is 0 on a first launch and in every save written before this screen
    // existed (the byte was in the layout since version 1 and never set). Leaving it with Continue sets and commits the flag.
    if (core::Save().Settings().calibrationDone == 0) {
        ui::Context ctx = d.MakeContext();
        d.stack.Push(kCalibrationScreen);
        d.stack.ApplyPending(ctx);
        log.Write("APP: calibrationDone is 0: the display gamma calibration screen opens over the main menu\n");
    }
    {
        ui::Context ctx = d.MakeContext();
        d.stack.Push(kAutosaveNoticeScreen);
        d.stack.ApplyPending(ctx);
    }
    d.PublishView();
    log.Flush();
    return true;
}

void AppFlow::Tick(const debug::TestInput &rawInput) {
    Impl &d = *impl_;
    ++d.ticks;
    d.saveIcon.Tick(core::RunSave().Writing()); // D-197: also while the debug menu holds the run
    d.ApplySettings(false); // M6 step 6.5: every Settings row is applied at once, whichever screen changed it
    if (d.audioEngine != nullptr) {
        d.audioEngine->SetMusicLevel(d.MusicLevel()); // C10; before SetMusic: a pass from silence starts at this level
        d.audioEngine->SetMusic(d.MusicWanted()); // M7 (D-159); the engine fades it in and out by itself
        d.LogCreditsExit();
    }
    debug::TestInput input = rawInput; // M6 step 6.3: debug mode may take a button out of it (Select + Start is not the pause)
    if (d.TickDebug(input)) {
        return; // the debug menu is open: the run waits, the menu is the only thing that ticks (the pause menu does not open)
    }
    switch (d.state) {
    case AppState::Boot:
        break;
    case AppState::MainMenu:
        d.TickMenu(input);
        break;
    case AppState::Loading:
        d.TickLoading();
        break;
    case AppState::Intro:
    case AppState::Run:
    case AppState::Pause:
    case AppState::Death:
    case AppState::Credits:
        d.TickRun(input);
        break;
    }
}

void AppFlow::Publish() {
    Impl &d = *impl_;
    if (ShowsWorld(d.state)) {
        d.host.Publish(); // the run's HUD (its frames go out inside Tick); before the view: the render thread reads in
                          // the opposite order
    }
    d.PublishView();
}

void AppFlow::OnResume() {
    Impl &d = *impl_;
    d.touch.Reset();
    d.combo.Reset();
    d.Logf("APP: resumed in state %s", StateName(d.state));
    // Plan 15.4: on resume the game opens the pause screen if pausing is allowed on that floor; otherwise it goes on as
    // the original would. Only in the game itself (not the intro, the death screen, the endings: the run says no).
    // M6 step 6.3: not while the debug menu is open (it holds the run; the pause layer never opens under it)
    // D-186: and not over the test scene (the run is not on screen). A pause that the debug menu has put away comes
    // back when the menu closes, as before the suspend.
    if (d.state == AppState::Run && !d.host.DebugApi().state.menuOpen &&
        d.host.RunPhase() == game::Run::Phase::Playing) {
        game::Run *run = d.host.GameRun();
        if (run != nullptr && run->OpenPauseIfAllowed()) {
            d.ObservePhase("resumed from suspend: the pause screen opens (plan 15.4)");
        }
    }
}

} // namespace app
