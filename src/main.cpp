#include "app/app_flow.h"
#include "app/boot_checks.h"
#include "app/boot_sequence.h"
#include "app/language.h"
#include "app/language_switch.h"
#include "core/fixed_tick.h"
#include "core/save_data.h"
#include "debug/render_test.h"
#include "engine/assets/pack.h"
#include "engine/audio/audio.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/boot_screens.h"
#include "engine/render/loading_screen.h"
#include "engine/render/painter.h"
#include "engine/render/resource_set.h"
#include "engine/render/shader_registry.h"
#include "game/game_input.h"
#include "game/save_notice.h"
#include "platform/clock_profile.h"
#include "platform/file_reader.h"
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
    for (;;) {
        const auto app = lifecycle.Poll();
        if (app.quit) {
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
            if (!reapplyClocks) {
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
                simulation.activity.store(Activity::Paused);
                if (simulation.audio != nullptr) {
                    // After sleep the process is frozen before it can poll (M1), so the first thing it sees is the
                    // resume: hold the voices silent while the clocks are applied again.
                    simulation.audio->SetSystemPaused(true);
                }
                platform::ApplyClockProfileWithRetry(simulation.profile.load(), "resume", log);
                WriteStats(log, "resume", platform::MonotonicMicros(), stats);
                firstTickAfterResume = true;
                if (simulation.sceneReady.load(std::memory_order_acquire)) {
                    simulation.flow->OnResume();
                }
            }
            const auto now = platform::MonotonicMicros();
            timer.Reset(now);
            nextSampleUs = now + kLogIntervalUs;
            simulation.activity.store(simulation.rendererReady ? Activity::Active : Activity::Failed);
            if (simulation.audio != nullptr) {
                simulation.audio->SetSystemPaused(false); // the voices go on where they were
            }
            paused = false;
            reapplyClocks = false;
            // Poll again before ticking: a system transition can occur during clock readback.
            continue;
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
    ctx.log->Flush();
    core::Save().Commit();
    ctx.save->Flush();
    platform::ExitApp();
}
void BootPump(void *user) { // platform::SetReadPump: a frame of the boot between two kernel requests of a read
    static_cast<BootContext *>(user)->sequence->Frame();
}

// The loading bar (M6 step 6.6): graphics (main thread) and sounds (worker thread) load AT THE SAME TIME, so the bar is the weighted
// sum of the two fractions. Only the main thread presents frames.
struct LoadBar {
    BootContext *context = nullptr;
    float graphicsShare = 0.5f;
    float graphicsFraction = 0.0f;           // main thread
    std::atomic<float> soundFraction{0.0f};  // worker thread
    void Update() {
        const float f = graphicsShare * graphicsFraction + (1.0f - graphicsShare) * soundFraction.load(std::memory_order_relaxed);
        context->sequence->SetProgress(0.97f * f);
    }
};
void GraphicsHook(void *user, float fraction) { // main thread: the resource set's progress hook
    auto &bar = *static_cast<LoadBar *>(user);
    bar.graphicsFraction = fraction;
    bar.Update();
    bar.context->sequence->Frame();
}
void SoundHook(void *user, float fraction) { // the sound worker: a number only (it must never touch vitaGL)
    static_cast<LoadBar *>(user)->soundFraction.store(fraction, std::memory_order_relaxed);
}

// The sounds of the game set load on a worker thread on core 2 (D-116: cores 1 and 2 are free while booting) beside the graphics on the main
// thread: the two read different files, so the SD card's time is shared and the decode and upload work of the one overlaps the reads of
// the other (estimated saving 2-3 s of the 7.5 s measured on 2026-12-07 when they ran one after the other).
struct SoundJob {
    audio::Engine *engine = nullptr;
    platform::Log *log = nullptr;
    bool russian = false;
    LoadBar *bar = nullptr;
    std::atomic<bool> done{false};
    bool ok = false;
    platform::Thread thread;
};
void SoundMain(void *user) {
    auto &job = *static_cast<SoundJob *>(user);
    assets::Pack soundPacks[3];
    const char *const soundPackFiles[3] = {"app0:assets/menu.pak", "app0:assets/game.pak",
                                           job.russian ? "app0:assets/ru.pak" : "app0:assets/en.pak"};
    const std::uint32_t soundPackIds[3] = {0, 1, job.russian ? 3u : 2u};
    assets::Pack *soundPackList[3] = {&soundPacks[0], &soundPacks[1], &soundPacks[2]};
    bool opened = true;
    for (unsigned i = 0; i < 3 && opened; ++i) {
        const assets::Status status = soundPacks[i].Open(soundPackFiles[i], soundPackIds[i]);
        if (status != assets::Status::Ok) {
            job.log->Write("AUDIO: FAIL %s: %s\n", soundPackFiles[i], assets::StatusText(status));
            job.log->Flush();
            opened = false;
        }
    }
    if (opened) {
        job.ok = job.engine->LoadSounds(soundPackList, 3, *job.log, SoundHook, job.bar);
    }
    job.done.store(true, std::memory_order_release);
}

[[noreturn]] void FatalBootFailure(app::BootFailure failure, const char *detail, platform::Log &log) {
    app::ShowBootFailure(failure, detail, log);
    log.Write("BOOT: the game stops: a prerequisite is missing (see the lines above)\n");
    log.Flush();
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
    if (!shader_registry::Load(bootLog)) {
        FatalBootFailure(app::BootFailure::Shaders, "boot.log, line SHADERS", bootLog);
    }
    if (!boot_screens::Init(bootLog)) {
        FatalBootFailure(app::BootFailure::GameData, "boot.log, line BOOT: FAIL", bootLog);
    }
    boot_screens::PresentLogo();
    bootLog.Write("BOOT: first frame submitted at %" PRIu64 " ms after the process was created (target: under 1000 ms)\n",
                  platform::ProcessMicros() / 1000);
    bootLog.Flush();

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
    const app::BootCheckResult checks = app::RunBootChecks(russian, bootLog);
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
    }

    Simulation simulation{profile, true, platformLog};
    simulation.audio = audioStarted ? audioEngine.get() : nullptr;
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
    render::ResourceSet resources;
    debug::RenderTest test;
    test.SetAudio(audioStarted ? audioEngine.get() : nullptr);
    app::AppFlow flow(test); // M6 step 6.1: the app's states and the menu; Init below, after the host's
    flow.SetAudio(audioStarted ? audioEngine.get() : nullptr); // M6 step 6.5: the Master / Music / Effects rows
    app::LanguageSwitch languageSwitch; // M6 step 6.6: the other language's assets at the next Play
    flow.SetLanguageSwitch(&languageSwitch);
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

    bool sceneOk = false;
    if (loading_screen::Init(language, bootLog)) { // scp.jpg, its label and the bar: shown only if the loading outlasts the splashes
        bootLog.Write("BOOT: loading screen ready\n");
    }
    sequence.Start(russian);
    platform::SetReadPump(&BootPump, &context);

    const std::uint64_t totalBytes = checks.needs.graphicsBytes + checks.needs.soundBytes;
    LoadBar bar;
    bar.context = &context;
    bar.graphicsShare = totalBytes != 0 ? static_cast<float>(checks.needs.graphicsBytes) / static_cast<float>(totalBytes) : 0.5f;
    // M4 step 4.3: every sound of the game set (menu, game and the language pack) into RAM, as the original loads them before the first
    // frame (game.bb:525-611). A failure is logged only. Since M6 step 6.6 on a worker thread, beside the graphics.
    SoundJob soundJob;
    soundJob.engine = audioEngine.get();
    soundJob.log = &bootLog;
    soundJob.russian = russian;
    soundJob.bar = &bar;
    bool soundsStarted = false;
    if (audioStarted) {
        soundsStarted = soundJob.thread.Start("boot_sounds", 2, &SoundMain, &soundJob);
        if (!soundsStarted) {
            bootLog.Write("AUDIO: FAIL the sound loading thread did not start\n");
        }
    }
    const std::uint64_t loadStartUs = platform::ProcessMicros();
    const bool loaded = painter::Ready() && resources.Load(language, bootLog, GraphicsHook, &bar);
    bootLog.Write("BOOT: graphics loaded at %" PRIu64 " ms (%" PRIu64 " ms of loading)\n", platform::ProcessMicros() / 1000,
                  (platform::ProcessMicros() - loadStartUs) / 1000);
    if (!loaded) {
        FatalBootFailure(app::BootFailure::GameData, "boot.log, line RESOURCES: FAIL", bootLog);
    }
    if (soundsStarted) { // frames go on while the sounds finish
        while (!soundJob.done.load(std::memory_order_acquire)) {
            bar.Update();
            sequence.Frame();
            platform::SleepMicros(2000);
        }
        soundJob.thread.Join();
    }
    bootLog.Write("BOOT: sounds loaded at %" PRIu64 " ms (%s)\n", platform::ProcessMicros() / 1000,
                  soundsStarted ? (soundJob.ok ? "ok" : "FAILED, see the AUDIO lines") : "not loaded");
    sequence.SetProgress(0.97f);
    const std::uint64_t hostStartUs = platform::MonotonicMicros();
    sceneOk = test.Init(resources, bootLog, profile, enter.button) && flow.Init(resources, enter.button, bootLog);
    bootLog.Write("BOOT: the host and the app flow initialised in %" PRIu64 " ms (the frames between the reads of this step are the pump's)\n",
                  (platform::MonotonicMicros() - hostStartUs) / 1000);
    bootLog.Flush();
    if (!sceneOk) {
        FatalBootFailure(app::BootFailure::GameData, "boot.log, line RENDER_TEST or GAME: FAIL", bootLog);
    }
    languageSwitch.Init(&resources, audioStarted ? audioEngine.get() : nullptr, russian, &bootLog);
    sequence.LoadingDone();
    sequence.Finish(); // the splashes run out (or were skipped); the video is released
    platform::SetReadPump(nullptr, nullptr);
    loading_screen::Shutdown(); // game.bb:387 FreeImage
    boot_screens::Shutdown();
    {
        const platform::FreeMemory free = platform::QueryFreeMemory();
        bootLog.Write("BOOT: the main menu is next, at %" PRIu64 " ms after the process was created; free memory now: user %u MiB, cdram %u MiB, "
                      "phycont %u MiB\n",
                      platform::ProcessMicros() / 1000, static_cast<unsigned>(free.user >> 20), static_cast<unsigned>(free.cdram >> 20),
                      static_cast<unsigned>(free.phycont >> 20));
        bootLog.Flush();
    }
    simulation.enterButton = enter.button;
    simulation.scene = &test;
    simulation.flow = &flow;
    simulation.sceneReady.store(true, std::memory_order_release);

    bool firstFrame = true;
    for (;;) {
        switch (simulation.activity.load()) {
        case Activity::Paused:
            sceKernelDelayThread(kIdlePollUs);
            break;
        case Activity::Failed:
            boot_renderer::PresentFailure();
            break;
        case Activity::Active: {
            test.Frame();
            if (firstFrame) {
                bootLog.Write("RENDER_TEST: first frame submitted.\n");
                bootLog.Write("BOOT: first frame of the app flow (the main menu) submitted at %" PRIu64 " ms after the process was created\n",
                              platform::ProcessMicros() / 1000);
                bootLog.Flush();
                firstFrame = false;
            }
            break;
        }
        case Activity::Quit:
            sceKernelWaitThreadEnd(thread, nullptr, nullptr);
            sceKernelDeleteThread(thread);
            core::Save().Commit(); // M6 step 6.2: whatever changed since the last commit moment is written now
            saveData.Flush();
            return 0;
        }
    }
}
