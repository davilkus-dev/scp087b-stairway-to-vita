#pragma once

// What the original's main loop reads from the keyboard and the mouse each tick (docs/SOURCE_MAP.md "Input actually
// read by the solo game"), already converted from the Vita pad by the caller (main.cpp with platform/stick.h; D-105,
// D-142). Plain C++. One of these per 60 Hz tick.
//
//   KeyDown(17) W, KeyDown(31) S, KeyDown(30) A, KeyDown(32) D   forward / back / left / right: the left stick (eight
//                       sectors of 45 degrees, platform/stick.h) or the D-pad. The arrows (200, 208, 203, 205) are
//                       never set: the expressions of game.bb:1042 and 1139 are evaluated with them 0.
//   KeyDown(42)         sprint: L, or L3 on a PS TV
//   MouseDown(1)        interact: R or Cross (held)
//   KeyHit(1) Esc       pause: Start went down since the previous tick
//   KeyDown(12), (13)   - and = in the pause screen: D-pad left and right (held)
//   KeyDown(57) Space   quit in the pause screen: the system's enter button (D-123)
//   MouseXSpeed/YSpeed  the right stick (look): -1..1 after the dead zone, y positive = down; Run turns it into a
//   virtual
//                       mouse speed (game/player_rules.h LookStickToMouseSpeed)

namespace game {

struct GameInput {
    bool forward = false, back = false, left = false, right = false;
    bool sprint = false;
    bool interact = false;
    bool pauseHit = false;
    bool sensitivityDown = false, sensitivityUp = false;
    bool quitHeld = false;
    float lookX = 0.0f, lookY = 0.0f;
};

} // namespace game
