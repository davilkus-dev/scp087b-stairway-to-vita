#pragma once

// BENCH(D-155): TEMPORARY, part of the clock / MSAA benchmark (M7 steps 7.1 and 7.2). The whole benchmark is one commit and is removed by reverting
// it (docs/DECISIONS.md D-155). This file is in src/platform/ only because layering rule 8 keeps <psp2/...> there.
//
// Direct access to the four clocks of the user-mode power API (scePowerSet/GetArm|Bus|Gpu|GpuXbarClockFrequency) with no profile in between,
// for the benchmark's sweep; and the battery numbers. Nothing here runs unless the owner starts the benchmark from the debug menu.

namespace platform {

class Log;

namespace bench {

constexpr int kClockCount = 4; // ARM (CPU), BUS, GPU, GPU XBAR
constexpr int kMaxSteps = 12;

const char *ClockName(int clock);
// The stock maximum of each clock (the D-108 Performance profile: 444 / 222 / 222 / 166 MHz). The benchmark never asks for more (plan 3: no overclock).
int StockMax(int clock);

struct ClockSet {
    int mhz[kClockCount] = {0, 0, 0, 0}; // negative: the read failed
};

struct SetResult {
    ClockSet readback;
    int setter[kClockCount] = {0, 0, 0, 0}; // what each scePowerSet* returned (0 = success)
    bool verified = false;                  // every setter returned 0 and every readback equals the request
};

ClockSet ReadClocks();
// Sets the four clocks in the order ARM, BUS, GPU, XBAR, waits 100 ms (as ApplyClockProfile does) and reads them back. Retries up to `attempts` times
// until verified. Simulation thread.
SetResult SetClocks(const ClockSet &requested, int attempts);

struct Steps {
    int count[kClockCount] = {0, 0, 0, 0};
    int mhz[kClockCount][kMaxSteps] = {};
};
// For each clock sets every candidate that is not above the clock's stock maximum, reads back, and keeps (descending) the distinct values whose
// readback equals the request. Logs each probe to `log`. The clocks are put back to what they were at the start. Simulation thread; about
// 0.1 s per probe.
void DiscoverSteps(const int *candidates, int candidateCount, Steps &out, Log &log);

struct PowerReading {
    int batteryPercent = -1;
    int batteryTempRaw = -1; // scePowerGetBatteryTemp as the system returns it (unit not documented in the SDK headers; the report prints it raw)
    int batteryMilliVolt = -1;
    int charging = -1;       // 1 / 0
    int online = -1;         // external power: 1 / 0
};
PowerReading ReadPower();

} // namespace bench
} // namespace platform
