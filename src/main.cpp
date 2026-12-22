#include "app/app_flow.h"
#include "app/boot_checks.h"
#include "app/boot_sequence.h"
#include "app/language.h"
#include "app/return_report.h"
#include "app/game_set.h"
#include "core/fixed_tick.h"
#include "core/save_data.h"
#include "debug/render_test.h"
#include "engine/assets/pack.h"
#include "engine/audio/audio.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/boot_screens.h"
#include "engine/render/loading_screen.h"
#include "engine/render/memory_monitor.h"
#include "engine/render/painter.h"
#include "engine/render/resource_set.h"
#include "engine/render/shader_registry.h"
#include "game/game_input.h"
#include "game/save_notice.h"
#include "platform/clock_profile.h"
#include "platform/memory_info.h"
#include "platform/log.h"
#include "platform/runtime.h"
#include "platform/save_data.h"
#include "platform/stick.h"
#include "platform/system_settings.h"
#include "platform/thread.h"
#include "platform/touch.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>

#include <atomic>
#include <cinttypes>
#include <cstdint>
#include <memory>

namespace {

enum class Activity { Paused, Active, Failed, Quit };
constexpr std::uint32_t kIdlePollUs = 10000;
constexpr std::uint64_t kLogIntervalUs = 5000000;

std::uint32_t TestButtons(std::uint32_t buttons) {
    std::uint32_t out = 0;
    const struct {
        std::uint32_t vita, test;
    } map[] = {{SCE_CTRL_CROSS, debug::kButtonCross},
               {SCE_CTRL_CIRCLE, debug::kButtonCircle},
               {SCE_CTRL_TRIANGLE, debug::kButtonTriangle},
               {SCE_CTRL_SQUARE, debug::kButtonSquare},
               {SCE_CTRL_UP, debug::kButtonUp},
               {SCE_CTRL_DOWN, debug::kButtonDown},
               {SCE_CTRL_LEFT, debug::kButtonLeft},
               {SCE_CTRL_RIGHT, debug::kButtonRight},
               {SCE_CTRL_SELECT, debug::kButtonSelect},
               {SCE_CTRL_START, debug::kButtonStart}};
    for (const auto &entry : map) {
        if ((buttons & entry.vita) != 0) {
            out |= entry.test;
        }
    }
    return out;
}

// The pad as the original's keys and mouse (game/game_input.h; D-105, M5 step 5.1): the left stick (eight sectors of 45
// degrees, speed never scales with the tilt) and the D-pad are W A S D, L (or L3 on a PS TV) is Left Shift, R or Cross
// is the left mouse button, Start is Esc, D-pad left / right are the - and = of the pause screen, the system's enter
// button is Space (the pause screen's quit), the right stick is the mouse speed. Both sticks come through ONE fixed
// dead zone (platform/stick.h).
game::GameInput MakeGameInput(const platform::PadState &pad, std::uint32_t previousButtons,
                              const platform::StickValue &left, const platform::StickValue &right,
                              platform::EnterButton enter) {
    const std::uint32_t b = pad.buttons;
    const platform::Directions stick = platform::DirectionsFromStick(left);
    game::GameInput g;
    g.stickDirs =
        static_cast<std::uint8_t>((stick.forward ? game::kDirForward : 0) | (stick.back ? game::kDirBack : 0) |
                                  (stick.left ? game::kDirLeft : 0) | (stick.right ? game::kDirRight : 0));
    g.dpadDirs = static_cast<std::uint8_t>(
        ((b & SCE_CTRL_UP) != 0 ? game::kDirForward : 0) | ((b & SCE_CTRL_DOWN) != 0 ? game::kDirBack : 0) |
        ((b & SCE_CTRL_LEFT) != 0 ? game::kDirLeft : 0) | ((b & SCE_CTRL_RIGHT) != 0 ? game::kDirRight : 0));
    g.forward = (g.stickDirs & game::kDirForward) != 0 || (g.dpadDirs & game::kDirForward) != 0;
    g.back = (g.stickDirs & game::kDirBack) != 0 || (g.dpadDirs & game::kDirBack) != 0;
    g.left = (g.stickDirs & game::kDirLeft) != 0 || (g.dpadDirs & game::kDirLeft) != 0;
    g.right = (g.stickDirs & game::kDirRight) != 0 || (g.dpadDirs & game::kDirRight) != 0;
    g.sprint = (b & (SCE_CTRL_LTRIGGER | SCE_CTRL_L3)) != 0;
    g.interact = (b & (SCE_CTRL_RTRIGGER | SCE_CTRL_CROSS)) != 0;
    g.pauseHit = ((b & ~previousButtons) & SCE_CTRL_START) != 0;
    g.sensitivityDown = (b & SCE_CTRL_LEFT) != 0;
    g.sensitivityUp = (b & SCE_CTRL_RIGHT) != 0;
    g.quitHeld = (b & (enter == platform::EnterButton::Circle ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS)) != 0;
    g.lookX = right.x;
    g.lookY = right.y;
    return g;
}

struct Simulation {
    // The clock profile in force. Changed only by the simulation thread (resume applies it again; the debug scene's
    // profile switch of M3 step 3.4 stores the new one), read at resume.
    std::atomic<platform::ClockProfile> profile;
    const bool rendererReady;
    platform::Log &log;
    std::atomic<Activity> activity{Activity::Paused};
    // M3 step 3.3 debug scene (debug/render_test.h): the simulation thread changes the scene and publishes snapshots,
    // the render thread draws them. `scene` is set once, by the main thread, before `sceneReady` is stored with release
    // order; the simulation thread uses it only after it has seen the flag (D-116).
    debug::RenderTest *scene = nullptr;
    // M6 step 6.1: the app flow (src/app/app_flow.h) sits between this loop and the host: it owns the app's states, the menu and
    // the way into and out of the run, and calls the host's Tick and Publish itself. Set with `scene`, before `sceneReady`.
    app::AppFlow *flow = nullptr;
    std::atomic<bool> sceneReady{false};
    // D-187: what happens on the way back from the system, for platform.log; set up before the simulation thread starts.
    app::ReturnReport report{};
    // M4 step 4.3: the engine audio, set before the simulation thread starts (null if SoLoud did not start). The
    // lifecycle below pauses and resumes every voice through it (D-141 item 7).
    audio::Engine *audio = nullptr;
    // The system's enter button, read by the main thread before `sceneReady` is stored (release) and used by the
    // simulation thread after it has seen the flag (acquire): the pause screen's quit button.
    platform::EnterButton enterButton = platform::EnterButton::Cross;
};

struct TickStats {
    std::uint64_t ticks = 0;
    std::uint64_t lateTicks = 0;
    std::uint64_t droppedTicks = 0;
};

void WriteStats(platform::Log &log, const char *event, std::uint64_t now, const TickStats &stats) {
    const std::uint64_t droppedUs = stats.droppedTicks * core::FixedTick::kMicrosPerSecond / core::FixedTick::kRate;
    log.Write("tick event=%s time_us=%" PRIu64 " ticks=%" PRIu64 " late_ticks=%" PRIu64 " dropped_ticks=%" PRIu64
              " dropped_us=%" PRIu64 "\n",
              event, now, stats.ticks, stats.lateTicks, stats.droppedTicks, droppedUs);
    log.Flush();
}

int RunSimulation(SceSize, void *args) {
    auto &simulation = **static_cast<Simulation **>(args);
    auto &log = simulation.log;
    platform::Lifecycle lifecycle;
    const int padStatus = platform::InitPad();
    log.Write("INPUT: pad sampling mode ANALOG set, status=%d (the sticks' raw bytes are logged by the run)\n",
              padStatus);
    // M6 step 6.1 (D-113, D-148 item 4): the front touch screen, read only while a menu is up. A failure (a PS TV has no
    // panel) is only logged: every menu works with the buttons alone.
    const int touchStatus = platform::InitTouch();
    const platform::TouchMapping &touchMap = platform::CurrentTouchMapping();
    log.Write("INPUT: front touch sampling status=%d, panel %dx%d from (%d,%d) mapped to 960x544 (menus only)\n",
              touchStatus, touchMap.width, touchMap.height, touchMap.minX, touchMap.minY);
    const int lifecycleStatus = lifecycle.Init();
    if (padStatus < 0 || lifecycleStatus < 0) {
        log.Write("Platform init failed: pad=%d power_callback=%d\n", padStatus, lifecycleStatus);
        log.Flush();
        simulation.activity.store(Activity::Failed);
        return 1;
    }

    core::FixedTick timer;
    TickStats stats;
    std::uint64_t nextSampleUs = 0;
    std::uint32_t previousButtons = 0;
    bool paused = true;
    bool reapplyClocks = false;
    bool firstTickAfterResume = false;
    // D-187: after a resume the clocks are set at once and read back while the loop goes on (the picture does not wait
    // for them); the voices stay held until the readback.
    platform::ClockApply clocks;
    bool voicesHeld = false;
    for (;;) {
        const auto app = lifecycle.Poll();
        simulation.report.Loop(platform::MonotonicMicros(),
                               app.pauseReason == nullptr && !app.resumed && !paused);
        if (app.quit) {
            simulation.report.Finish(platform::MonotonicMicros());
            WriteStats(log, "quit", platform::MonotonicMicros(), stats);
            simulation.activity.store(Activity::Quit);
            return 0;
        }
        if (app.pauseReason != nullptr) {
            simulation.activity.store(Activity::Paused);
            if (simulation.audio != nullptr) {
                simulation.audio->SetSystemPaused(
                    true); // PS button, LiveArea overlay, sleep: every voice pauses (D-141)
            }
            clocks.Cancel();
            voicesHeld = false;
            if (!reapplyClocks) {
                simulation.report.Paused(platform::MonotonicMicros(), app.pauseReason);
                log.Write("pause reason=%s status=%d\n", app.pauseReason, app.error);
                WriteStats(log, "pause", platform::MonotonicMicros(), stats);
            }
            paused = true;
            reapplyClocks = true;
            platform::WaitForEvents(kIdlePollUs);
            continue;
        }
        if (paused || app.resumed) {
            if (reapplyClocks || app.resumed) {
                if (simulation.audio != nullptr) {
                    // After sleep the process is frozen before it can poll (M1), so the first thing it sees is the
                    // resume: hold the voices silent while the clocks are applied again.
                    simulation.audio->SetSystemPaused(true);
                }
                simulation.report.Resumed(platform::MonotonicMicros());
                clocks.Begin(simulation.profile.load(), "resume", platform::MonotonicMicros());
                voicesHeld = true;
                simulation.report.ClocksSet(platform::MonotonicMicros());
                WriteStats(log, "resume", platform::MonotonicMicros(), stats);
                firstTickAfterResume = true;
                if (simulation.sceneReady.load(std::memory_order_acquire)) {
                    simulation.flow->OnResume();
                }
                simulation.report.AppTold(platform::MonotonicMicros());
            }
            const auto now = platform::MonotonicMicros();
            timer.Reset(now);
            nextSampleUs = now + kLogIntervalUs;
            simulation.activity.store(simulation.rendererReady ? Activity::Active : Activity::Failed);
            if (simulation.audio != nullptr && !voicesHeld) {
                simulation.audio->SetSystemPaused(false); // the voices go on where they were
            }
            paused = false;
            reapplyClocks = false;
            // Poll again before ticking: another system transition may have arrived meanwhile.
            continue;
        }
        if (voicesHeld) {
            const platform::ClockApply::State state = clocks.Step(platform::MonotonicMicros(), log);
            if (state != platform::ClockApply::State::Settling) {
                simulation.report.ClocksDone(platform::MonotonicMicros(), clocks.Attempts(),
                                             state == platform::ClockApply::State::Verified);
                if (simulation.audio != nullptr) {
                    simulation.audio->SetSystemPaused(false); // the voices go on where they were
                }
                voicesHeld = false;
            }
        }
        if (!simulation.rendererReady) {
            platform::WaitForEvents(kIdlePollUs);
            continue;
        }

        const auto now = platform::MonotonicMicros();
        const auto batch = timer.Advance(now);
        const bool sceneReady = simulation.sceneReady.load(std::memory_order_acquire);
        for (unsigned i = 0; i < batch.ticks; ++i) {
            const platform::PadState pad = platform::ReadPad();
            if (sceneReady) {
                const platform::StickValue leftStick = platform::ApplyStickDeadZone(pad.lx, pad.ly);
                const platform::StickValue rightStick = platform::ApplyStickDeadZone(pad.rx, pad.ry);
                debug::TestInput input;
                input.pressed = TestButtons(pad.buttons & ~previousButtons);
                input.held = TestButtons(pad.buttons);
                input.moveX = leftStick.x;
                input.moveY = leftStick.y;
                input.lookX = rightStick.x;
                input.lookY = rightStick.y;
                input.rawLX = pad.lx;
                input.rawLY = pad.ly;
                input.rawRX = pad.rx;
                input.rawRY = pad.ry;
                input.lHeld = (pad.buttons & SCE_CTRL_LTRIGGER) != 0;
                input.rHeld = (pad.buttons & SCE_CTRL_RTRIGGER) != 0;
                input.game = MakeGameInput(pad, previousButtons, leftStick, rightStick, simulation.enterButton);
                simulation.flow->Tick(input);
            }
            previousButtons = pad.buttons;
        }
        if (batch.ticks != 0) {
            if (sceneReady) {
                simulation.flow->Publish();
            }
            platform::KeepScreenAwake();
        }
        // D-108 profile switch of the debug scene (M3 step 3.4): the clocks are set here, on the thread that owns
        // platform.log, as at resume; the render thread follows by itself once ClocksApplied is called. The 100 ms
        // readback waits must not count as late ticks, so the tick clock starts again afterwards.
        platform::ClockProfile requested;
        if (sceneReady && simulation.scene->TakeClockRequest(requested)) {
            clocks.Cancel(); // the new profile replaces a resume's that is still being read back
            if (voicesHeld && simulation.audio != nullptr) {
                simulation.audio->SetSystemPaused(false);
            }
            voicesHeld = false;
            const bool verified = platform::ApplyClockProfileWithRetry(requested, "profile-switch", log);
            simulation.profile.store(requested);
            { // M6 step 6.2: the debug scene's profile switch is the Mode setting: kept in the save data (written off this thread)
                core::SaveSettings settings = core::Save().Settings();
                settings.powerMode = platform::PowerModeForClockProfile(requested);
                core::Save().SetSettings(settings);
                core::Save().Commit();
            }
            simulation.scene->ClocksApplied(requested, verified);
            timer.Reset(platform::MonotonicMicros());
        }
        stats.ticks += batch.ticks;
        stats.lateTicks += batch.lateTicks;
        stats.droppedTicks += batch.droppedTicks;
        if (batch.ticks != 0) {
            simulation.report.Ticked(platform::MonotonicMicros());
        }

        if (firstTickAfterResume && batch.ticks != 0) {
            log.Write("first batch after resume ticks=%u late_ticks=%u\n", batch.ticks, batch.lateTicks);
            WriteStats(log, "first-after-resume", now, stats);
            firstTickAfterResume = false;
        }
        if (now >= nextSampleUs) {
            WriteStats(log, "sample", now, stats);
            nextSampleUs = now + kLogIntervalUs;
        }

        const auto nextTickUs = now + timer.MicrosUntilNextTick();
        const auto afterWorkUs = platform::MonotonicMicros();
        if (afterWorkUs < nextTickUs) {
            platform::WaitForEvents(static_cast<std::uint32_t>(nextTickUs - afterWorkUs));
        }
    }
}

// M6 step 6.6 (D-154): what the boot sequence's hooks and the loaders' progress hooks need from this file.
struct BootContext {
    Simulation *simulation = nullptr;
    platform::SaveData *save = nullptr;
    platform::Log *log = nullptr;
    app::BootSequence *sequence = nullptr;
    platform::EnterButton enter = platform::EnterButton::Cross;
    bool primed = false;
    bool enterWasHeld = false;
};

// The enter button as an edge (Cross or Circle by the system's setting): true once per press. A button that is already held when the
// first call is made is not a press.
bool BootEnterPressed(void *user) {
    auto &ctx = *static_cast<BootContext *>(user);
    const platform::PadState pad = platform::ReadPad();
    const std::uint32_t bit = ctx.enter == platform::EnterButton::Circle ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS;
    const bool held = (pad.buttons & bit) != 0;
    const bool pressed = ctx.primed && held && !ctx.enterWasHeld;
    ctx.enterWasHeld = held;
    ctx.primed = true;
    return pressed;
}
bool BootAppPaused(void *user) {
    return static_cast<BootContext *>(user)->simulation->activity.load() == Activity::Paused;
}
bool BootQuitRequested(void *user) {
    return static_cast<BootContext *>(user)->simulation->activity.load() == Activity::Quit;
}
[[noreturn]] void BootQuit(void *user) {
    auto &ctx = *static_cast<BootContext *>(user);
    ctx.log->Write("BOOT: the system asked the app to quit during the boot\n");
    ctx.log->Sync();
    ctx.simulation->log.Sync();
    core::Save().Commit();
    ctx.save->Flush();
    platform::ExitApp();
}
// M7 step 7.4 (D-156): the menu set's load (ResourceSet::LoadMenu) calls this between two slices of uploads; the loader thread has done the
// reading meanwhile. The bar follows the bytes made (the first 90 %, the host's set-up is the rest).
void BootLoadFrame(void *user, float fraction) {
    auto &ctx = *static_cast<BootContext *>(user);
    ctx.sequence->SetProgress(0.9f * fraction);
    ctx.sequence->Frame();
}

[[noreturn]] void FatalBootFailure(app::BootFailure failure, const char *detail, platform::Log &log) {
    app::ShowBootFailure(failure, detail, log);
    log.Write("BOOT: the game stops: a prerequisite is missing (see the lines above)\n");
    log.Sync(); // in the file before the process ends
    core::Save().Commit();
    platform::ExitApp();
}

} // namespace

int main() {
    platform::Log bootLog("boot.log");
    platform::Log platformLog("platform.log", platform::Log::Mode::AppendRotating);
    bootLog.Write("BOOT: main() entered %" PRIu64 " ms after the process was created\n", platform::ProcessMicros() / 1000);
    bootLog.Flush();

    const int renderAffinity = sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    if (renderAffinity < 0) {
        bootLog.Write("Could not pin the renderer to core 0: %d\n", renderAffinity);
        bootLog.Flush();
    }

    // --- 1. THE FIRST FRAME (M6 step 6.6, D-154): vitaGL, the baked programs, one picture. Nothing heavy comes before it. The system showed
    // sce_sys/pic0.png until now; the logo drawn here is the same picture. A missing program or picture is a failed prerequisite: a
    // system dialog and a clean exit (boot_checks.h), never a black screen.
    const char *error = boot_renderer::Init(&bootLog);
    if (error != nullptr) {
        bootLog.Write("%s\n", error);
        bootLog.Flush();
        FatalBootFailure(app::BootFailure::Shaders, error, bootLog);
    }
    bootLog.Write("BOOT: vitaGL ready at %" PRIu64 " ms\n", platform::ProcessMicros() / 1000);
    render::memory_monitor::Init(bootLog); // M7 step 7.3 (D-157): the MEM: lines, the low-water marks and the spill check (plan 11, 23)
    if (!shader_registry::Load(bootLog)) {
        FatalBootFailure(app::BootFailure::Shaders, "boot.log, line SHADERS", bootLog);
    }
    bootLog.Write("BOOT: shader programs loaded at %" PRIu64 " ms\n", platform::ProcessMicros() / 1000);
    if (!boot_screens::Init(bootLog)) {
        FatalBootFailure(app::BootFailure::GameData, "boot.log, line BOOT: FAIL", bootLog);
    }
    bootLog.Write("BOOT: boot pictures loaded at %" PRIu64 " ms\n", platform::ProcessMicros() / 1000);
    boot_screens::PresentLogo();
    bootLog.Write("BOOT: first frame submitted at %" PRIu64 " ms after the process was created (target: under 1000 ms)\n",
                  platform::ProcessMicros() / 1000);
    bootLog.Flush();
    // D-187: from the first picture on no thread that draws or simulates waits for the card on a log line. Up to here a
    // line is in its file when Flush returns, so a crash of the graphics start-up keeps all of them.
    bootLog.Defer();
    platformLog.Defer();

    // --- 2. the save and the clocks (M6 step 6.2): the Mode setting chooses the clock profile, so the save is read first. A damaged save is
    // told to the player after the checks below.
    platform::SaveData saveData;
    const core::LoadResult saveLoad = saveData.Load();
    bootLog.Write("SAVE: load outcome=%s slot=%d seq=%u (details: save.log)\n",
                  saveLoad.outcome == core::LoadOutcome::Loaded
                      ? "loaded"
                      : (saveLoad.outcome == core::LoadOutcome::FirstLaunch ? "first-launch" : "damaged"),
                  saveLoad.slot, static_cast<unsigned>(saveLoad.sequence));
    bootLog.Flush();
    const auto profile = platform::ClockProfileForPowerMode(core::Save().Settings().powerMode, platformLog);
    platform::ApplyClockProfileWithRetry(profile, "startup", platformLog);
    bootLog.Write("BOOT: save and clocks done at %" PRIu64 " ms\n", platform::ProcessMicros() / 1000);

    // --- 3. the prerequisite checks (boot_checks.h): game data, the data folder; the shaders were checked above
    const bool systemRussian = platform::SystemLanguageIsRussian();
    const bool russian = app::LanguageIsRussian(core::Save().Settings().language, systemRussian);
    const app::BootCheckResult checks = app::RunBootChecks(bootLog);
    if (checks.failure != app::BootFailure::None) {
        FatalBootFailure(checks.failure, checks.detail, bootLog);
    }
    if (saveLoad.outcome == core::LoadOutcome::Damaged) { // the one notice that does not stop the boot (D-149)
        game::ShowDamagedSaveNotice(bootLog);
    }
    bootLog.Write("BOOT: checks done at %" PRIu64 " ms; language %s (setting %u, system %s)\n", platform::ProcessMicros() / 1000,
                  russian ? "ru" : "en", static_cast<unsigned>(core::Save().Settings().language),
                  systemRussian ? "ru" : "not ru");

    // M4 step 4.3: SoLoud and the audio control thread (core 2). A failure is logged and the game boots without sound. The saved volumes
    // are in force from here on, so the intro video already follows them (Master, and Effects for the video).
    std::unique_ptr<audio::Engine> audioEngine(new audio::Engine);
    const bool audioStarted = audioEngine->Start(bootLog);
    if (audioStarted) {
        const core::SaveSettings &volumes = core::Save().Settings();
        audioEngine->SetMasterVolume(static_cast<float>(volumes.volMaster) / 100.0f);
        audioEngine->SetGroupVolume(audio::SoundGroup::Music, static_cast<float>(volumes.volMusic) / 100.0f);
        audioEngine->SetGroupVolume(audio::SoundGroup::Effects, static_cast<float>(volumes.volEffects) / 100.0f);
        // M7 (D-159): the music of the main menu and the ending-2 credits, streamed from menu.pak (not read into RAM; the track starts
        // where its music begins, assets/music/README.md); the app flow says when it plays, the engine loops it with a crossfade. A
        // failure is logged ("AUDIO: FAIL music stream ...") and the menus stay silent.
        audioEngine->LoadMenuMusic("app0:assets/menu.pak", 0, "music/menu_endless_staircase.ogg.stream", bootLog);
    }

    Simulation simulation{profile, true, platformLog};
    simulation.audio = audioStarted ? audioEngine.get() : nullptr;
    simulation.report.Init(platformLog, simulation.audio);
    Simulation *arg = &simulation;
    // Same thread priority and stack size as the VitaSDK power sample, on user core 1. It starts before the
    // loading below so that the app keeps answering the system (pause, resume, quit) while files are read.
    const SceUID thread = sceKernelCreateThread("game_simulation", RunSimulation, 0x10000100, 0x10000, 0,
                                                SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    const int started = thread < 0 ? thread : sceKernelStartThread(thread, sizeof(arg), &arg);
    if (started < 0) {
        if (thread >= 0) {
            sceKernelDeleteThread(thread);
        }
        bootLog.Write("Could not start the simulation thread: %d\n", started);
        bootLog.Flush();
        for (;;) {
            boot_renderer::PresentFailure();
        }
    }

    // M3 step 3.5: the system's enter button (Cross or Circle) names the button in the Vita prompts (D-105, D-123).
    const platform::EnterButtonResult enter = platform::ReadEnterButton();
    bootLog.Write("SYSTEM: enter button %s (%s, status %d)\n", platform::EnterButtonName(enter.button),
                  enter.fromSystem ? "read from the system" : "default: the query failed", enter.status);
    bootLog.Flush();

    // --- 4. THE BOOT SEQUENCE (app/boot_sequence.h): splash 1 (the video), splash 2 (the credits card) and, only if the loading outlasts
    // them, the loading screen; the packs load meanwhile and the read pump presents the frames.
    // M6 step 6.6 (D-154, plan 14 "fast menu, full preload on Play"): the boot loads the MENU set only (menu.pak: the menu fonts, the credits
    // card's emblem). The game set (game.pak, the language pack, the sounds, the host's game part) loads at the first Play behind the
    // loading screen (app/game_set.h) and then stays resident.
    render::ResourceSet menuResources; // menu.pak
    render::ResourceSet gameResources; // game.pak + the language pack, empty until the first Play
    debug::RenderTest test;
    test.SetAudio(audioStarted ? audioEngine.get() : nullptr);
    app::AppFlow flow(test); // M6 step 6.1: the app's states and the menu; Init below, after the host's renderer
    flow.SetAudio(audioStarted ? audioEngine.get() : nullptr); // M6 step 6.5: the Master / Music / Effects rows
    app::GameSet gameSet;
    flow.SetGameSet(&gameSet);
    const render::Language language = russian ? render::Language::Russian : render::Language::English;

    BootContext context;
    context.simulation = &simulation;
    context.save = &saveData;
    context.log = &bootLog;
    context.enter = enter.button;
    app::BootHooks hooks;
    hooks.enterPressed = &BootEnterPressed;
    hooks.appPaused = &BootAppPaused;
    hooks.quitRequested = &BootQuitRequested;
    hooks.quit = &BootQuit;
    hooks.user = &context;
    app::BootSequence sequence(bootLog, audioStarted ? audioEngine.get() : nullptr, hooks);
    context.sequence = &sequence;

    // The loading screen's pictures (scp.jpg, its label and the bar) stay resident: the first Play draws them (game_set.h).
    if (loading_screen::Init(language, bootLog)) {
        bootLog.Write("BOOT: loading screen ready\n");
    }
    sequence.Start(russian);

    const std::uint64_t loadStartUs = platform::ProcessMicros();
    render::LoadHooks menuHooks; // the loader thread reads menu.pak; this thread makes the GPU objects and presents the splash's frames
    menuHooks.frame = &BootLoadFrame;
    menuHooks.paused = &BootAppPaused;
    menuHooks.user = &context;
    const bool loaded = painter::Ready() && menuResources.LoadMenu(bootLog, menuHooks);
    bootLog.Write("BOOT: menu set loaded at %" PRIu64 " ms (%" PRIu64 " ms of loading)\n", platform::ProcessMicros() / 1000,
                  (platform::ProcessMicros() - loadStartUs) / 1000);
    if (!loaded) {
        FatalBootFailure(app::BootFailure::GameData, "boot.log, line RESOURCES: FAIL", bootLog);
    }
    sequence.SetProgress(0.9f);
    // A frame between the steps: without them the splash stood still for all of them together (OPEN_ITEMS A10).
    sequence.Frame();
    const std::uint64_t hostStartUs = platform::MonotonicMicros();
    bool sceneOk = test.InitRenderer(bootLog, profile);
    const std::uint64_t rendererDoneUs = platform::MonotonicMicros();
    sequence.Note("the scene renderer's start");
    sequence.Frame();
    const std::uint64_t flowStartUs = platform::MonotonicMicros();
    sceneOk = sceneOk && flow.Init(menuResources, enter.button, bootLog);
    bootLog.Write("BOOT: the renderer and the app flow initialised in %" PRIu64 " ms (renderer %" PRIu64 " ms, app flow %" PRIu64 " ms)\n",
                  (rendererDoneUs - hostStartUs + platform::MonotonicMicros() - flowStartUs) / 1000, (rendererDoneUs - hostStartUs) / 1000,
                  (platform::MonotonicMicros() - flowStartUs) / 1000);
    sequence.Note("the app flow's start");
    bootLog.Flush();
    if (!sceneOk) {
        FatalBootFailure(app::BootFailure::GameData, "boot.log, line RENDER_TEST or APP: FAIL", bootLog);
    }
    {
        app::GameSet::Dependencies deps;
        deps.resources = &gameResources;
        deps.audio = audioStarted ? audioEngine.get() : nullptr;
        deps.host = &test;
        deps.log = &bootLog;
        deps.enter = enter.button;
        deps.profile = profile;
        deps.appPaused = &BootAppPaused;
        deps.user = &context;
        gameSet.Init(deps);
    }
    sequence.Frame();
    sequence.Note("the splashes");
    sequence.LoadingDone();
    sequence.Finish(); // the splashes run out (or were skipped); the video is released
    boot_screens::Shutdown();
    {
        const platform::FreeMemory free = platform::QueryFreeMemory();
        bootLog.Write("BOOT: the main menu is next, at %" PRIu64 " ms after the process was created (the loading screen was up %u ms after the "
                      "splashes: 0 means the menu set was ready before they ended; plan 14 goal: under 3000); free memory now: user %u MiB, "
                      "cdram %u MiB, phycont %u MiB\n",
                      platform::ProcessMicros() / 1000, sequence.LoadingScreenMs(), static_cast<unsigned>(free.user >> 20), static_cast<unsigned>(free.cdram >> 20),
                      static_cast<unsigned>(free.phycont >> 20));
        bootLog.Flush();
    }
    render::memory_monitor::Point("after boot: splashes done, menu set loaded, the main menu is next");
    simulation.enterButton = enter.button;
    simulation.scene = &test;
    simulation.flow = &flow;
    simulation.sceneReady.store(true, std::memory_order_release);

    bool firstFrame = true;
    for (;;) {
        switch (simulation.activity.load()) {
        case Activity::Paused:
            simulation.report.NotDrawing();
            sceKernelDelayThread(kIdlePollUs);
            break;
        case Activity::Failed:
            boot_renderer::PresentFailure();
            break;
        case Activity::Active: {
            simulation.report.Frame(platform::MonotonicMicros());
            test.Frame();
            if (firstFrame) {
                bootLog.Write("RENDER_TEST: first frame submitted.\n");
                bootLog.Write("BOOT: first frame of the app flow (the main menu) submitted at %" PRIu64 " ms after the process was created\n",
                              platform::ProcessMicros() / 1000);
                bootLog.Flush();
                render::memory_monitor::Point("main menu: first frame");
                firstFrame = false;
            }
            break;
        }
        case Activity::Quit:
            render::memory_monitor::Summary("quit");
            if (audioStarted) { // D-176
                char line[400];
                audioEngine->DescribeGameStreams(line, sizeof line, "quit");
                bootLog.Write("%s\n", line);
                bootLog.Flush();
            }
            sceKernelWaitThreadEnd(thread, nullptr, nullptr);
            sceKernelDeleteThread(thread);
            core::Save().Commit(); // M6 step 6.2: whatever changed since the last commit moment is written now
            saveData.Flush();
            return 0;
        }
    }
}
