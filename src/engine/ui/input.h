#pragma once

// What the menu toolkit reads each 60 Hz tick (M6 step 6.1, D-105, D-113, D-148 item 4, D-150). The app (src/app) turns
// the pad and the touch screen into a UiInput; the toolkit never sees a Vita button. The enter button of the system
// decides which of Cross and Circle is `confirm` and which is `cancel`, in ONE place (the app's pad mapping), so no
// screen has to know it (D-105).
//
//   held      the four directions as held now, from the D-pad OR the left stick (the app maps the stick to one
//             direction at a time and gives it the same press threshold as the movement keys, platform/stick.h)
//   confirm   the enter button went down this tick (edge)
//   cancel    the other button of the pair went down this tick (edge)
//   start     Start went down this tick (edge; the pause screen of step 6.5 uses it)
//   touch     the front touch screen, menus only; never needed for anything (D-113)
//
// The Repeater turns `held` into steps: one step when a direction goes down, and after kDelayTicks of holding one more
// every kIntervalTicks, so a held D-pad scrolls a list.

#include <cstdint>

namespace ui {

enum Dir : std::uint8_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8 };

struct Touch {
    bool down = false;     // a finger is on the screen now
    bool pressed = false;  // it went down this tick
    bool released = false; // it went up this tick (x, y: where it was last seen)
    int x = 0, y = 0;      // 960 x 544 screen pixels
};

struct UiInput {
    std::uint8_t held = 0;
    bool confirm = false, cancel = false, start = false;
    Touch touch;
};

// The same thing after the repeat: what the top screen is handed each tick.
struct UiEvents {
    std::uint8_t steps = 0; // Dir bits: one step in that direction this tick
    bool confirm = false, cancel = false, start = false;
    Touch touch;
};

class Repeater {
  public:
    static constexpr int kDelayTicks = 24;   // 400 ms before the first repeat
    static constexpr int kIntervalTicks = 6; // then 10 steps per second

    // One tick: `held` is what is held now; the result has the Dir bits that step. Opposite directions held together
    // (up and down, left and right) cancel each other: no step, no repeat.
    std::uint8_t Step(std::uint8_t held) {
        if ((held & (kUp | kDown)) == (kUp | kDown)) {
            held = static_cast<std::uint8_t>(held & ~(kUp | kDown));
        }
        if ((held & (kLeft | kRight)) == (kLeft | kRight)) {
            held = static_cast<std::uint8_t>(held & ~(kLeft | kRight));
        }
        suppressed_ = static_cast<std::uint8_t>(suppressed_ & held); // a released direction is free again
        std::uint8_t steps = 0;
        for (int i = 0; i < 4; ++i) {
            const std::uint8_t bit = static_cast<std::uint8_t>(1u << i);
            if ((held & bit) == 0) {
                age_[i] = -1;
                continue;
            }
            if ((suppressed_ & bit) != 0) {
                continue;
            }
            ++age_[i];
            if (age_[i] == 0 || (age_[i] >= kDelayTicks && (age_[i] - kDelayTicks) % kIntervalTicks == 0)) {
                steps = static_cast<std::uint8_t>(steps | bit);
            }
        }
        return steps;
    }
    // After a screen change: what is held now stays silent until it is let go, so that the press that opened a page
    // does not also move its first list.
    void Suppress(std::uint8_t held) {
        suppressed_ = held;
        for (int &age : age_) {
            age = -1;
        }
    }

  private:
    int age_[4] = {-1, -1, -1, -1}; // ticks since the direction went down, -1 when it is up
    std::uint8_t suppressed_ = 0;
};

} // namespace ui
