#include "core/fixed_tick.h"
#include "engine/assets/pack.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/shader_registry.h"
#include "platform/clock_profile.h"
#include "platform/log.h"
#include "platform/runtime.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>

#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

namespace {

enum class Activity { Paused, Active, Failed, Quit };
constexpr std::uint32_t kIdlePollUs = 10000;
constexpr std::uint64_t kLogIntervalUs = 5000000;
constexpr int kOffsetLimit = 12000;

struct Simulation {
    const platform::ClockProfile profile;
    const bool rendererReady;
    platform::Log &log;
    std::atomic<Activity> activity{Activity::Paused};
    std::atomic<int> offset{0};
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

int MoveTriangle(int offset, const platform::PadState &pad) {
    if (pad.buttons & SCE_CTRL_SQUARE) {
        return 0;
    }
    const int stick = static_cast<int>(pad.lx) - 128;
    if (std::abs(stick) > 12) {
        return std::clamp(offset + stick, -kOffsetLimit, kOffsetLimit);
    }
    return offset;
}

// --- Asset boot check (M2 step 7) -----------------------------------------------------------
// Opens the four packs, checks every header and TOC, then reads a fixed sample of entries and
// compares each CRC-32 with the TOC. Everything goes to boot.log; a failure never stops the boot,
// so the owner can read the log. Temporary: the real loaders (M3 and later) replace it.

struct PackFile {
    const char *file;
    std::uint32_t id; // pack id in the header; also the index in kPackFiles
};
constexpr PackFile kPackFiles[] = {{"menu.pak", 0}, {"game.pak", 1}, {"en.pak", 2}, {"ru.pak", 3}};
constexpr unsigned kPackCount = sizeof(kPackFiles) / sizeof(kPackFiles[0]);

// Entries read by name besides the first and last entry of every pack. The names are the
// normalised paths in build/<preset>/assets/manifest.json (checked 2026-12-02).
struct NamedSample {
    unsigned pack;
    const char *path;
};
constexpr NamedSample kNamedSamples[] = {
    {0, "sfx/button.ogg.2d"}, {1, "gfx/pretext.ttf.f128"}, {1, "gfx/npc/mental.b3d.h"}};

// Largest sampled entry: sfx/radio/radiomusic.ogg.3d, the last entry of game.pak, 1,595,985
// bytes (the others: pretext.ttf.f128 1,399,605; en.pak last 647,496; ru.pak last 482,075;
// mental.b3d.h 230,272), rounded up to a multiple of 4 KiB. A static buffer: nothing is
// allocated for the check. If the pipeline output changes and a sample no longer fits, the
// check logs "buffer too small" and fails; raise this number then.
constexpr std::size_t kSampleBufferBytes = 1597440;
static_assert(kSampleBufferBytes % 4096 == 0 && kSampleBufferBytes >= 1595985, "see the comment above");
alignas(16) std::uint8_t g_sampleBuffer[kSampleBufferBytes];

struct AssetCheckResult {
    unsigned failures = 0;
    unsigned samples = 0;
    char firstFailure[96] = "";

    void Fail(const char *what) {
        if (failures++ == 0) {
            std::snprintf(firstFailure, sizeof(firstFailure), "%s", what);
        }
    }
};

void CheckSample(platform::Log &log, AssetCheckResult &result, assets::Pack &pack, const PackFile &file,
                 const char *how, std::uint32_t index) {
    const assets::Entry *entry = pack.At(index);
    if (entry == nullptr) {
        log.Write("ASSETS: sample %s [%s] entry %" PRIu32 " does not exist\n", file.file, how, index);
        log.Flush();
        result.Fail("sample entry does not exist");
        return;
    }
    const assets::Name name = pack.PathOf(*entry);
    const int nameLength = static_cast<int>(name.length);
    ++result.samples;
    const assets::Status status = pack.Read(index, g_sampleBuffer, sizeof(g_sampleBuffer));
    if (status != assets::Status::Ok) {
        log.Write("ASSETS: sample %s [%s] %.*s size=%" PRIu32 " read failed: %s\n", file.file, how, nameLength,
                  name.data, entry->dataSize, assets::StatusText(status));
        log.Flush();
        char what[96];
        std::snprintf(what, sizeof(what), "%s %.*s: %s", file.file, nameLength, name.data, assets::StatusText(status));
        result.Fail(what);
        return;
    }
    const std::uint32_t crc = assets::Crc32(g_sampleBuffer, entry->dataSize);
    const bool match = crc == entry->crc32;
    log.Write("ASSETS: sample %s [%s] %.*s type=%u size=%" PRIu32 " crc=0x%08" PRIx32 " toc=0x%08" PRIx32 " %s\n",
              file.file, how, nameLength, name.data, static_cast<unsigned>(entry->type), entry->dataSize, crc,
              entry->crc32, match ? "ok" : "MISMATCH");
    log.Flush();
    if (!match) {
        char what[96];
        std::snprintf(what, sizeof(what), "%s %.*s: CRC-32 differs from the TOC", file.file, nameLength, name.data);
        result.Fail(what);
    }
}

void RunAssetCheck(platform::Log &log) {
    const std::uint64_t startUs = platform::MonotonicMicros();
    AssetCheckResult result;
    assets::Pack packs[kPackCount];
    bool opened[kPackCount] = {};
    log.Write("ASSETS: checking app0:assets/*.pak, sample buffer %lu bytes\n",
              static_cast<unsigned long>(kSampleBufferBytes));
    for (unsigned i = 0; i < kPackCount; ++i) {
        char path[48];
        std::snprintf(path, sizeof(path), "app0:assets/%s", kPackFiles[i].file);
        const assets::Status status = packs[i].Open(path, kPackFiles[i].id);
        opened[i] = status == assets::Status::Ok;
        log.Write("ASSETS: pack %s entries=%" PRIu32 " size=%" PRIu32 " header+toc=%s\n", kPackFiles[i].file,
                  packs[i].EntryCount(), packs[i].FileSize(), opened[i] ? "ok" : assets::StatusText(status));
        log.Flush();
        if (!opened[i]) {
            char what[96];
            std::snprintf(what, sizeof(what), "%s: %s", kPackFiles[i].file, assets::StatusText(status));
            result.Fail(what);
        } else if (packs[i].EntryCount() == 0) {
            opened[i] = false;
            result.Fail("empty pack");
        }
    }
    for (unsigned i = 0; i < kPackCount; ++i) {
        if (!opened[i]) {
            continue;
        }
        const std::uint32_t count = packs[i].EntryCount();
        CheckSample(log, result, packs[i], kPackFiles[i], "first", 0);
        if (count > 1) {
            CheckSample(log, result, packs[i], kPackFiles[i], "last", count - 1);
        }
    }
    for (const NamedSample &sample : kNamedSamples) {
        if (!opened[sample.pack]) {
            continue;
        }
        const PackFile &file = kPackFiles[sample.pack];
        const std::uint32_t index = packs[sample.pack].Find(sample.path);
        if (index == assets::Pack::kNotFound) {
            log.Write("ASSETS: sample %s [name] %s not found\n", file.file, sample.path);
            log.Flush();
            char what[96];
            std::snprintf(what, sizeof(what), "%s %s: not found", file.file, sample.path);
            result.Fail(what);
            continue;
        }
        CheckSample(log, result, packs[sample.pack], file, "name", index);
    }
    const std::uint64_t elapsedUs = platform::MonotonicMicros() - startUs;
    log.Write("ASSETS: %u samples read and checked in %" PRIu64 " ms\n", result.samples, (elapsedUs + 500) / 1000);
    if (result.failures == 0) {
        log.Write("ASSETS: OK\n");
    } else {
        log.Write("ASSETS: FAIL %s (%u failure(s))\n", result.firstFailure, result.failures);
    }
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
    int offset = 0;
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
            offset = MoveTriangle(offset, platform::ReadPad());
        }
        if (batch.ticks != 0) {
            simulation.offset.store(offset, std::memory_order_relaxed);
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

    RunAssetCheck(bootLog);

    const char *error = boot_renderer::Init();
    if (error != nullptr) {
        bootLog.Write("%s\n", error);
        bootLog.Flush();
    }

    // M3 step 3.1: load and check the baked game shaders. The result is only logged: a failure never stops the
    // boot, so the triangle scene still appears and the owner can read the log.
    shader_registry::Load(bootLog);

    Simulation simulation{profile, error == nullptr, platformLog};
    Simulation *arg = &simulation;
    // Same thread priority and stack size as the VitaSDK power sample, on user core 1.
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
            const int offset = simulation.offset.load(std::memory_order_relaxed);
            boot_renderer::PresentTriangle(static_cast<float>(offset) * (0.62f / kOffsetLimit));
            if (firstFrame) {
                bootLog.Write("Packaged shader loaded and first triangle frame submitted.\n");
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
