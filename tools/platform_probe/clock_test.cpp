#include "probe.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>

#include <algorithm>
#include <array>
#include <iterator>

namespace platform_probe {
namespace {

struct Clock {
    const char *name;
    int (*get)();
    int (*set)(int);
};

constexpr Clock kClocks[] = {
    {"ARM", scePowerGetArmClockFrequency, scePowerSetArmClockFrequency},
    {"BUS", scePowerGetBusClockFrequency, scePowerSetBusClockFrequency},
    {"GPU", scePowerGetGpuClockFrequency, scePowerSetGpuClockFrequency},
    {"GPU XBAR", scePowerGetGpuXbarClockFrequency, scePowerSetGpuXbarClockFrequency},
};
using ClockValues = std::array<int, std::size(kClocks)>;

constexpr ClockValues kBatterySaver{333, 222, 111, 111};
constexpr ClockValues kPerformance{444, 222, 222, 166};

ClockValues ReadClocks(std::FILE *log, const char *phase) {
    ClockValues values{};
    std::fprintf(log, "%s:", phase);
    for (std::size_t i = 0; i < values.size(); ++i) {
        values[i] = kClocks[i].get();
        std::fprintf(log, " %s=%d", kClocks[i].name, values[i]);
    }
    std::fputs(" (MHz, negative values are errors)\n", log);
    return values;
}

bool SetClocks(std::FILE *log, const ClockValues &values, bool restoring) {
    bool success = true;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const Clock &clock = kClocks[i];
        if (restoring && clock.get() == values[i]) {
            continue;
        }
        const int result = clock.set(values[i]);
        std::fprintf(log, "  set %s to %d MHz: %d (0x%08x)\n", clock.name, values[i], result,
                     static_cast<unsigned>(result));
        success = success && result == 0;
    }
    sceKernelDelayThread(100000);
    return success;
}

bool RunProfile(std::FILE *log, const char *name, const ClockValues &requested) {
    std::fprintf(log, "%s\n", name);
    const bool settersPassed = SetClocks(log, requested, false);
    const bool valuesMatch = ReadClocks(log, "  Requested profile readback") == requested;
    std::fprintf(log, "  %s: %s\n", name, settersPassed && valuesMatch ? "PASS" : "FAIL");
    return settersPassed && valuesMatch;
}

} // namespace

void LogClockBaseline(std::FILE *log) {
    ReadClocks(log, "S-3 launch baseline");
}

ClockResult TestClocks(std::FILE *log) {
    const ClockValues starting = ReadClocks(log, "S-3 before button-triggered test");
    if (std::any_of(starting.begin(), starting.end(), [](int value) { return value <= 0; })) {
        std::fputs("S-3 FAIL: could not read all starting clocks. No writes attempted.\n", log);
        return ClockResult::Failed;
    }
    if (std::fflush(log) != 0) {
        return ClockResult::Failed;
    }

    const bool saver = RunProfile(log, "Battery saver", kBatterySaver);
    const bool performance = RunProfile(log, "Performance", kPerformance);

    std::fputs("Restoring pre-test clocks\n", log);
    SetClocks(log, starting, true);
    bool restored = ReadClocks(log, "  Restored readback") == starting;
    if (!restored) {
        std::fputs("Retrying restoration\n", log);
        SetClocks(log, starting, true);
        restored = ReadClocks(log, "  Restoration retry readback") == starting;
    }
    std::fprintf(log, "S-3 restore: %s\n", restored ? "PASS" : "FAIL");
    const bool success = saver && performance && restored;
    std::fprintf(log, "S-3: %s\n", success ? "PASS" : "FAIL");
    if (!restored) {
        return ClockResult::RestoreFailed;
    }
    return success ? ClockResult::Passed : ClockResult::Failed;
}

} // namespace platform_probe
