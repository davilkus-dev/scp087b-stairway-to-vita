#include "clock_profile.h"
#include "core/save_data.h"
#include "log.h"
#include "runtime.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>

#include <array>
#include <cinttypes>
#include <cstring>
#include <iterator>

namespace platform {
namespace {

struct Clock {
    int (*set)(int);
    int (*get)();
};

constexpr Clock kClocks[] = {
    {scePowerSetArmClockFrequency, scePowerGetArmClockFrequency},
    {scePowerSetBusClockFrequency, scePowerGetBusClockFrequency},
    {scePowerSetGpuClockFrequency, scePowerGetGpuClockFrequency},
    {scePowerSetGpuXbarClockFrequency, scePowerGetGpuXbarClockFrequency},
};

using ClockValues = std::array<int, std::size(kClocks)>;
constexpr ClockValues kPerformance{444, 222, 222, 166};
constexpr ClockValues kBatterySaver{333, 222, 111, 111};

} // namespace

const char *ClockProfileName(ClockProfile profile) {
    return profile == ClockProfile::BatterySaver ? "Battery saver" : "Performance";
}

ClockProfile ClockProfileForPowerMode(std::uint8_t powerMode, Log &log) {
    const auto launchTimeUs = MonotonicMicros();
    // The Mode setting of the save data (core::PowerMode, plan 15.3, D-148 item 1) replaces the M1 test file of the clock profile.
    const auto profile = powerMode == static_cast<std::uint8_t>(core::PowerMode::BatterySaver)
                             ? ClockProfile::BatterySaver
                             : ClockProfile::Performance;
    log.Write("launch time_us=%" PRIu64 " profile=%s (from the save data)\n", launchTimeUs, ClockProfileName(profile));
    log.Flush();
    return profile;
}

std::uint8_t PowerModeForClockProfile(ClockProfile profile) {
    return static_cast<std::uint8_t>(profile == ClockProfile::BatterySaver ? core::PowerMode::BatterySaver
                                                                           : core::PowerMode::Performance);
}

bool ApplyClockProfile(ClockProfile profile, const char *event, unsigned attempt, Log &log) {
    const bool saver = profile == ClockProfile::BatterySaver;
    const ClockValues &requested = saver ? kBatterySaver : kPerformance;
    ClockValues results{};
    ClockValues actual{};
    for (std::size_t i = 0; i < requested.size(); ++i) {
        results[i] = kClocks[i].set(requested[i]);
    }
    // The hardware clock probe waits for the settings to take effect before reading them.
    sceKernelDelayThread(100000);
    for (std::size_t i = 0; i < actual.size(); ++i) {
        actual[i] = kClocks[i].get();
    }
    const bool verified = actual == requested && results == ClockValues{};
    log.Write("clocks event=%s attempt=%u profile=%s ARM/BUS/GPU/XBAR MHz requested=%d/%d/%d/%d "
              "readback=%d/%d/%d/%d setters=%d/%d/%d/%d verified=%s\n",
              event, attempt, ClockProfileName(profile), requested[0], requested[1], requested[2], requested[3],
              actual[0], actual[1], actual[2], actual[3], results[0], results[1], results[2], results[3],
              verified ? "yes" : "no");
    log.Flush();
    return verified;
}

bool ApplyClockProfileWithRetry(ClockProfile profile, const char *event, Log &log) {
    constexpr unsigned kMaxAttempts = 4; // Initial application plus up to three retries.
    for (unsigned attempt = 1; attempt <= kMaxAttempts; ++attempt) {
        if (ApplyClockProfile(profile, event, attempt, log)) {
            return true;
        }
    }
    log.Write("clock verification exhausted event=%s attempts=%u verified=no; continuing.\n", event, kMaxAttempts);
    log.Flush();
    return false;
}

} // namespace platform
