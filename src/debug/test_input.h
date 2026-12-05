#pragma once

// DEBUG ONLY: the pad input of the debug scenes, as main.cpp maps it from the Vita's buttons (M3 step 3.3).

#include "game/game_input.h"

#include <cstdint>

namespace debug {

enum TestButton : std::uint32_t {
    kButtonCross = 1u << 0,
    kButtonCircle = 1u << 1,
    kButtonTriangle = 1u << 2,
    kButtonSquare = 1u << 3,
    kButtonUp = 1u << 4,
    kButtonDown = 1u << 5,
    kButtonLeft = 1u << 6,
    kButtonRight = 1u << 7,
    kButtonSelect = 1u << 8,
    kButtonStart = 1u << 9
};

struct TestInput {
    std::uint32_t pressed = 0; // TestButton bits that went down since the previous tick
    std::uint32_t held = 0;    // TestButton bits that are down now (M6 step 6.3: the debug menu's two combinations are read from it, debug/debug_combo.h)
    // The sticks AFTER the fixed dead zone of platform/stick.h (M5 step 5.1: the debug scenes have no dead zone of
    // their own any more), -1..1, y positive = stick down.
    float moveX = 0, moveY = 0; // left stick
    float lookX = 0, lookY = 0; // right stick
    // The sticks' raw bytes (0..255, centre 128) as SceCtrlData reports them, for the diagnostics (console finding of
    // 2026-12-03): the debug lines and the INPUT line of the log.
    std::uint8_t rawLX = 128, rawLY = 128, rawRX = 128, rawRY = 128;
    bool lHeld = false, rHeld = false;
    // The same pad as the original's keys and mouse (game/game_input.h), for the game's own tick.
    game::GameInput game;
};

} // namespace debug
