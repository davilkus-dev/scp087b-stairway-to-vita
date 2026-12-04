#pragma once

// What the 2D side of the original's blocking loops shows (M5 step 5.4): the original draws with `Cls`, `DrawImage`,
// `Text` and `Flip` inside its loops (the intro, the credits), and what was last flipped stays on the screen. The run
// keeps that as one small value; the render thread draws it over the world (game/run_overlay.cpp, the pictures and the
// string table are the overlay's). Plain data, no pointers.

#include <cstdint>

namespace game {

enum class ScreenKind : std::uint8_t {
    World, // the 3D world (RenderWorld); `blackAlpha` of it is covered by a black history (see below)
    Black, // Cls : Flip
    Logo,  // the scplogo.png picture (game.bb:4302, 4320)
    Text,  // black with one centred text (game.bb:4336, 4348): `textId`, in the grey `grey`
    Done,  // the "SCP done" picture with its prompt (game.bb:746-748)
    Intro, // intro picture `image` 0..4 (game.bb:769, 781)
};

constexpr int kTextCreatedBy = 1; // "Created by JackFastGame"
constexpr int kTextThankYou = 2;  // "Thank you for playing"

struct ScreenState {
    ScreenKind kind = ScreenKind::World;
    std::uint8_t image = 0;  // Intro: the picture 0..4
    std::uint8_t textId = 0; // Text: kTextCreatedBy or kTextThankYou
    int grey = 255;          // Text: the `Color` of the text (r = g = b)
    // UpdateBlur(power) after a Cls and before RenderWorld copies a BLACK back buffer into the blur history, and the
    // history is then drawn over the world with alpha `power` (game.bb:4311-4314, dreamfilter.bb:35-38): a black cover
    // of that alpha (1 for the camera handle of OB-006). 0 = none.
    float blackAlpha = 0.0f;
    bool operator==(const ScreenState &o) const {
        return kind == o.kind && image == o.image && textId == o.textId && grey == o.grey && blackAlpha == o.blackAlpha;
    }
    bool operator!=(const ScreenState &o) const { return !(*this == o); }
};

} // namespace game
