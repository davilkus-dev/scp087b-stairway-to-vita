#pragma once

// Text that Blitz draws onto a texture canvas, kept as glyph quads (M3 step 3.6, D-138, plan section 10). The original
// makes each floor sign by `Cls`, `DrawImage sign, 0, 0`, `Color 0,0,0`, `Text(256, 256, number, True, True)` on the
// 512 x 512 back buffer and `CopyRect` into a texture (game.bb:2100-2111): the glyphs end up baked into the canvas. The
// port keeps one shared sign texture and one glyph atlas instead (208 canvases of 1 MiB each do not fit a Vita):
//   LayoutCanvasText    the glyph list of one text, exactly the places Text puts the glyphs on the canvas
//   BuildCubeGlyphQuads quads for the faces of a CreateCube model (core/blitz_cube.h) that face the camera, in the
//                       model's space, coplanar with the face, mapped through the cube's own UVs
// The renderer draws the quads right after the cube with the sign_text program (render/scene_renderer.cpp).
//
// Engine code with no game knowledge (D-012): which text goes on which canvas is the game's business
// (game/floor_sign.h). Plain C++17 over assets::FontView, no GL. Python twin of the rules: tests/signs_port.py.

#include "engine/assets/font_entry.h"

#include <cstdint>

namespace render {
struct Font;
}

namespace draw2d {

constexpr int kCanvasTextMaxGlyphs = 12; // the longest text of the game is 10 characters (game.bb:2077, "b hin  y  ")

// One drawn glyph: its ink rectangle on the canvas (top left x, y, size w x h, pixels, y down) and the rectangle of the
// glyph in the font's atlas (ax, ay = top left, the same w x h). The rectangle may reach beyond the canvas: a long text
// is wider than 512 pixels and Blitz clips it at the copy. ClipGlyph cuts it.
struct CanvasGlyph {
    std::int16_t x = 0, y = 0;
    std::uint16_t w = 0, h = 0;
    std::uint16_t ax = 0, ay = 0;
};

struct CanvasText {
    const render::Font *font = nullptr; // the font of the glyphs (its atlas is what the quads sample)
    std::uint16_t canvasWidth = 0, canvasHeight = 0;
    std::uint8_t count = 0; // glyphs in use (the blanks of the text have none)
    bool truncated = false; // the text had more drawable glyphs than kCanvasTextMaxGlyphs
    CanvasGlyph glyphs[kCanvasTextMaxGlyphs];
};

// Lays `text` (UTF-8) out as Text(x, y, text, centreX, centreY) does on a canvas of canvasWidth x canvasHeight
// (bbText, bbgraphics.cpp:596-601, with the widths and the line height of `font`, D-131): origin = (x - StringWidth /
// 2, y - FontHeight / 2) with C integer division when centred; for each character the pen is at the origin plus the
// advances so far, the glyph's ink at (pen + xoff, origin.y + yoff). Characters without ink (the space) only advance
// the pen; a glyph that lies wholly outside the canvas is dropped. Clears `out.count` first; `out.font` is not touched.
// Returns the number of glyphs stored.
int LayoutCanvasText(const assets::FontView &font, const char *text, int x, int y, bool centreX, bool centreY,
                     int canvasWidth, int canvasHeight, CanvasText &out);

// The part of `g` that lies inside the canvas: canvas rectangle [x0, x1) x [y0, y1) and the atlas position (ax, ay) of
// its top left. False if nothing is left.
struct ClippedGlyph {
    int x0, y0, x1, y1;
    int ax, ay;
};
bool ClipGlyph(const CanvasGlyph &g, int canvasWidth, int canvasHeight, ClippedGlyph &out);

// A glyph quad is the glyph's rectangle grown by this many canvas texels on every side (then clipped to the canvas):
// the original samples a baked canvas with bilinear filtering, so the texel row next to the ink is already partly
// inked, and a quad that stopped at the ink would cut that half texel. The font's atlas keeps at least this many empty
// texels around every glyph (tools/assets/fonts.py: margin 8 for Pretext), so the grown quad reads only zero coverage
// there.
constexpr int kGlyphQuadMargin = 1;

// One vertex of a glyph quad: a position in the cube's model space and the atlas coordinate (0..1, v = 0 the top row).
struct GlyphVertex {
    float x, y, z, u, v;
};
// A cube face faces the camera when the camera is outside its plane: dot(normal, camera) > 1 for the cube from -1 to 1.
constexpr unsigned kMaxVisibleFaces = 3;
constexpr unsigned kMaxGlyphVertices = kMaxVisibleFaces * kCanvasTextMaxGlyphs * 6;

// Builds the triangles (6 vertices per glyph and visible face, in the winding of the face) for the camera at
// `cameraLocal` (the camera position in the cube's model space). Returns the vertex count (a multiple of 6), at most
// `capacity`. The texel (px, py) of the canvas is on the face at the face's vertex 0 + (px / canvasWidth) * (vertex 1 -
// vertex 0) + (py / canvasHeight) * (vertex 3 - vertex 0): the face's UVs of core/blitz_cube.h are exactly (0,0),
// (1,0), (1,1), (0,1). `atlasWidth` and `atlasHeight` turn atlas pixels into coordinates.
unsigned BuildCubeGlyphQuads(const CanvasText &text, unsigned atlasWidth, unsigned atlasHeight,
                             const float (&cameraLocal)[3], GlyphVertex *out, unsigned capacity);

} // namespace draw2d
