#include "clock_profile.h"
#include "log.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>

#include <array>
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

ClockProfile LoadClockProfile(Log &log) {
    std::FILE *file = std::fopen("ux0:data/DAVG00087/options.ini", "r");
    if (file == nullptr) {
        return ClockProfile::Performance;
    }

    ClockProfile profile = ClockProfile::Performance;
    char line[128];
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        char value[32];
        if (std::sscanf(line, " clock_profile = %31s", value) != 1) {
            continue;
        }
        if (std::strcmp(value, "battery_saver") == 0) {
            profile = ClockProfile::BatterySaver;
        } else {
            profile = ClockProfile::Performance;
            if (std::strcmp(value, "performance") != 0) {
                log.Write("Unknown clock_profile '%s'; using Performance.\n", value);
            }
        }
    }
    std::fclose(file);
    return profile;
}

bool ApplyClockProfile(ClockProfile profile, const char *event, Log &log) {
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
    log.Write("clocks event=%s profile=%s ARM/BUS/GPU/XBAR MHz requested=%d/%d/%d/%d "
              "readback=%d/%d/%d/%d setters=%d/%d/%d/%d verified=%s\n",
              event, saver ? "Battery saver" : "Performance", requested[0], requested[1], requested[2], requested[3],
              actual[0], actual[1], actual[2], actual[3], results[0], results[1], results[2], results[3],
              verified ? "yes" : "no");
    log.Flush();
    return verified;
}

} // namespace platform
