#pragma once

// A small immediate-mode painter over the 8 baked programs, used by the M3 step 3.2 debug screens to
// look at loaded resources: 2D images and text through ui_2d / ui_text, and a static mesh through
// world_ffp / world_ffp_lm. It is NOT the renderer of M3 step 3.3 (no scene graph, no state cache,
// no fog, no texture matrices, no sort): one call, one draw. vitaGL calls live in painter.cpp (rule 8).
//
// Uses client-side vertex arrays for 2D quads (vitaGL copies them into its own per-draw temporary
// memory), so the painter allocates nothing itself. Needs vitaGL initialised, the shader registry loaded.

#include "core/mat4.h"
#include "engine/render/font.h"
#include "engine/render/mesh.h"
#include "engine/render/resource_set.h"
#include "engine/render/texture.h"

namespace painter {

constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 544;

struct Color {
    float r, g, b, a;
};

// True if the programs the painter needs were loaded (shader_registry::Load succeeded for them).
bool Ready();

void BeginFrame(float r, float g, float b); // clears colour and depth
void Present();                             // vglSwapBuffers

// --- 2D, 960 x 544 virtual pixels, origin top left ---------------------------------------------------
void Begin2d();
// Image at (x, y); width and height 0 mean the texture's own size (a native-size copy).
void DrawImage(const render::Texture &texture, float x, float y, float width = 0.0f, float height = 0.0f,
               const Color &tint = {1.0f, 1.0f, 1.0f, 1.0f});
// The whole A8 atlas of a font as one quad (coverage in the alpha channel, through ui_text), for looking at it.
void DrawFontAtlas(const render::Font &font, float x, float y, float width, float height, const Color &color);
// Text as Blitz Text(): the pen starts at x, the line top is y. Returns the string width in pixels.
int DrawText(const render::Font &font, const char *text, int x, int y, const Color &color);

// --- 3D ---------------------------------------------------------------------------------------------------
struct MeshDrawStats {
    unsigned surfacesDrawn = 0;
    unsigned surfacesSkipped = 0; // no texture, unknown texture blend, or program missing
    unsigned triangles = 0;
};
void BeginWorld(bool cullBackFaces); // depth test on, blending off, front faces clockwise (Blitz / D3D)
MeshDrawStats DrawMesh(const render::Mesh &mesh, const render::ResourceSet &set, const core::Mat4 &mvp);

} // namespace painter
