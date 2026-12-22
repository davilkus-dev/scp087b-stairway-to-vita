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

void ClockApply::Begin(ClockProfile profile, const char *event, std::uint64_t nowUs) {
    profile_ = profile;
    event_ = event;
    attempt_ = 0;
    Set(nowUs);
}

void ClockApply::Set(std::uint64_t nowUs) {
    const ClockValues &requested = profile_ == ClockProfile::BatterySaver ? kBatterySaver : kPerformance;
    for (std::size_t i = 0; i < requested.size(); ++i) {
        results_[i] = kClocks[i].set(requested[i]);
    }
    ++attempt_;
    setAtUs_ = nowUs;
    state_ = State::Settling;
}

ClockApply::State ClockApply::Step(std::uint64_t nowUs, Log &log) {
    // The hardware clock probe waits for the settings to take effect before reading them.
    if (state_ != State::Settling || nowUs - setAtUs_ < kSettleUs) {
        return state_;
    }
    const ClockValues &requested = profile_ == ClockProfile::BatterySaver ? kBatterySaver : kPerformance;
    ClockValues results{};
    ClockValues actual{};
    for (std::size_t i = 0; i < actual.size(); ++i) {
        results[i] = results_[i];
        actual[i] = kClocks[i].get();
    }
    const bool verified = actual == requested && results == ClockValues{};
    log.Write("clocks event=%s set_us=%" PRIu64 " time_us=%" PRIu64 " attempt=%u profile=%s ARM/BUS/GPU/XBAR MHz "
              "requested=%d/%d/%d/%d readback=%d/%d/%d/%d setters=%d/%d/%d/%d verified=%s\n",
              event_, setAtUs_, nowUs, attempt_, ClockProfileName(profile_), requested[0], requested[1], requested[2], requested[3],
              actual[0], actual[1], actual[2], actual[3], results[0], results[1], results[2], results[3],
              verified ? "yes" : "no");
    log.Flush();
    if (verified) {
        state_ = State::Idle;
        return State::Verified;
    }
    if (attempt_ < kMaxAttempts) {
        Set(nowUs);
        return state_;
    }
    log.Write("clock verification exhausted event=%s attempts=%u verified=no; continuing.\n", event_, kMaxAttempts);
    log.Flush();
    state_ = State::Idle;
    return State::Failed;
}

bool ApplyClockProfileWithRetry(ClockProfile profile, const char *event, Log &log) {
    ClockApply apply;
    apply.Begin(profile, event, MonotonicMicros());
    for (;;) {
        sceKernelDelayThread(ClockApply::kSettleUs);
        const ClockApply::State state = apply.Step(MonotonicMicros(), log);
        if (state != ClockApply::State::Settling) {
            return state == ClockApply::State::Verified;
        }
    }
}

} // namespace platform
