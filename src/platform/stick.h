#pragma once

// The analogue sticks of the Vita as the game reads them (M5 step 5.1, owner's rule of 2026-12-03, docs/TODO.md "Stick
// dead zone", D-142). Plain C++ (no <psp2> headers) so that the maths is tested on the host. ONE place for both sticks:
// the left stick (movement) and the right stick (look) both go through ApplyStickDeadZone, and nothing else in the
// product reads the raw bytes.
//
// The dead zone is FIXED: always on, not configurable (no setting, no save field). It has two parts, both radial (the
// stick's distance from the centre, not each axis alone, so a diagonal is not cut and a drifting axis is not stuck):
//   inner  kStickInnerDeadZone = 0.12 of the full travel: below it the stick reads exactly zero (a drifting or worn
//          stick at rest);
//   outer  kStickOuterDeadZone = 0.05: from 0.95 of the travel up the stick reads full deflection (a worn stick that no
//          longer reaches the rim still gives full input).
// Between the two the output grows linearly from 0 to 1 (the direction is kept), so there is no jump at the inner edge.
// Raw bytes are 0..255 with the centre at 128 (what SceCtrlData reports); the axis is (raw - 128) / 128, so -1.0 ..
// 0.992.
//
// The movement keys have a THIRD fixed number, the press threshold (console finding of 2026-12-03, D-142 item 5): the
// original reads keys, so a direction is pressed or not, and a stick that rests a little off the centre (drift of 0.12
// to 0.3 of the travel is common) must not hold a key down. A direction counts as pressed only when the dead-zoned
// magnitude is at least kMovePressThreshold (0.40 of the remaining travel = 0.45 of the raw travel). The look stick
// does not use it: its analogue curve is unchanged.

#include <cmath>
#include <cstdint>

namespace platform {

constexpr float kStickCenter = 128.0f;
constexpr float kStickInnerDeadZone = 0.12f;
constexpr float kStickOuterDeadZone = 0.05f;
// Press threshold of the movement directions, on the dead-zoned magnitude (0..1). Raw travel r gives (r - 0.12) / 0.83,
// so 0.40 is r = 0.452: a stick resting anywhere inside 0.45 of the travel never moves the player; half travel (0.458)
// and more does.
constexpr float kMovePressThreshold = 0.40f;

// -1..1 per axis, y POSITIVE = stick pushed down (Vita convention), magnitude 0..1 after the dead zone.
struct StickValue {
    float x = 0, y = 0;
    float magnitude() const { return std::sqrt(x * x + y * y); }
    bool active() const { return x != 0.0f || y != 0.0f; }
};

inline StickValue ApplyStickDeadZone(std::uint8_t rawX, std::uint8_t rawY) {
    const float x = (static_cast<float>(rawX) - kStickCenter) / kStickCenter;
    const float y = (static_cast<float>(rawY) - kStickCenter) / kStickCenter;
    const float r = std::sqrt(x * x + y * y);
    if (r <= kStickInnerDeadZone) {
        return {};
    }
    constexpr float kFull = 1.0f - kStickOuterDeadZone;
    float scaled = (r - kStickInnerDeadZone) / (kFull - kStickInnerDeadZone);
    if (scaled > 1.0f) {
        scaled = 1.0f;
    }
    const float k = scaled / r;
    return {x * k, y * k};
}

// The four directions of the original's WASD keys (KeyDown 17 / 31 / 30 / 32) from the left stick: the stick's
// direction falls into one of eight sectors of 45 degrees centred on the axes and the diagonals (plan 17): within 22.5
// degrees of an axis only that direction counts, in a diagonal sector both do. The speed never scales with the tilt: a
// direction is pressed or not (the original reads keys), and only once the dead-zoned magnitude has reached
// kMovePressThreshold. The sectors are tested on the dead-zoned direction.
struct Directions {
    bool forward = false, back = false, left = false, right = false;
};

constexpr float kSector = 0.38268343f; // sin(22.5 degrees)

inline Directions DirectionsFromStick(const StickValue &s) {
    Directions d;
    const float r = s.magnitude();
    if (r == 0.0f || r < kMovePressThreshold) {
        return d;
    }
    const float ux = s.x / r, uy = s.y / r;
    d.forward = uy < -kSector;
    d.back = uy > kSector;
    d.left = ux < -kSector;
    d.right = ux > kSector;
    return d;
}

} // namespace platform
