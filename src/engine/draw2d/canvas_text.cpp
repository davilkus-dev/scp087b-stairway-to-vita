#include "engine/draw2d/canvas_text.h"

#include "core/blitz_cube.h"
#include "core/utf8.h"
#include "engine/draw2d/layout.h"

#include <cstring>

namespace draw2d {

int LayoutCanvasText(const assets::FontView &font, const char *text, int x, int y, bool centreX, bool centreY,
                     int canvasWidth, int canvasHeight, CanvasText &out) {
    out.count = 0;
    out.truncated = false;
    out.canvasWidth = static_cast<std::uint16_t>(canvasWidth);
    out.canvasHeight = static_cast<std::uint16_t>(canvasHeight);
    const std::size_t length = std::strlen(text);
    const Point origin = TextOrigin(font.StringWidth(text, length), font.cellHeight, x, y, centreX, centreY);
    int pen = origin.x;
    for (std::size_t i = 0; i < length;) {
        const assets::FontGlyph g = font.Find(core::DecodeUtf8(text, length, i));
        if (g.w != 0 && g.h != 0) {
            const int gx = pen + g.xoff;
            const int gy = origin.y + g.yoff;
            CanvasGlyph c;
            c.x = static_cast<std::int16_t>(gx);
            c.y = static_cast<std::int16_t>(gy);
            c.w = g.w;
            c.h = g.h;
            c.ax = g.x;
            c.ay = g.y;
            ClippedGlyph clipped;
            if (ClipGlyph(c, canvasWidth, canvasHeight, clipped)) {
                if (out.count < kCanvasTextMaxGlyphs) {
                    out.glyphs[out.count++] = c;
                } else {
                    out.truncated = true;
                }
            }
        }
        pen += g.advance;
    }
    return out.count;
}

bool ClipGlyph(const CanvasGlyph &g, int canvasWidth, int canvasHeight, ClippedGlyph &out) {
    int x0 = g.x, y0 = g.y, x1 = g.x + g.w, y1 = g.y + g.h;
    int ax = g.ax, ay = g.ay;
    if (x0 < 0) {
        ax -= x0;
        x0 = 0;
    }
    if (y0 < 0) {
        ay -= y0;
        y0 = 0;
    }
    if (x1 > canvasWidth) {
        x1 = canvasWidth;
    }
    if (y1 > canvasHeight) {
        y1 = canvasHeight;
    }
    if (x0 >= x1 || y0 >= y1) {
        return false;
    }
    out = {x0, y0, x1, y1, ax, ay};
    return true;
}

unsigned BuildCubeGlyphQuads(const CanvasText &text, unsigned atlasWidth, unsigned atlasHeight,
                             const float (&cameraLocal)[3], GlyphVertex *out, unsigned capacity) {
    namespace cube = core::blitz_cube;
    unsigned count = 0;
    if (text.count == 0 || text.canvasWidth == 0 || text.canvasHeight == 0 || atlasWidth == 0 || atlasHeight == 0) {
        return 0;
    }
    const float invCanvasW = 1.0f / static_cast<float>(text.canvasWidth);
    const float invCanvasH = 1.0f / static_cast<float>(text.canvasHeight);
    const float invAtlasW = 1.0f / static_cast<float>(atlasWidth);
    const float invAtlasH = 1.0f / static_cast<float>(atlasHeight);
    for (int face = 0; face < cube::kFaceCount; ++face) {
        const float *n = cube::kNormals[face];
        const float facing = n[0] * cameraLocal[0] + n[1] * cameraLocal[1] + n[2] * cameraLocal[2];
        if (!(facing > 1.0f)) { // the camera is on or behind the plane of this face (the cube is -1..+1)
            continue;
        }
        float c0[3], du[3], dv[3]; // vertex 0, vertex 1 - vertex 0 (u), vertex 3 - vertex 0 (v)
        for (int a = 0; a < 3; ++a) {
            c0[a] = cube::VertexCoord(face * 4 + 0, a);
            du[a] = cube::VertexCoord(face * 4 + 1, a) - c0[a];
            dv[a] = cube::VertexCoord(face * 4 + 3, a) - c0[a];
        }
        for (unsigned i = 0; i < text.count; ++i) {
            CanvasGlyph grown = text.glyphs[i];
            grown.x = static_cast<std::int16_t>(grown.x - kGlyphQuadMargin);
            grown.y = static_cast<std::int16_t>(grown.y - kGlyphQuadMargin);
            grown.w = static_cast<std::uint16_t>(grown.w + 2 * kGlyphQuadMargin);
            grown.h = static_cast<std::uint16_t>(grown.h + 2 * kGlyphQuadMargin);
            grown.ax =
                static_cast<std::uint16_t>(grown.ax - kGlyphQuadMargin); // the atlas margin is at least that wide
            grown.ay = static_cast<std::uint16_t>(grown.ay - kGlyphQuadMargin);
            ClippedGlyph c;
            if (!ClipGlyph(grown, text.canvasWidth, text.canvasHeight, c) || count + 6 > capacity) {
                continue;
            }
            const float u0 = static_cast<float>(c.x0) * invCanvasW, u1 = static_cast<float>(c.x1) * invCanvasW;
            const float v0 = static_cast<float>(c.y0) * invCanvasH, v1 = static_cast<float>(c.y1) * invCanvasH;
            const float au0 = static_cast<float>(c.ax) * invAtlasW;
            const float av0 = static_cast<float>(c.ay) * invAtlasH;
            const float au1 = static_cast<float>(c.ax + (c.x1 - c.x0)) * invAtlasW;
            const float av1 = static_cast<float>(c.ay + (c.y1 - c.y0)) * invAtlasH;
            // The four corners in the order of the face's vertices 0..3, then the two triangles of CreateCube.
            const float cu[4] = {u0, u1, u1, u0}, cv[4] = {v0, v0, v1, v1};
            const float tu[4] = {au0, au1, au1, au0}, tv[4] = {av0, av0, av1, av1};
            GlyphVertex corner[4];
            for (int k = 0; k < 4; ++k) {
                corner[k] = {c0[0] + cu[k] * du[0] + cv[k] * dv[0], c0[1] + cu[k] * du[1] + cv[k] * dv[1],
                             c0[2] + cu[k] * du[2] + cv[k] * dv[2], tu[k], tv[k]};
            }
            static const int kOrder[6] = {0, 1, 2, 0, 2, 3}; // meshutil.cpp:28-29
            for (int k = 0; k < 6; ++k) {
                out[count++] = corner[kOrder[k]];
            }
        }
    }
    return count;
}

} // namespace draw2d
