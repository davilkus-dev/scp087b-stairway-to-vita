#pragma once

// The Blitz3D 2D commands of the game, as a small stateful layer over the painter (M3 step 3.5, D-137 Proposed): Color,
// ClsColor, Cls, SetFont, Text, StringWidth / StringHeight / FontHeight, DrawImage, Rect, GraphicsWidth /
// GraphicsHeight, plus Fade for the full-screen fades and flashes. The state is Blitz's own (current colour, clear
// colour, current font) and belongs to the thread that draws, the render thread; nothing here allocates. The arithmetic
// (centring, handles, colour packing) is in engine/draw2d/layout.h, which the host tests check against hand values from
// game.bb.
//
// Where the original line is: every function names the Blitz command it ports, with the reference file and line.
// Not ported (the game does not use them in a 2D frame): DrawBlock, MaskImage, Plot, Line, Oval, Origin, Viewport. The
// DrawImage colour key (black is transparent, D-124) is in the converted texture, not here.
//
// Texts are UTF-8 and may contain the symbols of the baked HUD font (core/string_table.h). Black text (Color 0,0,0)
// comes out as RGB (0, 0, 16) like Blitz's font renderer (ui_text.frag, D-131 item 7).

#include "engine/draw2d/layout.h"
#include "engine/render/font.h"
#include "engine/render/painter.h"
#include "engine/render/texture.h"

#include <cstdint>

namespace draw2d {

// Colour 255 255 255, ClsColor 0 0 0, no font. Call at the start of a 2D scene; Begin2d sets the GL states.
void Reset();
void Begin2d();

// bbGraphicsWidth / bbGraphicsHeight (bbgraphics.cpp:527-533): 960 and 544.
inline int GraphicsWidth() {
    return kGraphicsWidth;
}
inline int GraphicsHeight() {
    return kGraphicsHeight;
}

void SetFont(const render::Font *font); // bbSetFont (bbgraphics.cpp:571)
void Color(int r, int g, int b);        // bbColor (547)
void ClsColor(int r, int g, int b);     // bbClsColor (567)
std::uint32_t CurrentColor();           // the packed int Blitz keeps (curr_color)
void Cls();                             // bbCls (576): the whole target in the ClsColor
int StringWidth(const char *text);      // bbStringWidth (635)
int StringHeight(const char *text);     // bbStringHeight (640)
int FontHeight();                       // bbFontHeight (631)
// bbText (596-601). Returns nothing, like Blitz.
void Text(int x, int y, const char *text, bool centreX = false, bool centreY = false);
// bbDrawImage (806-810) with the image's handle: top left by default, MidHandle with `midHandle`. The image is drawn at
// its stored size.
void DrawImage(const render::Texture &image, int x, int y, bool midHandle = false);
int ImageWidth(const render::Texture &image);  // bbImageWidth (887)
int ImageHeight(const render::Texture &image); // bbImageHeight (892)
// bbRect (588-590), gxCanvas::rect (gxcanvas.cpp:365-390): a filled rectangle, or its 1 pixel outline.
void Rect(int x, int y, int width, int height, bool solid);

// Not a Blitz command: a full-screen rectangle of colour (r, g, b: 0..255) with `alpha` 0..1, drawn through fx_fade.
// Fades to black, flashes and the pause dimmer use it; the game decides when and how strong.
void Fade(int r, int g, int b, float alpha);

} // namespace draw2d
