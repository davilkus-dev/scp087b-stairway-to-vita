#include "app/app_flow.h"
#include "core/fixed_tick.h"
#include "core/save_data.h"
#include "debug/render_test.h"
#include "engine/assets/pack.h"
#include "engine/audio/audio.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/loading_screen.h"
#include "engine/render/painter.h"
#include "engine/render/resource_set.h"
#include "engine/render/shader_registry.h"
#include "game/game_input.h"
#include "game/save_notice.h"
#include "platform/clock_profile.h"
#include "platform/log.h"
#include "platform/runtime.h"
#include "platform/save_data.h"
#include "platform/stick.h"
#include "platform/system_settings.h"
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

// Presents a loading frame between uploads (render/resource_set.h). While the system has
// the app paused it waits instead of swapping.
struct LoadingProgress {
    Simulation *simulation;
};

void LoadingFrame(void *user, float fraction) {
    auto &simulation = *static_cast<LoadingProgress *>(user)->simulation;
    while (simulation.activity.load() == Activity::Paused) {
        sceKernelDelayThread(kIdlePollUs);
    }
    if (loading_screen::Active()) {
        loading_screen::Present(fraction); // scp.jpg and the thin bar (M3 step 3.5)
    } else {
        boot_renderer::PresentProgress(fraction);
    }
}

} // namespace

int main() {
    platform::Log bootLog("boot.log");
    platform::Log platformLog("platform.log", platform::Log::Mode::AppendRotating);
    bootLog.Write("Game boot: initialising vitaGL.\n");
    bootLog.Flush();

    const int renderAffinity = sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    if (renderAffinity < 0) {
        bootLog.Write("Could not pin the renderer to core 0: %d\n", renderAffinity);
        bootLog.Flush();
    }
    // --- M6 step 6.2 (save data): settings and progress are loaded before the first clock change, because the Mode
    // setting chooses the clock profile (it replaces the M1 clock-profile test file). A damaged save is told to the player once,
    // right after the renderer starts (below).
    platform::SaveData saveData;
    const core::LoadResult saveLoad = saveData.Load();
    bootLog.Write("SAVE: load outcome=%s slot=%d seq=%u (details: save.log)\n",
                  saveLoad.outcome == core::LoadOutcome::Loaded
                      ? "loaded"
                      : (saveLoad.outcome == core::LoadOutcome::FirstLaunch ? "first-launch" : "damaged"),
                  saveLoad.slot, static_cast<unsigned>(saveLoad.sequence));
    bootLog.Flush();
    const auto profile = platform::ClockProfileForPowerMode(core::Save().Settings().powerMode, platformLog);
    // --- end of the save data block
    platform::ApplyClockProfileWithRetry(profile, "startup", platformLog);

    const char *error = boot_renderer::Init();
    if (error != nullptr) {
        bootLog.Write("%s\n", error);
        bootLog.Flush();
    }

    // M6 step 6.2: the damaged-save notice (no valid slot): one system dialog, then the boot goes on with the defaults.
    if (error == nullptr && saveLoad.outcome == core::LoadOutcome::Damaged) {
        game::ShowDamagedSaveNotice(bootLog);
    }

    // M3 step 3.1: load and check the baked game shaders. The result is only logged: a failure never stops the
    // boot, so the game still runs and the owner can read the log.
    const bool shadersOk = error == nullptr && shader_registry::Load(bootLog);

    // M4 step 4.3: SoLoud and the audio control thread (core 2). A failure is logged and the game boots without sound;
    // the sound page then says why.
    std::unique_ptr<audio::Engine> audioEngine(new audio::Engine);
    const bool audioStarted = audioEngine->Start(bootLog);

    Simulation simulation{profile, error == nullptr, platformLog};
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

    // --- M3 step 3.3 debug: load the whole English game set into GPU memory, then build the test scene ---------------
    render::ResourceSet resources;
    debug::RenderTest test;
    test.SetAudio(audioStarted ? audioEngine.get() : nullptr);
    app::AppFlow flow(test); // M6 step 6.1: the app's states and the menu; Init below, after the host's
    flow.SetAudio(audioStarted ? audioEngine.get() : nullptr); // M6 step 6.5: the Master / Music / Effects rows
    bool sceneOk = false;
    if (error == nullptr) {
        LoadingProgress progress{&simulation};
        if (shadersOk && loading_screen::Init(render::Language::English, bootLog)) {
            loading_screen::Present(0.0f); // game.bb:379-387: scp.jpg first, then the loading
        }
        const bool loaded = shadersOk && painter::Ready() &&
                            resources.Load(render::Language::English, bootLog, LoadingFrame, &progress);
        // M4 step 4.3: every sound of the English game set (menu, game and en packs) into RAM, as the original loads
        // them before the first frame (game.bb:525-611); the loading screen stays up. A failure is logged only.
        if (loaded && audioStarted) {
            assets::Pack soundPacks[3];
            const char *const soundPackFiles[3] = {"app0:assets/menu.pak", "app0:assets/game.pak",
                                                   "app0:assets/en.pak"};
            assets::Pack *soundPackList[3] = {&soundPacks[0], &soundPacks[1], &soundPacks[2]};
            bool opened = true;
            for (unsigned i = 0; i < 3 && opened; ++i) {
                const assets::Status status = soundPacks[i].Open(soundPackFiles[i], i); // pack ids 0 menu, 1 game, 2 en
                if (status != assets::Status::Ok) {
                    bootLog.Write("AUDIO: FAIL %s: %s\n", soundPackFiles[i], assets::StatusText(status));
                    bootLog.Flush();
                    opened = false;
                }
            }
            if (opened) {
                audioEngine->LoadSounds(soundPackList, 3, bootLog, LoadingFrame, &progress);
            }
        }
        loading_screen::Shutdown(); // game.bb:387 FreeImage
        sceneOk = loaded && test.Init(resources, bootLog, profile, enter.button) &&
                  flow.Init(resources, enter.button, bootLog);
        if (sceneOk) {
            simulation.enterButton = enter.button;
            simulation.scene = &test;
            simulation.flow = &flow;
            simulation.sceneReady.store(true, std::memory_order_release);
        } else {
            bootLog.Write(
                "RENDER_TEST: the test scene is not shown (shaders ok=%d, painter ready=%d, load ok=%d); the game "
                "keeps running on a red screen.\n",
                shadersOk ? 1 : 0, painter::Ready() ? 1 : 0, resources.Loaded() ? 1 : 0);
            bootLog.Flush();
        }
    }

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
            if (!sceneOk) {
                boot_renderer::PresentFailure();
                break;
            }
            test.Frame();
            if (firstFrame) {
                bootLog.Write("RENDER_TEST: first frame submitted.\n");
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
