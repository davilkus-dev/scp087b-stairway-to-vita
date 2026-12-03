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

} // namespace

bool Ready() {
    return Program(Id::Ui2d) != 0 && Program(Id::UiText) != 0 && Program(Id::FxFade) != 0;
}

void Begin2d() {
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
    glUseProgram(Program(Id::Ui2d));
    SetScreenUniform(Id::Ui2d);
    glUniform1i(Uniform(Id::Ui2d, kUiTex0), 0);
    glUniform4f(Uniform(Id::Ui2d, kUiTint), tint.r, tint.g, tint.b, tint.a);
    BindUnit(texture.id, 0);
    // v = 0 is the top row: the pack stores the top row first (no flip, D-125).
    const Vertex2d quad[4] = {
        {x, y, 0.0f, 0.0f}, {x + w, y, 1.0f, 0.0f}, {x, y + h, 0.0f, 1.0f}, {x + w, y + h, 1.0f, 1.0f}};
    DrawQuad(quad);
}

void Clear(const Color &color) {
    glDisable(GL_SCISSOR_TEST);
    glClearColor(color.r, color.g, color.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void FillRect(float x, float y, float width, float height, const Color &color) {
    if (Program(Id::FxFade) == 0) {
        return;
    }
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
}

int DrawText(const render::Font &font, const char *text, int x, int y, const Color &color) {
    if (!font.Valid() || Program(Id::UiText) == 0) {
        return 0;
    }
    std::size_t length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    glUseProgram(Program(Id::UiText));
    SetScreenUniform(Id::UiText);
    glUniform1i(Uniform(Id::UiText, kUiTex0), 0);
    glUniform4f(Uniform(Id::UiText, kUiTint), color.r, color.g, color.b, color.a);
    glUniform2f(Uniform(Id::UiText, kUiTextEdge), font.view.antialiased ? 0.0f : 1.0f, kTextEdgeReference);
    BindUnit(font.texture, 0);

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
            const Vertex2d quad[4] = {
                {x0, y0, u0, v0}, {x0 + g.w, y0, u1, v0}, {x0, y0 + g.h, u0, v1}, {x0 + g.w, y0 + g.h, u1, v1}};
            DrawQuad(quad);
        }
        pen += g.advance;
    }
    return pen - x;
}

} // namespace painter
