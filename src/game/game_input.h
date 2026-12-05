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
//   KeyDown(12), (13)   - and = in the pause screen: D-pad left and right (held). UNUSED since M6 step 6.5 (D-152): the look
//                       sensitivity is a Settings row; the fields stay for tests/test_stick.py (docs/TODO.md)
//   KeyDown(57) Space   the enter button (D-123): the intro's "SCP done" screen, the death screen's quit, the intro skip
//                       (D-152). Not the pause screen's quit any more: that is the pause menu's Quit item
//   MouseXSpeed/YSpeed  the right stick (look): -1..1 after the dead zone, y positive = down; Run turns it into a
//   virtual
//                       mouse speed (game/player_rules.h LookStickToMouseSpeed)

#include <cstdint>

namespace game {

// Bits of GameInput::stickDirs and ::dpadDirs.
constexpr std::uint8_t kDirForward = 1, kDirBack = 2, kDirLeft = 4, kDirRight = 8;

struct GameInput {
    bool forward = false, back = false, left = false, right = false;
    // Where forward / back / left / right came from (the host's chords need to tell the two apart): the left stick past
    // its press threshold, and the D-pad. forward = stick OR D-pad, as above.
    std::uint8_t stickDirs = 0, dpadDirs = 0;
    bool sprint = false;
    bool interact = false;
    bool pauseHit = false;
    bool sensitivityDown = false, sensitivityUp = false;
    bool quitHeld = false;
    float lookX = 0.0f, lookY = 0.0f;
};

// The D-pad is also the debug chords' key (Select + D-pad). A D-pad direction that was held while Select was held must
// not become a walking key when Select is let go first: it stays suppressed until it is released. `mask` is the host's
// memory of those directions. While Select is held the player stands still (all four directions and the pause-screen
// sensitivity keys read 0); afterwards a suppressed D-pad direction counts only if the stick gives it.
inline void ApplyChordMask(GameInput &g, std::uint8_t &mask, bool selectHeld) {
    if (selectHeld) {
        mask = static_cast<std::uint8_t>(mask | g.dpadDirs);
    } else {
        mask = static_cast<std::uint8_t>(mask & g.dpadDirs); // released directions are free again
    }
    const std::uint8_t dirs =
        selectHeld ? std::uint8_t{0} : static_cast<std::uint8_t>(g.stickDirs | (g.dpadDirs & ~mask));
    g.forward = (dirs & kDirForward) != 0;
    g.back = (dirs & kDirBack) != 0;
    g.left = (dirs & kDirLeft) != 0;
    g.right = (dirs & kDirRight) != 0;
    g.sensitivityDown = g.sensitivityDown && !selectHeld && (mask & kDirLeft) == 0;
    g.sensitivityUp = g.sensitivityUp && !selectHeld && (mask & kDirRight) == 0;
}

} // namespace game
