#pragma once

// When the save icon of the bottom right corner is on the screen (D-197): it comes with the write of a saved run
// (core::RunSave().Writing(); never with a removal), stays for at least 1.5 s, because the write itself takes a fraction
// of a second, and fades and breathes gently. Counted in 60 Hz ticks on the simulation thread, so it stands still while
// the app sleeps. Plain C++17: tests/test_save_icon_timing.py runs it on the host.

#include <cmath>

namespace app {

class SaveIcon {
  public:
    static constexpr int kSize = 64;           // drawn 1:1 (tools/make_save_icon.py)
    static constexpr int kMargin = 24;         // from the right and the bottom edge
    static constexpr int kMinTicks = 90;       // 1.5 s from the first to the last tick at full strength
    static constexpr int kFadeInTicks = 10;    // 1/6 s
    static constexpr int kFadeOutTicks = 20;   // 1/3 s, after the 1.5 s
    static constexpr int kPulseTicks = 120;    // one breath: 2 s
    static constexpr float kPulseDepth = 0.3f; // it goes down to 70 %

    void Tick(bool writing) {
        if (writing && !on_) {
            on_ = true;
            shown_ = 0;
        }
        if (on_) {
            ++shown_;
            fade_ = fade_ + 1.0f / kFadeInTicks;
            fade_ = fade_ > 1.0f ? 1.0f : fade_;
            on_ = writing || shown_ < kMinTicks;
        } else {
            fade_ = fade_ - 1.0f / kFadeOutTicks;
            fade_ = fade_ < 0.0f ? 0.0f : fade_;
        }
        pulse_ = fade_ > 0.0f ? (pulse_ + 1) % kPulseTicks : 0;
    }
    bool Visible() const { return fade_ > 0.0f; }
    // 0..255
    int Alpha() const { return static_cast<int>(255.0f * fade_ * Pulse(pulse_)); }
    // The breath alone, 1 - kPulseDepth .. 1, for a picture that is shown all the time (the notice at the launch).
    static float Pulse(int tick) {
        const float turn = 6.2831853f * static_cast<float>(tick % kPulseTicks) / static_cast<float>(kPulseTicks);
        return 1.0f - kPulseDepth * 0.5f * (1.0f - std::cos(turn));
    }

  private:
    bool on_ = false;
    int shown_ = 0;
    int pulse_ = 0;
    float fade_ = 0.0f;
};

} // namespace app
