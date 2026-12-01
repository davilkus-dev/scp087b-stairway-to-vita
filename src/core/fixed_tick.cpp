#include "fixed_tick.h"

#include <algorithm>

namespace core {

void FixedTick::Reset(std::uint64_t nowUs) {
    previousUs_ = nowUs;
    phase_ = 0;
}

TickBatch FixedTick::Advance(std::uint64_t nowUs) {
    const std::uint64_t elapsedUs = nowUs - previousUs_;
    previousUs_ = nowUs;

    // Use the exact 60/1,000,000 ratio. Rounding the interval to integer
    // microseconds would accumulate error over successive ticks.
    phase_ += (elapsedUs % kMicrosPerSecond) * kRate;
    const std::uint64_t due = elapsedUs / kMicrosPerSecond * kRate + phase_ / kMicrosPerSecond;
    phase_ %= kMicrosPerSecond;

    const auto ticks = static_cast<unsigned>(std::min<std::uint64_t>(due, kMaxCatchUp));
    // A tick is late if its successor was already due when the batch began.
    const auto lateTicks = due == 0 ? 0u : static_cast<unsigned>(std::min<std::uint64_t>(ticks, due - 1));
    return {ticks, lateTicks, due - ticks};
}

std::uint32_t FixedTick::MicrosUntilNextTick() const {
    return static_cast<std::uint32_t>((kMicrosPerSecond - phase_ + kRate - 1) / kRate);
}

} // namespace core
