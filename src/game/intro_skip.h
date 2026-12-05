#pragma once

// The intro skip (M6 step 6.5, plan 15.5, owner 2026-12-04, D-152). Port only: the original has no way to skip its
// intro (game.bb:758-801 runs to its end). Both ways work, so players are not confused:
//
//   HOLD   hold the system's enter button for 1 second (kHoldTicks): a prompt shows a bar that fills while it is held;
//   PRESS  press it three times (kPressesToSkip): after the first press a prompt counts down the presses that remain.
//
// One state machine, fed once per 60 Hz tick with "is the enter button down". Rules that the docs did not settle
// (D-152):
//   * a press counts when the button goes DOWN, so the first press shows the prompt at once and starts the hold bar;
//   * the count starts again after kPressTimeoutTicks (2 s) with the button up since the last press; a button that is
//     held does not expire the count;
//   * the button must have been up once since the machine was started (Reset), so the press that dismissed the "SCP
//     done" screen, still held, is not the first press of a skip;
//   * a hold that is let go early only counts as the one press it began with.
// Plain C++, no dependencies (tests/test_settings_65.py compiles this header for the host).

namespace game {

class IntroSkip {
  public:
    static constexpr int kHoldTicks = 60;          // 1 s at 60 Hz
    static constexpr int kPressesToSkip = 3;       // or three presses
    static constexpr int kPressTimeoutTicks = 120; // 2 s without a press, button up: the count starts again

    // The machine starts again: no presses, no hold, and the button must be let go once before it counts.
    void Reset() {
        presses_ = 0;
        hold_ = 0;
        idle_ = 0;
        armed_ = false;
        prevHeld_ = false;
    }

    // One tick. `held`: the enter button is down now. True on the tick that decides the skip (the caller then ends the
    // intro and calls Reset).
    bool Tick(bool held) {
        bool skip = false;
        if (!held) {
            armed_ = true;
        }
        if (armed_ && held && !prevHeld_) { // down edge
            ++presses_;
            hold_ = 0;
            idle_ = 0;
            if (presses_ >= kPressesToSkip) {
                skip = true;
            }
        }
        if (armed_ && held && presses_ > 0 && !skip) { // the button is down and this press counts: the bar fills
            if (++hold_ >= kHoldTicks) {
                skip = true;
            }
        }
        if (!held) {
            hold_ = 0;
            if (presses_ > 0 && ++idle_ >= kPressTimeoutTicks) {
                presses_ = 0;
                idle_ = 0;
            }
        }
        prevHeld_ = held;
        return skip;
    }

    // What the prompt shows: nothing while PromptShown() is false; else "hold the button or press it N more times" and
    // a bar filled HoldTicks() of kHoldTicks.
    bool PromptShown() const { return presses_ > 0; }
    int PressesLeft() const { return kPressesToSkip - presses_; }
    int HoldTicks() const { return hold_; }

  private:
    int presses_ = 0;
    int hold_ = 0;
    int idle_ = 0;
    bool armed_ = false;
    bool prevHeld_ = false;
};

} // namespace game
