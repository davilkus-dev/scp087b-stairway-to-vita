#include "app/menu_flicker.h"

namespace app {
namespace {

constexpr std::uint64_t kMs = 1000;
constexpr std::uint64_t kRestartGap = 1000 * kMs; // a longer gap between two samples: the app was paused, start again
constexpr std::uint64_t kDipGap = 70 * kMs;       // the double dip: from the end of the first dip to the start of the second
constexpr std::uint64_t kDimIn = 80 * kMs, kDimOut = 150 * kMs, kJitterSlot = 30 * kMs;

} // namespace

std::uint32_t MenuFlicker::Next() {
    // xorshift32 (Marsaglia 2003)
    std::uint32_t x = rng_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_ = x;
    return x;
}

float MenuFlicker::Uniform(float lo, float hi) {
    return lo + (hi - lo) * static_cast<float>(Next() >> 8) * (1.0f / 16777216.0f);
}

void MenuFlicker::Schedule(std::uint64_t from) {
    kind_ = Kind::None;
    next_ = from + static_cast<std::uint64_t>(Uniform(1200.0f, 5000.0f)) * kMs;
}

void MenuFlicker::Begin(std::uint64_t at) {
    const float pick = Uniform(0.0f, 1.0f);
    eventStart_ = at;
    if (pick < 0.65f) {
        kind_ = Kind::Dip;
        eventLength_ = static_cast<std::uint64_t>(Uniform(50.0f, 110.0f)) * kMs;
        depth_ = Uniform(0.10f, 0.22f);
    } else if (pick < 0.90f) {
        kind_ = Kind::DoubleDip;
        eventLength_ = static_cast<std::uint64_t>(Uniform(50.0f, 90.0f)) * kMs; // each of the two dips
        depth_ = Uniform(0.10f, 0.22f);
    } else {
        kind_ = Kind::Dim;
        eventLength_ = static_cast<std::uint64_t>(Uniform(350.0f, 900.0f)) * kMs;
        depth_ = Uniform(0.18f, 0.28f);
        jitterSlot_ = ~0ull;
    }
}

float MenuFlicker::Sample(std::uint64_t nowMicros) {
    if (!started_ || nowMicros < last_ || nowMicros - last_ > kRestartGap) {
        started_ = true;
        Schedule(nowMicros);
    }
    last_ = nowMicros;
    if (kind_ == Kind::None) {
        if (nowMicros < next_) {
            return 1.0f;
        }
        Begin(nowMicros);
    }
    const std::uint64_t t = nowMicros - eventStart_;
    float loss = 0.0f;
    bool over = false;
    switch (kind_) {
    case Kind::Dip:
        over = t >= eventLength_;
        loss = over ? 0.0f : depth_;
        break;
    case Kind::DoubleDip:
        if (t < eventLength_) {
            loss = depth_;
        } else if (t < eventLength_ + kDipGap) {
            loss = 0.0f;
        } else if (t < 2 * eventLength_ + kDipGap) {
            loss = depth_ * 0.8f; // the second dip a little shallower
        } else {
            over = true;
        }
        break;
    case Kind::Dim: {
        const std::uint64_t total = kDimIn + eventLength_ + kDimOut;
        if (t >= total) {
            over = true;
            break;
        }
        float k = 1.0f;
        if (t < kDimIn) {
            k = static_cast<float>(t) / static_cast<float>(kDimIn);
        } else if (t > kDimIn + eventLength_) {
            k = 1.0f - static_cast<float>(t - kDimIn - eventLength_) / static_cast<float>(kDimOut);
        }
        const std::uint64_t slot = t / kJitterSlot;
        if (slot != jitterSlot_) {
            jitterSlot_ = slot;
            jitter_ = Uniform(-0.03f, 0.03f);
        }
        loss = depth_ * k + jitter_ * k;
        break;
    }
    case Kind::None:
        break;
    }
    if (over) {
        Schedule(nowMicros);
        return 1.0f;
    }
    float b = 1.0f - loss;
    if (b < kMinimum) {
        b = kMinimum;
    }
    if (b > 1.0f) {
        b = 1.0f;
    }
    return b;
}

} // namespace app
