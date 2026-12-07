#pragma once

// BENCH(D-155): TEMPORARY benchmark (M7 steps 7.1 / 7.2); reverted as one commit when the owner has his numbers. Plain C++ (host-tested by
// tests/test_bench.py): the matrix of runs, its size and time, and bench.ini.
//
// bench.ini (ux0:data/DAVG00087/bench.ini; every line optional; '#' starts a comment). WITHOUT the file, or without a line, the SHORT
// default below is used (2 x 2 x 3 x 2 clock sets x 3 MSAA passes = 72 runs, about 40 minutes at 20 s + 8 s warm-up); the game writes the file with
// these values the first time so that it can be edited over USB:
//   arm = 444, 333             MHz steps to sweep per clock ("arm = all": every step the system accepted)
//   bus = 222, 166
//   gpu = 222, 166, 111
//   xbar = 166, 111
//   full = 1                   every step of every clock, in every combination (thousands of runs: days); later lines still narrow it
//   msaa = 4, 2, 1             the passes, in this order (1 = no MSAA)
//   run_seconds = 20           measured part of a run
//   warmup_seconds = 8         the scenario's setup (spawns, forced events), not measured
//   cooldown_seconds = 0       pause between runs (the run's own scene keeps going)
// A value that is not a step the system accepted is dropped and said so in bench.log.

#include "platform/bench_power.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace debug {
namespace bench {

constexpr int kClockCount = platform::bench::kClockCount;
constexpr int kMaxMsaaPasses = 3;

struct Config {
    Config(); // the short default
    int list[kClockCount][platform::bench::kMaxSteps] = {};
    int listCount[kClockCount] = {0, 0, 0, 0};
    bool listGiven[kClockCount] = {false, false, false, false}; // false: every step the system accepted
    int msaa[kMaxMsaaPasses] = {4, 2, 1};
    int msaaCount = kMaxMsaaPasses;
    int runSeconds = 20;
    int warmupSeconds = 8;
    int cooldownSeconds = 0;
};

// The text of the bench.ini the game writes when there is none: the short default, with the comments above.
const char *DefaultIniText();

// Parses the text of a bench.ini into `config` (which holds the defaults on entry). Lines that cannot be read are described in `notes`
// (one per line) and skipped. True if no line was bad.
bool ParseConfig(const char *text, Config &config, std::string &notes);

// The run list: for every MSAA pass (outermost), every combination of the chosen steps, highest clocks first (the first run of a pass is the
// stock-maximum baseline). `steps` is what the system accepted; a clock's list in `config` narrows it.
struct Matrix {
    int msaaCount = 0;
    int msaa[kMaxMsaaPasses] = {};
    int count[kClockCount] = {};
    int mhz[kClockCount][platform::bench::kMaxSteps] = {};
    int runSeconds = 20, warmupSeconds = 8, cooldownSeconds = 0;

    std::uint64_t CombosPerPass() const;
    std::uint64_t RunCount() const { return CombosPerPass() * static_cast<std::uint64_t>(msaaCount); }
};

// Builds the matrix; `notes` gets one line per dropped value.
Matrix BuildMatrix(const Config &config, const platform::bench::Steps &steps, std::string &notes);

struct RunSpec {
    int msaa = 4;
    int clocks[kClockCount] = {};
};
// Run number `index` (0-based) of `matrix`. False if out of range.
bool RunAt(const Matrix &matrix, std::uint64_t index, RunSpec &out);

// Seconds one run takes beyond its measured part: the clock change, the new run's map, the unmeasured start of the scene, the pause.
constexpr double kRunOverheadSeconds = 4.0; // estimate: map generation and the two reconfigure settles are measured by the first runs
double SecondsPerRun(const Matrix &matrix);
double EstimatedSeconds(const Matrix &matrix);

// "2h 05m", "37m 10s", "45s"
std::string DurationText(double seconds);

} // namespace bench
} // namespace debug
