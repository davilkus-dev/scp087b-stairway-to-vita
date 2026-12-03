#pragma once

// DEBUG ONLY: the pad input of the debug scenes, as main.cpp maps it from the Vita's buttons (M3 step 3.3).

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
    std::uint32_t pressed = 0;  // TestButton bits that went down since the previous tick
    float moveX = 0, moveY = 0; // left stick, -1..1, y positive = stick down
    float lookX = 0, lookY = 0; // right stick
    bool lHeld = false, rHeld = false;
};

} // namespace debug
