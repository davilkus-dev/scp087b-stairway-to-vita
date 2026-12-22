#include "painter.h"

#include "core/utf8.h"
#include "engine/render/shader_registry.h"

#include <vitaGL.h>

namespace painter {
namespace {

using shader_programs::Id;

// The uniform and attribute order of the 3.1 table is the contract with the baked programs. These checks
// fail the build if shader_programs.h is reordered without updating the indices below.
constexpr bool Same(const char *a, const char *b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
enum Ui2dUniform { kUiScreen = 0, kUiTex0 = 1, kUiTint = 2, kUiTextEdge = 3 };
#define UNIFORM_IS(id, index, name) static_assert(Same(shader_programs::Info(id).uniforms[index], name), name)
UNIFORM_IS(Id::Ui2d, kUiScreen, "screen");
UNIFORM_IS(Id::Ui2d, kUiTex0, "tex0");
UNIFORM_IS(Id::Ui2d, kUiTint, "tint");
UNIFORM_IS(Id::UiText, kUiScreen, "screen");
UNIFORM_IS(Id::UiText, kUiTex0, "tex0");
UNIFORM_IS(Id::UiText, kUiTint, "tint");
UNIFORM_IS(Id::UiText, kUiTextEdge, "textEdge");
enum FadeUniform { kFadeScreen = 0, kFadeColor = 1 };
UNIFORM_IS(Id::FxFade, kFadeScreen, "screen");
UNIFORM_IS(Id::FxFade, kFadeColor, "fadeColor");
enum PostUniform { kPostUvMap = 0, kPostTex0 = 1, kPostInvGamma = 2 };
UNIFORM_IS(Id::PostFinal, kPostUvMap, "uvMap");
UNIFORM_IS(Id::PostFinal, kPostTex0, "tex0");
UNIFORM_IS(Id::PostFinal, kPostInvGamma, "invGamma");
#undef UNIFORM_IS

// Blitz 0xFF is 128 / 255 in the alpha test of the Pretext font (ui_text.frag header).
constexpr float kTextEdgeReference = 128.0f / 255.0f;

struct Vertex2d {
    float x, y, u, v;
};

GLuint Program(Id id) {
    return shader_registry::Get(id).handle;
}
GLint Uniform(Id id, unsigned index) {
    return shader_registry::Get(id).uniform[index];
}

void SetScreenUniform(Id id) {
    glUniform4f(Uniform(id, kUiScreen), 2.0f / kScreenWidth, -2.0f / kScreenHeight, -1.0f, 1.0f);
}

// Four vertices of a triangle strip from client memory: attribute 0 position (2 floats), 1 uv0 (2 floats).
void DrawQuad(const Vertex2d (&quad)[4]) {
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2d), &quad[0].x);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2d), &quad[0].u);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void BindUnit(GLuint texture, unsigned unit) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
}

unsigned g_drawCalls = 0;

// The text that waits (D-189): two triangles per glyph, and what one draw call has in common. The array is reused at
// once after glDrawArrays: vitaGL copies client vertex data at the call (draw.c / custom_shaders.c, packed
// attributes), so the GPU never reads it.
constexpr unsigned kGlyphVertices = 6;
struct TextRun {
    GLuint texture;
    bool antialiased;
    Color color;
    unsigned glyphs;
    unsigned scopes; // live TextBatch objects
};
TextRun g_text{};
Vertex2d g_textVertices[kMaxBatchGlyphs * kGlyphVertices];

void FlushText() {
    if (g_text.glyphs == 0) {
        return;
    }
    glUseProgram(Program(Id::UiText));
    SetScreenUniform(Id::UiText);
    glUniform1i(Uniform(Id::UiText, kUiTex0), 0);
    glUniform4f(Uniform(Id::UiText, kUiTint), g_text.color.r, g_text.color.g, g_text.color.b, g_text.color.a);
    glUniform2f(Uniform(Id::UiText, kUiTextEdge), g_text.antialiased ? 0.0f : 1.0f, kTextEdgeReference);
    BindUnit(g_text.texture, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2d), &g_textVertices[0].x);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2d), &g_textVertices[0].u);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(g_text.glyphs * kGlyphVertices));
    ++g_drawCalls;
    g_text.glyphs = 0;
}

} // namespace

TextBatch::TextBatch() {
    ++g_text.scopes;
}

TextBatch::~TextBatch() {
    if (--g_text.scopes == 0) {
        FlushText();
    }
}

unsigned DrawCalls() {
    return g_drawCalls;
}

bool Ready() {
    return Program(Id::Ui2d) != 0 && Program(Id::UiText) != 0 && Program(Id::FxFade) != 0;
}

void Begin2d() {
    FlushText();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void DrawImage(const render::Texture &texture, float x, float y, float width, float height, const Color &tint) {
    if (!texture.Valid() || Program(Id::Ui2d) == 0) {
        return;
    }
    const float w = width != 0.0f ? width : static_cast<float>(texture.width);
    const float h = height != 0.0f ? height : static_cast<float>(texture.height);
    FlushText();
    glUseProgram(Program(Id::Ui2d));
    SetScreenUniform(Id::Ui2d);
    glUniform1i(Uniform(Id::Ui2d, kUiTex0), 0);
    glUniform4f(Uniform(Id::Ui2d, kUiTint), tint.r, tint.g, tint.b, tint.a);
    BindUnit(texture.id, 0);
    // v = 0 is the top row: the pack stores the top row first (no flip, D-125).
    const Vertex2d quad[4] = {
        {x, y, 0.0f, 0.0f}, {x + w, y, 1.0f, 0.0f}, {x, y + h, 0.0f, 1.0f}, {x + w, y + h, 1.0f, 1.0f}};
    DrawQuad(quad);
    ++g_drawCalls;
}

// D-170: an image drawn through the post_final program (rgb ^ invGamma) into a rectangle of the 2D layer. The 2D layer is
// drawn after post_final, so the display gamma does not reach it; this is how a picture that exists to show the gamma
// (the first-launch calibration screen) gets it. post_final works in clip space with a uvMap, so the rectangle is given
// in clip coordinates and the uvMap maps it onto the whole image (the pack stores the top row first: v = 0 is the top).
void DrawImageGamma(const render::Texture &texture, float x, float y, float width, float height, float inverseGamma) {
    if (!texture.Valid() || Program(Id::PostFinal) == 0) {
        return;
    }
    const float w = width != 0.0f ? width : static_cast<float>(texture.width);
    const float h = height != 0.0f ? height : static_cast<float>(texture.height);
    const float cx0 = x * (2.0f / kScreenWidth) - 1.0f;
    const float cx1 = (x + w) * (2.0f / kScreenWidth) - 1.0f;
    const float cy0 = 1.0f - y * (2.0f / kScreenHeight); // the top edge (clip y points up)
    const float cy1 = 1.0f - (y + h) * (2.0f / kScreenHeight);
    // fullscreen.vert: uv = (position * 0.5 + 0.5) * uvMap.xy + uvMap.zw. Wanted: u = (px - cx0) / (cx1 - cx0) and
    // v = (cy0 - py) / (cy0 - cy1).
    const float sx = 2.0f / (cx1 - cx0);
    const float ox = -(cx0 + 1.0f) / (cx1 - cx0);
    const float sy = -2.0f / (cy0 - cy1);
    const float oy = (cy0 + 1.0f) / (cy0 - cy1);
    FlushText();
    glUseProgram(Program(Id::PostFinal));
    glUniform4f(Uniform(Id::PostFinal, kPostUvMap), sx, sy, ox, oy);
    glUniform1i(Uniform(Id::PostFinal, kPostTex0), 0);
    glUniform1f(Uniform(Id::PostFinal, kPostInvGamma), inverseGamma);
    BindUnit(texture.id, 0);
    const float quad[8] = {cx0, cy0, cx1, cy0, cx0, cy1, cx1, cy1};
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), quad);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    ++g_drawCalls;
}

void Clear(const Color &color) {
    FlushText();
    glDisable(GL_SCISSOR_TEST);
    glClearColor(color.r, color.g, color.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void FillRect(float x, float y, float width, float height, const Color &color) {
    if (Program(Id::FxFade) == 0) {
        return;
    }
    FlushText();
    glUseProgram(Program(Id::FxFade));
    glUniform4f(Uniform(Id::FxFade, kFadeScreen), 2.0f / kScreenWidth, -2.0f / kScreenHeight, -1.0f, 1.0f);
    glUniform4f(Uniform(Id::FxFade, kFadeColor), color.r, color.g, color.b, color.a);
    const float quad[8] = {x, y, x + width, y, x, y + height, x + width, y + height};
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), quad);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    ++g_drawCalls;
}

int DrawText(const render::Font &font, const char *text, int x, int y, const Color &color) {
    if (!font.Valid() || Program(Id::UiText) == 0) {
        return 0;
    }
    std::size_t length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    TextRun &run = g_text;
    if (run.glyphs != 0 &&
        (run.texture != font.texture || run.antialiased != font.view.antialiased || run.color.r != color.r ||
         run.color.g != color.g || run.color.b != color.b || run.color.a != color.a)) {
        FlushText();
    }
    run.texture = font.texture;
    run.antialiased = font.view.antialiased;
    run.color = color;

    const float atlasW = static_cast<float>(font.view.atlasWidth);
    const float atlasH = static_cast<float>(font.view.atlasHeight);
    int pen = x;
    for (std::size_t i = 0; i < length;) {
        const assets::FontGlyph g = font.view.Find(core::DecodeUtf8(text, length, i)); // UTF-8, core/utf8.h
        if (g.w != 0) {
            const float x0 = static_cast<float>(pen + g.xoff);
            const float y0 = static_cast<float>(y + g.yoff);
            const float u0 = g.x / atlasW;
            const float v0 = g.y / atlasH;
            const float u1 = (g.x + g.w) / atlasW;
            const float v1 = (g.y + g.h) / atlasH;
            const Vertex2d topLeft{x0, y0, u0, v0}, topRight{x0 + g.w, y0, u1, v0};
            const Vertex2d bottomLeft{x0, y0 + g.h, u0, v1}, bottomRight{x0 + g.w, y0 + g.h, u1, v1};
            if (run.glyphs == kMaxBatchGlyphs) {
                FlushText(); // full: draw what is there and go on with the same state
            }
            // The two triangles of the strip the pictures use (same diagonal), as a list.
            Vertex2d *v = g_textVertices + run.glyphs * kGlyphVertices;
            v[0] = topLeft;
            v[1] = topRight;
            v[2] = bottomLeft;
            v[3] = bottomLeft;
            v[4] = topRight;
            v[5] = bottomRight;
            ++run.glyphs;
        }
        pen += g.advance;
    }
    if (run.scopes == 0) {
        FlushText();
    }
    return pen - x;
}

} // namespace painter
