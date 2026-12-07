#pragma once

// BENCH(D-155): TEMPORARY benchmark. Plain C++ (host-tested by tests/test_bench.py): the frame-time and tick-time statistics of one run.
// Constant memory: a histogram with a bucket of 0.1 ms up to 102.3 ms (a frame beyond it is counted in the overflow bucket and
// keeps its exact value as the maximum), so a long run cannot overflow anything; the percentiles are good to one bucket (0.1 ms).

#include <cstdint>

namespace debug {
namespace bench {

struct FrameSummary {
    std::uint64_t frames = 0;
    double msAvg = 0, msMin = 0, msMax = 0, msP50 = 0, msP95 = 0, msP99 = 0;
    double swapMsAvg = 0;    // time inside vglSwapBuffers (the wait for the GPU / display queue)
    double swapShare = 0;    // swap time / frame time over the run, 0..1
    double drawsAvg = 0, trianglesAvg = 0, skinnedAvg = 0;
};

class FrameRecorder {
  public:
    void Reset();
    void Add(std::uint32_t frameUs, std::uint32_t swapUs, std::uint32_t draws, std::uint32_t triangles, std::uint32_t skinnedDraws);
    FrameSummary Summary() const;
    std::uint64_t Frames() const { return frames_; }

  private:
    static constexpr unsigned kBuckets = 1024; // 0.1 ms each; the last one is the overflow
    double Percentile(double p) const;
    std::uint32_t hist_[kBuckets] = {};
    std::uint64_t frames_ = 0, sumUs_ = 0, swapSumUs_ = 0, draws_ = 0, triangles_ = 0, skinned_ = 0;
    std::uint32_t minUs_ = 0xFFFFFFFFu, maxUs_ = 0;
};

struct TickSummary {
    std::uint64_t ticks = 0;
    double usAvg = 0;
    std::uint32_t usMax = 0;
    std::uint64_t overBudget = 0; // ticks that took longer than 1/60 s (16667 us)
    double ratePerSecond = 0;     // ticks actually run per second of the wall clock over the measured part (60.0 = on time)
};

class TickRecorder {
  public:
    void Reset(std::uint64_t nowUs);
    void Add(std::uint32_t tickUs);
    TickSummary Summary(std::uint64_t nowUs) const;

  private:
    std::uint64_t startUs_ = 0, ticks_ = 0, sumUs_ = 0, over_ = 0;
    std::uint32_t maxUs_ = 0;
};

} // namespace bench
} // namespace debug
