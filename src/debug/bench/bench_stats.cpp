#include "debug/bench/bench_stats.h"

// BENCH(D-155): TEMPORARY (see bench_stats.h).

namespace debug {
namespace bench {

void FrameRecorder::Reset() {
    *this = FrameRecorder{};
}

void FrameRecorder::Add(std::uint32_t frameUs, std::uint32_t swapUs, std::uint32_t draws, std::uint32_t triangles,
                        std::uint32_t skinnedDraws) {
    ++frames_;
    sumUs_ += frameUs;
    swapSumUs_ += swapUs;
    draws_ += draws;
    triangles_ += triangles;
    skinned_ += skinnedDraws;
    if (frameUs < minUs_) {
        minUs_ = frameUs;
    }
    if (frameUs > maxUs_) {
        maxUs_ = frameUs;
    }
    const std::uint32_t bucket = frameUs / 100;
    ++hist_[bucket < kBuckets - 1 ? bucket : kBuckets - 1];
}

double FrameRecorder::Percentile(double p) const {
    if (frames_ == 0) {
        return 0;
    }
    // the smallest bucket whose cumulative count reaches p of the frames; reported as the middle of the bucket (ms); the overflow bucket as the maximum
    std::uint64_t target = static_cast<std::uint64_t>(p * static_cast<double>(frames_));
    if (target < 1) {
        target = 1;
    }
    std::uint64_t seen = 0;
    for (unsigned b = 0; b < kBuckets; ++b) {
        seen += hist_[b];
        if (seen >= target) {
            return b == kBuckets - 1 ? static_cast<double>(maxUs_) / 1000.0 : (static_cast<double>(b) * 0.1 + 0.05);
        }
    }
    return static_cast<double>(maxUs_) / 1000.0;
}

FrameSummary FrameRecorder::Summary() const {
    FrameSummary s;
    s.frames = frames_;
    if (frames_ == 0) {
        return s;
    }
    const double n = static_cast<double>(frames_);
    s.msAvg = static_cast<double>(sumUs_) / n / 1000.0;
    s.msMin = static_cast<double>(minUs_) / 1000.0;
    s.msMax = static_cast<double>(maxUs_) / 1000.0;
    s.msP50 = Percentile(0.50);
    s.msP95 = Percentile(0.95);
    s.msP99 = Percentile(0.99);
    s.swapMsAvg = static_cast<double>(swapSumUs_) / n / 1000.0;
    s.swapShare = sumUs_ != 0 ? static_cast<double>(swapSumUs_) / static_cast<double>(sumUs_) : 0.0;
    s.drawsAvg = static_cast<double>(draws_) / n;
    s.trianglesAvg = static_cast<double>(triangles_) / n;
    s.skinnedAvg = static_cast<double>(skinned_) / n;
    return s;
}

void TickRecorder::Reset(std::uint64_t nowUs) {
    *this = TickRecorder{};
    startUs_ = nowUs;
}

void TickRecorder::Add(std::uint32_t tickUs) {
    ++ticks_;
    sumUs_ += tickUs;
    if (tickUs > maxUs_) {
        maxUs_ = tickUs;
    }
    if (tickUs > 16667u) {
        ++over_;
    }
}

TickSummary TickRecorder::Summary(std::uint64_t nowUs) const {
    TickSummary s;
    s.ticks = ticks_;
    s.usMax = maxUs_;
    s.overBudget = over_;
    if (ticks_ != 0) {
        s.usAvg = static_cast<double>(sumUs_) / static_cast<double>(ticks_);
    }
    if (nowUs > startUs_) {
        s.ratePerSecond = static_cast<double>(ticks_) * 1000000.0 / static_cast<double>(nowUs - startUs_);
    }
    return s;
}

} // namespace bench
} // namespace debug
