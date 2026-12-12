#pragma once

// The floor-number sign of CreateFloor (M3 step 3.6, D-138, plan section 10). Ported from game.bb with its line numbers
// (original source after iconv -f cp1252 and stripping CR). Game layer: plain C++ over the scene graph, no GL. NO
// random numbers: which text a floor shows (game.bb:2058-2096, Rand calls and all) is M5; here a text is a parameter.
//
// What the original does for a floor n (CreateFloor, game.bb:2042-2119), after the room:
//   If floornum = 0 Or floornum = 140 Then Return                       no sign on these two floors (2056)
//   FloorNumberTexture(n) = CreateTexture(512, 512)                    a canvas per floor, flags 0: no mip chain (2098)
//   room\sign = CreateCube() : ScaleEntity room\sign, 0.25, 0.25, 0.25 (2100-2101)
//   Cls : DrawImage sign, 0, 0 : Color 0, 0, 0                         sign.jpg (512 x 512) fills the whole canvas
//   (2103-2105) Text(256, 256, number, True, True)                                 the floor's text, black, Pretext 128
//   (2107) CopyRect(0, 0, 512, 512, 0, 0, BackBuffer(), TextureBuffer(FloorNumberTexture(n))) (2109) EntityTexture
//   room\sign, FloorNumberTexture(n)                     (2111) PositionEntity room\sign, ... (2113-2117,
//   floor_placement.h PlaceSign)
// The port makes one shared texture (the sign.jpg entry) and keeps the text as a glyph list of the Pretext atlas
// (engine/draw2d/canvas_text.h): per floor one cube entity scaled 0.25 and 12 glyphs at most, nothing per frame.

#include "engine/assets/font_entry.h"
#include "engine/draw2d/canvas_text.h"
#include "engine/scene/scene.h"

namespace render {
struct Mesh;
struct Font;
} // namespace render

namespace game {

constexpr int kSignCanvasSize =
    512;                        // game.bb:2098 CreateTexture(512, 512); sign.jpg is 512 x 512 (assets: GFX/sign.jpg)
constexpr int kSignTextX = 256; // game.bb:2107 Text(256, 256, number, True, True)
constexpr int kSignTextY = 256;

// The flags of the sign texture in the pack's entry vocabulary (assets::kTexFlag*): colour (1) and mips (8).
// The original's canvas, CreateTexture(512, 512) with the default flags 0 (bbblitz3d.cpp:1987 `%flags=0`; Texture::
// Texture(w, h, flags, cnt) adds only CANVAS_TEXTURE, texture.cpp:91-95; the RGB|MIPMAP filter that blitz3d_open
// installs, bbblitz3d.cpp:1938, is applied by filterFile to texture FILES only, texture.cpp:21-30, 79-91), has no mip
// chain, so its signs shimmer at a distance (D-138 item 3). DEVIATION(D-162, owner request 2026-12-12): the sign
// texture and the glyph atlas are sampled trilinear (D-138's option); the MIPMAP flag below is what tells the renderer
// to use the chain the shared texture stores instead of level 0 only.
constexpr std::uint16_t kSignTextureFlags = 1 | 8;

// Text(256, 256, text, True, True) on the 512 x 512 canvas (game.bb:2107, 2850), as glyphs of `font` (the Pretext 128
// entry): `out.font` is NOT set (the caller owns the pointer). Returns the number of glyphs.
int LayoutSignText(const assets::FontView &font, const char *text, draw2d::CanvasText &out);

// What CreateFloorSign needs.
struct SignResources {
    const render::Mesh *cube = nullptr;           // render::CreateCubeMesh
    scene::TextureId texture = scene::kNoTexture; // the shared sign.jpg, scene.AddTexture(gpu, kSignTextureFlags)
    const render::Font *font = nullptr;           // gfx/pretext.ttf.f128
    bool Ready() const { return cube != nullptr && texture != scene::kNoTexture && font != nullptr; }
};

// game.bb:2100-2101, 2111, 2113-2117: CreateCube, ScaleEntity 0.25, EntityTexture, PositionEntity (PlaceSign). The
// glyph list `text` (laid out by LayoutSignText) must outlive the entity; the scene copies it at every Publish. Returns
// kNoEntity for floors 0 and 140 and when the pool is full.
scene::EntityId CreateFloorSign(scene::Scene &scene, const SignResources &resources, int floornum,
                                const draw2d::CanvasText *text);

} // namespace game
