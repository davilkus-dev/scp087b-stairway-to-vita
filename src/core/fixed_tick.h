#pragma once

#include <cstdint>

namespace core {

struct TickBatch {
    unsigned ticks;
    unsigned lateTicks;
    std::uint64_t droppedTicks;
};

class FixedTick {
  public:
    static constexpr unsigned kRate = 60;
    static constexpr unsigned kMaxCatchUp = 4;
    static constexpr std::uint64_t kMicrosPerSecond = 1000000;

    // Discard elapsed time and phase before starting or resuming.
    void Reset(std::uint64_t nowUs);
    TickBatch Advance(std::uint64_t nowUs);
    std::uint32_t MicrosUntilNextTick() const;

  private:
    std::uint64_t previousUs_ = 0;
    // Fraction of a tick, in units of 1/kMicrosPerSecond.
    std::uint64_t phase_ = 0;
};

} // namespace core
