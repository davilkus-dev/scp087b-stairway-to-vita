#include "platform/bench_power.h"

#include "platform/log.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>

#include <algorithm>

// BENCH(D-155): TEMPORARY (see bench_power.h).

namespace platform {
namespace bench {
namespace {

struct Entry {
    const char *name;
    int stockMax;
    int (*set)(int);
    int (*get)();
};

constexpr Entry kEntries[kClockCount] = {
    {"ARM", 444, scePowerSetArmClockFrequency, scePowerGetArmClockFrequency},
    {"BUS", 222, scePowerSetBusClockFrequency, scePowerGetBusClockFrequency},
    {"GPU", 222, scePowerSetGpuClockFrequency, scePowerGetGpuClockFrequency},
    {"XBAR", 166, scePowerSetGpuXbarClockFrequency, scePowerGetGpuXbarClockFrequency},
};

} // namespace

const char *ClockName(int clock) {
    return kEntries[clock].name;
}

int StockMax(int clock) {
    return kEntries[clock].stockMax;
}

ClockSet ReadClocks() {
    ClockSet out;
    for (int i = 0; i < kClockCount; ++i) {
        out.mhz[i] = kEntries[i].get();
    }
    return out;
}

SetResult SetClocks(const ClockSet &requested, int attempts) {
    SetResult result;
    for (int attempt = 0; attempt < std::max(1, attempts); ++attempt) {
        for (int i = 0; i < kClockCount; ++i) {
            result.setter[i] = kEntries[i].set(requested.mhz[i]);
        }
        sceKernelDelayThread(100000); // the settings take effect before they are read (as clock_profile.cpp)
        result.readback = ReadClocks();
        result.verified = true;
        for (int i = 0; i < kClockCount; ++i) {
            if (result.setter[i] != 0 || result.readback.mhz[i] != requested.mhz[i]) {
                result.verified = false;
            }
        }
        if (result.verified) {
            break;
        }
    }
    return result;
}

void DiscoverSteps(const int *candidates, int candidateCount, Steps &out, Log &log) {
    out = Steps{};
    const ClockSet start = ReadClocks();
    log.Write("discover start clocks ARM/BUS/GPU/XBAR = %d/%d/%d/%d MHz\n", start.mhz[0], start.mhz[1], start.mhz[2], start.mhz[3]);
    for (int clock = 0; clock < kClockCount; ++clock) {
        for (int c = 0; c < candidateCount; ++c) {
            const int request = candidates[c];
            if (request > kEntries[clock].stockMax) {
                continue; // never above the stock maximum
            }
            const int setter = kEntries[clock].set(request);
            sceKernelDelayThread(100000);
            const int readback = kEntries[clock].get();
            const bool ok = setter == 0 && readback == request;
            log.Write("discover %s request=%d setter=%d readback=%d %s\n", kEntries[clock].name, request, setter, readback,
                      ok ? "STEP" : "not a step");
            if (ok && out.count[clock] < kMaxSteps) {
                out.mhz[clock][out.count[clock]++] = request;
            }
        }
        // put this clock back before the next one is probed
        kEntries[clock].set(start.mhz[clock] > 0 ? start.mhz[clock] : kEntries[clock].stockMax);
        sceKernelDelayThread(100000);
        std::sort(out.mhz[clock], out.mhz[clock] + out.count[clock], [](int a, int b) { return a > b; });
    }
    const ClockSet after = ReadClocks();
    log.Write("discover end clocks = %d/%d/%d/%d MHz (started at %d/%d/%d/%d)\n", after.mhz[0], after.mhz[1], after.mhz[2], after.mhz[3],
              start.mhz[0], start.mhz[1], start.mhz[2], start.mhz[3]);
    log.Flush();
}

PowerReading ReadPower() {
    PowerReading r;
    r.batteryPercent = scePowerGetBatteryLifePercent();
    r.batteryTempRaw = scePowerGetBatteryTemp();
    r.batteryMilliVolt = scePowerGetBatteryVolt();
    r.charging = scePowerIsBatteryCharging() ? 1 : 0;
    r.online = scePowerIsPowerOnline() ? 1 : 0;
    return r;
}

} // namespace bench
} // namespace platform
