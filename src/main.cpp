#include "core/fixed_tick.h"
#include "debug/read_compare.h"
#include "debug/resource_screen.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/painter.h"
#include "engine/render/resource_set.h"
#include "engine/render/shader_registry.h"
#include "platform/clock_profile.h"
#include "platform/log.h"
#include "platform/runtime.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>

#include <atomic>
#include <cinttypes>
#include <cstdint>

namespace {

enum class Activity { Paused, Active, Failed, Quit };
constexpr std::uint32_t kIdlePollUs = 10000;
constexpr std::uint64_t kLogIntervalUs = 5000000;

struct Simulation {
    const platform::ClockProfile profile;
    const bool rendererReady;
    platform::Log &log;
    std::atomic<Activity> activity{Activity::Paused};
    // M3 step 3.2 debug screens: the tick counter drives the slow rotation; `pressed` collects the buttons that
    // went down since the render thread last looked (rising edges, so a short press is not missed).
    std::atomic<std::uint64_t> tickCount{0};
    std::atomic<std::uint32_t> pressed{0};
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

void ApplyClockProfileWithRetry(platform::ClockProfile profile, const char *event, platform::Log &log) {
    constexpr unsigned kMaxAttempts = 4; // Initial application plus up to three retries.
    for (unsigned attempt = 1; attempt <= kMaxAttempts; ++attempt) {
        if (platform::ApplyClockProfile(profile, event, attempt, log)) {
            return;
        }
    }
    log.Write("clock verification exhausted event=%s attempts=%u verified=no; continuing.\n", event, kMaxAttempts);
    log.Flush();
}

int RunSimulation(SceSize, void *args) {
    auto &simulation = **static_cast<Simulation **>(args);
    auto &log = simulation.log;
    platform::Lifecycle lifecycle;
    const int padStatus = platform::InitPad();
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
                ApplyClockProfileWithRetry(simulation.profile, "resume", log);
                WriteStats(log, "resume", platform::MonotonicMicros(), stats);
                firstTickAfterResume = true;
            }
            const auto now = platform::MonotonicMicros();
            timer.Reset(now);
            nextSampleUs = now + kLogIntervalUs;
            simulation.activity.store(simulation.rendererReady ? Activity::Active : Activity::Failed);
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
        for (unsigned i = 0; i < batch.ticks; ++i) {
            const std::uint32_t buttons = platform::ReadPad().buttons;
            simulation.pressed.fetch_or(buttons & ~previousButtons, std::memory_order_relaxed);
            previousButtons = buttons;
        }
        if (batch.ticks != 0) {
            simulation.tickCount.fetch_add(batch.ticks, std::memory_order_relaxed);
            platform::KeepScreenAwake();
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

// Presents a loading frame between uploads (render/resource_set.h, debug/read_compare.h). While the system has
// the app paused it waits instead of swapping.
struct LoadingProgress {
    Simulation *simulation;
};

void LoadingFrame(void *user, float fraction) {
    auto &simulation = *static_cast<LoadingProgress *>(user)->simulation;
    while (simulation.activity.load() == Activity::Paused) {
        sceKernelDelayThread(kIdlePollUs);
    }
    boot_renderer::PresentProgress(fraction);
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
    const auto profile = platform::LoadAndLogClockProfile(platformLog);
    ApplyClockProfileWithRetry(profile, "startup", platformLog);

    const char *error = boot_renderer::Init();
    if (error != nullptr) {
        bootLog.Write("%s\n", error);
        bootLog.Flush();
    }

    // M3 step 3.1: load and check the baked game shaders. The result is only logged: a failure never stops the
    // boot, so the game still runs and the owner can read the log.
    const bool shadersOk = error == nullptr && shader_registry::Load(bootLog);

    Simulation simulation{profile, error == nullptr, platformLog};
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

    // --- M3 step 3.2 debug: read speed comparison, then the whole English game set into GPU memory ---------------
    render::ResourceSet resources;
    debug::ResourceScreen screen;
    bool screenReady = false;
    if (error == nullptr) {
        LoadingProgress progress{&simulation};
        debug::RunReadComparison(bootLog, LoadingFrame, &progress);
        screenReady = shadersOk && painter::Ready() &&
                      resources.Load(render::Language::English, bootLog, LoadingFrame, &progress);
        if (screenReady) {
            screen.Init(resources, bootLog);
        } else {
            bootLog.Write(
                "RESOURCES: the test screens are not shown (shaders ok=%d, painter ready=%d, load ok=%d); the "
                "game keeps running on a red screen.\n",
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
            if (!screenReady) {
                boot_renderer::PresentFailure();
                break;
            }
            const std::uint32_t pressed = simulation.pressed.exchange(0, std::memory_order_relaxed);
            debug::ScreenInput input;
            input.cross = (pressed & SCE_CTRL_CROSS) != 0;
            input.circle = (pressed & SCE_CTRL_CIRCLE) != 0;
            input.triangle = (pressed & SCE_CTRL_TRIANGLE) != 0;
            input.square = (pressed & SCE_CTRL_SQUARE) != 0;
            input.left = (pressed & SCE_CTRL_LTRIGGER) != 0;
            input.right = (pressed & SCE_CTRL_RTRIGGER) != 0;
            screen.Frame(input, simulation.tickCount.load(std::memory_order_relaxed));
            if (firstFrame) {
                bootLog.Write("Resource screen: first frame submitted.\n");
                bootLog.Flush();
                firstFrame = false;
            }
            break;
        }
        case Activity::Quit:
            sceKernelWaitThreadEnd(thread, nullptr, nullptr);
            sceKernelDeleteThread(thread);
            return 0;
        }
    }
}
