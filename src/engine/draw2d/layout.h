#pragma once

// The arithmetic of the Blitz3D 2D commands the game uses, with the 960 x 544 Vita screen as the Graphics size (M3
// step 3.5, D-137 Proposed). Plain C++17, header only, no GL: tests/draw2d_port.py is its Python twin and the host
// tests compare both with hand values taken from game.bb.
//
// THE 2D COORDINATE RULE: the game's own 2D code asks GraphicsWidth() and GraphicsHeight() and positions everything
// relative to them (game.bb:385, 747, 895-897, 1846, 5491). The port reports 960 x 544 for them and draws 1 virtual
// pixel = 1 screen pixel, origin top left, with no scaling and no letterboxing. Images are drawn at their stored size
// (the converter already made them for 960 x 544, D-126), text with the baked font's own metrics (D-131). So every
// "(GraphicsWidth() / 2) - k" of the original lands where it does on a 960-wide PC screen, and the original's
// absolute numbers (the fixed -197 of "PAUSED", the fixed -151 of "Can't pause on this floor") keep their meaning.

#include <cstdint>

namespace draw2d {

constexpr int kGraphicsWidth = 960;  // GraphicsWidth()
constexpr int kGraphicsHeight = 544; // GraphicsHeight()

struct Point {
    int x, y;
};

// bbText (bbgraphics.cpp:596-601): C++ int division, which truncates; widths and heights are never negative, so this
// is the floor. `width` is StringWidth(s), `height` FontHeight().
constexpr Point TextOrigin(int width, int height, int x, int y, bool centreX, bool centreY) {
    if (centreX) {
        x -= width / 2;
    }
    if (centreY) {
        y -= height / 2;
    }
    return {x, y};
}

// bbDrawImage (bbgraphics.cpp:806-810) and gxCanvas::blit: the image's handle lands on (x, y), so its top left is at
// (x - handleX, y - handleY). The default handle is (0, 0); bbMidHandle (877-881) sets (width / 2, height / 2) with
// int division.
constexpr Point ImageOrigin(int x, int y, int handleX, int handleY) {
    return {x - handleX, y - handleY};
}
constexpr Point MidHandle(int width, int height) {
    return {width / 2, height / 2};
}

// The idiom of the game for a centred image: DrawImage(img, (GraphicsWidth() / 2) - (ImageWidth(img) / 2),
// (GraphicsHeight() / 2) - (ImageHeight(img) / 2)) (game.bb:385, 747, 4302). Two int divisions, not one: an odd size
// is not centred to the half pixel.
constexpr Point CentredImage(int width, int height) {
    return {(kGraphicsWidth / 2) - (width / 2), (kGraphicsHeight / 2) - (height / 2)};
}

// bbColor / bbClsColor (bbgraphics.cpp:547-549, 567-569): the three arguments are packed without a range check,
// curr_color = (r << 16) | (g << 8) | b, and the canvas then uses bits 16-23, 8-15 and 0-7 of that int. An argument
// outside 0..255 therefore spills into its neighbour (game.bb:897 `Color PauseTimer, PauseTimer, PauseTimer` stays
// below 256 in practice). Unsigned arithmetic gives the same bits as the wrapping shifts of the original.
constexpr std::uint32_t PackColor(int r, int g, int b) {
    return (static_cast<std::uint32_t>(r) << 16) | (static_cast<std::uint32_t>(g) << 8) | static_cast<std::uint32_t>(b);
}
struct Rgb8 {
    std::uint8_t r, g, b;
};
constexpr Rgb8 UnpackColor(std::uint32_t packed) {
    return {static_cast<std::uint8_t>((packed >> 16) & 0xFF), static_cast<std::uint8_t>((packed >> 8) & 0xFF),
            static_cast<std::uint8_t>(packed & 0xFF)};
}

// Display gamma (plan section 8, item 8): post_final computes rgb ^ (1 / gamma). 1.0 is the identity; the setting is
// clamped to a range that keeps the exponent finite.
constexpr float kGammaMin = 0.5f;
constexpr float kGammaMax = 2.5f;
constexpr float InverseGamma(float gamma) {
    return 1.0f / (gamma < kGammaMin ? kGammaMin : (gamma > kGammaMax ? kGammaMax : gamma));
}

// The feedback blur's power (dreamfilter.bb:36, EntityAlpha): a value of 1 or more draws the history fully opaque and 0
// or less not at all (model.cpp:81 skips alpha <= 0), so the power the shader gets is clamped to 0..1. OB-006 passes a
// camera handle (>= 1).
constexpr float BlurShaderPower(float power) {
    return power < 0.0f ? 0.0f : (power > 1.0f ? 1.0f : power);
}

// Vignette (game.bb:663-668): ScaleSprite(Vignette, Max(GraphicWidth / 1240.0, 1.0), Max(GraphicHeight / 960.0 * 0.8,
// 0.8)).
// DEVIATION(D-184, OB-003): the original spells GraphicWidth / GraphicHeight, undeclared variables that are 0, so its
// scale is 1.0 x 0.8 at any resolution; we use the screen's size, GraphicsWidth() / GraphicsHeight(), as the formula
// was meant. At 960 x 544 both Max() still give the minimum, so nothing changes on the Vita.
//
// DEVIATION(D-137): the widening for the 16:9 screen. The original's reference screen is the 800 x 600 of options.ini
// (4:3) and the vignette is meant to reach the screen's edges there, so the horizontal scale is multiplied by (960 /
// 544) / (800 / 600).
constexpr float VignetteBaseX(int graphicsWidth) {
    const float s = static_cast<float>(graphicsWidth) / 1240.0f;
    return s > 1.0f ? s : 1.0f; // Max (game.bb:1874)
}
constexpr float VignetteBaseY(int graphicsHeight) {
    const float s = static_cast<float>(graphicsHeight) / 960.0f * 0.8f;
    return s > 0.8f ? s : 0.8f;
}
constexpr float kVignetteBaseX = VignetteBaseX(kGraphicsWidth);
constexpr float kVignetteBaseY = VignetteBaseY(kGraphicsHeight);
constexpr float kVignetteWiden = (960.0f / 544.0f) / (800.0f / 600.0f);
constexpr float kVignetteScaleX = kVignetteBaseX * kVignetteWiden;
constexpr float kVignetteScaleY = kVignetteBaseY;

// ORIGINAL-BUG(OB-043), fixed: the sprite is a child of the camera at z = 1, sized for CameraZoom 1. ACT_ENDING_2 sets
// CameraZoom 0.5 (game.bb:4223), which halves it on the screen: a black-edged rectangle over half of the view.
// DEVIATION(D-177): below zoom 1 the sprite is scaled by 1 / zoom, so it covers the view as it does at zoom 1. Zoom 1
// and above are left as the original draws them (above 1 the vignette is cropped: game.bb:1205, 4368).
constexpr float VignetteZoomScale(float zoom) {
    return zoom > 0.0f && zoom < 1.0f ? 1.0f / zoom : 1.0f;
}

} // namespace draw2d
