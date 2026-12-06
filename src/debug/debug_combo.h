#pragma once

// THE TWO BUTTON COMBINATIONS of the debug menu (M6 step 6.3, D-146 item 5, D-148 item 5, D-153; the owner's choice, 2026-12-05). They
// are the ONLY place that names them: changing a combination is a change to one of the two constants below.
//
//   ENABLE   four buttons HELD together: L + D-pad Down + Triangle + Square. On the tick the fourth goes down, debug mode is
//            on and the debug menu opens (with debug mode already on and the menu closed, the same hold opens it again).
//   DISABLE  two buttons held together: Select + Start. Debug mode is off and everything it showed or changed is back to
//            normal. Only read while debug mode is on: with it off nothing in the game reads Select, and Start is the pause.
//
// Why these (D-153): the game's own controls (D-105) are L (sprint), R / Cross (interact), Start (pause), the sticks and the D-pad
// (move); Triangle and Square are not used by the game or by the menus (which read the D-pad, the left stick, Cross / Circle and
// Start), and never both at once. The two sets share no button, so a hold of one is never a hold of the other. Neither set
// is a combination of the system or of the common Vita overlays that the owner named (PSVShell Select + L + Up / Down) or that
// were found (L + R, L + R + Start / Select, Select + R, Start + Square).
//
// Plain C++ (no Vita header): the masks are the TestButton bits of debug/test_input.h, plus the two shoulders that
// TestInput carries as booleans.

#include "debug/test_input.h"

#include <cstdint>

namespace debug {

// The shoulders as bits next to TestButton's (main.cpp never sets these two in `held`; HeldMask adds them).
constexpr std::uint32_t kComboL = 1u << 10;
constexpr std::uint32_t kComboR = 1u << 11;

// The pad as one mask: TestInput::held (the ten buttons of TestButton) plus L and R.
constexpr std::uint32_t HeldMask(const TestInput &in) {
    return in.held | (in.lHeld ? kComboL : 0u) | (in.rHeld ? kComboR : 0u);
}

// --- the two combinations: change them here, nowhere else
constexpr std::uint32_t kEnableCombo = kComboL | kButtonDown | kButtonTriangle | kButtonSquare;
constexpr std::uint32_t kDisableCombo = kButtonSelect | kButtonStart;

// Names for the log and the hints (the symbols of the menu font need the string table, which the developer menus do not use).
constexpr const char *kEnableComboText = "L + D-pad Down + Triangle + Square";
constexpr const char *kDisableComboText = "Select + Start";

enum class ComboEvent : std::uint8_t { None, Enable, Disable };

// Edge detector: an event fires on the tick on which every button of a combination is down and they were not all down on the
// tick before. Holding on does not repeat; letting one go and pressing it again does.
class ComboWatcher {
  public:
    // One tick. `debugOn`: the disable combination is only read while debug mode is on. Disable wins if both edges meet.
    ComboEvent Update(std::uint32_t held, bool debugOn) {
        const bool enableNow = (held & kEnableCombo) == kEnableCombo;
        const bool disableNow = (held & kDisableCombo) == kDisableCombo;
        const bool enableEdge = enableNow && !enableWas_;
        const bool disableEdge = disableNow && !disableWas_;
        enableWas_ = enableNow;
        disableWas_ = disableNow;
        if (disableEdge && debugOn) {
            return ComboEvent::Disable;
        }
        if (enableEdge) {
            return ComboEvent::Enable;
        }
        return ComboEvent::None;
    }
    // The app came back from a suspend: what was held before is not known any more.
    void Reset() { enableWas_ = disableWas_ = false; }

  private:
    bool enableWas_ = false, disableWas_ = false;
};

} // namespace debug
