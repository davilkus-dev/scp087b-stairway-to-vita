#pragma once

// A small immediate-mode painter over the 2D programs: images through ui_2d and text through ui_text. The 3D world is
// drawn by SceneRenderer (scene_renderer.h, M3 step 3.3); this painter is for the 2D overlay (debug texts, M3 step 3.5
// fades and overlays). vitaGL calls live in painter.cpp (rule 8).
//
// Draw calls (D-189): a picture or a rectangle is one call each. Text is one call per string, or, while a TextBatch
// lives, one call for all the strings that follow each other with the same font and colour. Nothing is ever reordered.
//
// Uses client-side vertex arrays for 2D quads (vitaGL copies them into its own per-draw temporary memory at the draw
// call), so the painter allocates nothing; the glyph quads wait in one fixed array (kMaxBatchGlyphs). Render thread
// only. Needs vitaGL initialised, the shader registry loaded.

#include "engine/render/font.h"
#include "engine/render/resource_set.h"
#include "engine/render/texture.h"

namespace painter {

constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 544;

struct Color {
    float r, g, b, a;
};

// The glyph quads one text draw call holds at most. A longer run is drawn in several calls; no letter is dropped.
constexpr unsigned kMaxBatchGlyphs = 1024;

// While one lives, DrawText collects its glyph quads instead of drawing them at once: they are drawn when a string with
// another font or colour follows, before any other painter call, when the array is full, and when the outermost
// TextBatch ends. So the order on screen is the order of the calls. Inside one, change GL state (blend, target,
// viewport) only through the painter.
class TextBatch {
  public:
    TextBatch();
    ~TextBatch();
    TextBatch(const TextBatch &) = delete;
    TextBatch &operator=(const TextBatch &) = delete;
};

// The 2D draw calls the painter has made since the start (wraps around); the per-frame number is a difference.
unsigned DrawCalls();

// True if the programs the painter needs were loaded (shader_registry::Load succeeded for them).
bool Ready();

// --- 2D, 960 x 544 virtual pixels, origin top left ---------------------------------------------------
void Begin2d();
// Image at (x, y); width and height 0 mean the texture's own size (a native-size copy).
void DrawImage(const render::Texture &texture, float x, float y, float width = 0.0f, float height = 0.0f,
               const Color &tint = {1.0f, 1.0f, 1.0f, 1.0f});
// D-170: the same, drawn through the post_final program, so the picture gets the display gamma rgb ^ inverseGamma
// (1 / gamma; draw2d::InverseGamma). Fully opaque. The 2D layer is drawn after post_final and is not touched by the
// display gamma otherwise (D-137 item 4); only a picture that exists to show the gamma is drawn this way.
void DrawImageGamma(const render::Texture &texture, float x, float y, float width, float height, float inverseGamma);
// Clears the bound target's colour buffer (Blitz Cls).
void Clear(const Color &color);
// A solid rectangle (fx_fade: colour x alpha, blended with the engine's SRC_ALPHA / ONE_MINUS_SRC_ALPHA). Fades,
// flashes and Blitz's filled Rect use it.
void FillRect(float x, float y, float width, float height, const Color &color);
// Text as Blitz Text(): the pen starts at x, the line top is y. The text is UTF-8 (core/utf8.h). Returns the string
// width in pixels.
int DrawText(const render::Font &font, const char *text, int x, int y, const Color &color);

} // namespace painter
