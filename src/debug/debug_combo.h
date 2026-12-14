#pragma once

// THE BUTTON COMBINATIONS of the debug menu (M6 step 6.3, D-146 item 5, D-148 item 5, D-153; the owner's choice, 2026-12-05; the third
// one is a post-port tool shortcut). They are the ONLY place that names them: changing a combination is a change to one constant below.
//
//   ENABLE   four buttons HELD together: L + D-pad Down + Triangle + Square. On the tick the fourth goes down, debug mode is
//            on and the debug menu opens (with debug mode already on and the menu closed, the same hold opens it again).
//   DISABLE  two buttons held together: Select + Start. Debug mode is off and everything it showed or changed is back to
//            normal. Only read while debug mode is on: with it off nothing in the game reads Select, and Start is the pause.
//   ANISO    two buttons held together: Select + Square (post-port batch 2, D-172, owner request 2026-12-14). Only read while debug
//            mode is on: cycles the debug anisotropy mode none -> 2 -> 3 -> none of the treated textures' min filter (the same choice
//            is an entry of the menu's Test views page). Select is read nowhere else (nothing in the game, and in debug mode only
//            as half of DISABLE), Square is used by neither the game nor the menus; neither is a combination of the system or of the
//            overlays named above (PSVShell Select + L + Up / Down, L + R, Select + R, L + R + Start / Select, Start + Square).
//            It shares Select with DISABLE and Square with ENABLE, but is a subset of neither and contains neither.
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
constexpr std::uint32_t kAnisoCombo = kButtonSelect | kButtonSquare;

// Names for the log and the hints (the symbols of the menu font need the string table, which the developer menus do not use).
constexpr const char *kEnableComboText = "L + D-pad Down + Triangle + Square";
constexpr const char *kDisableComboText = "Select + Start";
constexpr const char *kAnisoComboText = "Select + Square";

enum class ComboEvent : std::uint8_t { None, Enable, Disable, Anisotropy };

// Edge detector: an event fires on the tick on which every button of a combination is down and they were not all down on the
// tick before. Holding on does not repeat; letting one go and pressing it again does.
class ComboWatcher {
  public:
    // One tick. `debugOn`: the disable and the anisotropy combinations are only read while debug mode is on. Disable wins if edges
    // meet, then Enable, then Anisotropy.
    ComboEvent Update(std::uint32_t held, bool debugOn) {
        const bool enableNow = (held & kEnableCombo) == kEnableCombo;
        const bool disableNow = (held & kDisableCombo) == kDisableCombo;
        const bool anisoNow = (held & kAnisoCombo) == kAnisoCombo;
        const bool enableEdge = enableNow && !enableWas_;
        const bool disableEdge = disableNow && !disableWas_;
        const bool anisoEdge = anisoNow && !anisoWas_;
        enableWas_ = enableNow;
        disableWas_ = disableNow;
        anisoWas_ = anisoNow;
        if (disableEdge && debugOn) {
            return ComboEvent::Disable;
        }
        if (enableEdge) {
            return ComboEvent::Enable;
        }
        if (anisoEdge && debugOn) {
            return ComboEvent::Anisotropy;
        }
        return ComboEvent::None;
    }
    // The app came back from a suspend: what was held before is not known any more.
    void Reset() { enableWas_ = disableWas_ = anisoWas_ = false; }

  private:
    bool enableWas_ = false, disableWas_ = false, anisoWas_ = false;
};

} // namespace debug
