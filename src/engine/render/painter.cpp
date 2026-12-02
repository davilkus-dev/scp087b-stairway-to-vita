#include "painter.h"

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
enum WorldUniform {
    kWMvp = 0,
    kWAmbient = 1,
    kWBrush = 2,
    kWUvU0 = 3,
    kWUvV0 = 4,
    kWTex0 = 5,
    kWMode0 = 6,
    kWAlpha0 = 7,
    kWFogColor = 8,
    kWFogParams = 9
};
enum WorldLmUniform {
    kLMvp = 0,
    kLAmbient = 1,
    kLBrush = 2,
    kLUvU0 = 3,
    kLUvV0 = 4,
    kLUvU1 = 5,
    kLUvV1 = 6,
    kLTex0 = 7,
    kLTex1 = 8,
    kLMode0 = 9,
    kLAlpha0 = 10,
    kLMode1 = 11,
    kLAlpha1 = 12,
    kLFogColor = 13,
    kLFogParams = 14
};
#define UNIFORM_IS(id, index, name) static_assert(Same(shader_programs::Info(id).uniforms[index], name), name)
UNIFORM_IS(Id::Ui2d, kUiScreen, "screen");
UNIFORM_IS(Id::Ui2d, kUiTex0, "tex0");
UNIFORM_IS(Id::Ui2d, kUiTint, "tint");
UNIFORM_IS(Id::UiText, kUiScreen, "screen");
UNIFORM_IS(Id::UiText, kUiTex0, "tex0");
UNIFORM_IS(Id::UiText, kUiTint, "tint");
UNIFORM_IS(Id::UiText, kUiTextEdge, "textEdge");
UNIFORM_IS(Id::WorldFfp, kWMvp, "mvp");
UNIFORM_IS(Id::WorldFfp, kWAmbient, "ambient");
UNIFORM_IS(Id::WorldFfp, kWBrush, "brushColor");
UNIFORM_IS(Id::WorldFfp, kWUvU0, "uvU0");
UNIFORM_IS(Id::WorldFfp, kWUvV0, "uvV0");
UNIFORM_IS(Id::WorldFfp, kWTex0, "tex0");
UNIFORM_IS(Id::WorldFfp, kWMode0, "stage0Mode");
UNIFORM_IS(Id::WorldFfp, kWAlpha0, "stage0Alpha");
UNIFORM_IS(Id::WorldFfp, kWFogColor, "fogColor");
UNIFORM_IS(Id::WorldFfp, kWFogParams, "fogParams");
UNIFORM_IS(Id::WorldFfpLm, kLMvp, "mvp");
UNIFORM_IS(Id::WorldFfpLm, kLAmbient, "ambient");
UNIFORM_IS(Id::WorldFfpLm, kLBrush, "brushColor");
UNIFORM_IS(Id::WorldFfpLm, kLUvU0, "uvU0");
UNIFORM_IS(Id::WorldFfpLm, kLUvV0, "uvV0");
UNIFORM_IS(Id::WorldFfpLm, kLUvU1, "uvU1");
UNIFORM_IS(Id::WorldFfpLm, kLUvV1, "uvV1");
UNIFORM_IS(Id::WorldFfpLm, kLTex0, "tex0");
UNIFORM_IS(Id::WorldFfpLm, kLTex1, "tex1");
UNIFORM_IS(Id::WorldFfpLm, kLMode0, "stage0Mode");
UNIFORM_IS(Id::WorldFfpLm, kLAlpha0, "stage0Alpha");
UNIFORM_IS(Id::WorldFfpLm, kLMode1, "stage1Mode");
UNIFORM_IS(Id::WorldFfpLm, kLAlpha1, "stage1Alpha");
UNIFORM_IS(Id::WorldFfpLm, kLFogColor, "fogColor");
UNIFORM_IS(Id::WorldFfpLm, kLFogParams, "fogParams");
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

// One-hot of the texture blend (world_ffp.frag: x alpha 1, y add 3, z multiply 2, w multiply x2 5).
bool BlendMode(unsigned blend, float (&mode)[4]) {
    mode[0] = mode[1] = mode[2] = mode[3] = 0.0f;
    switch (blend) {
    case 1:
        mode[0] = 1.0f;
        return true;
    case 3:
        mode[1] = 1.0f;
        return true;
    case 2:
        mode[2] = 1.0f;
        return true;
    case 5:
        mode[3] = 1.0f;
        return true;
    default:
        return false;
    }
}

} // namespace

bool Ready() {
    return Program(Id::Ui2d) != 0 && Program(Id::UiText) != 0 && Program(Id::WorldFfp) != 0 &&
           Program(Id::WorldFfpLm) != 0;
}

void BeginFrame(float r, float g, float b) {
    glViewport(0, 0, kScreenWidth, kScreenHeight);
    glClearColor(r, g, b, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Present() {
    vglSwapBuffers(GL_FALSE);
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

void DrawFontAtlas(const render::Font &font, float x, float y, float width, float height, const Color &color) {
    if (!font.Valid() || Program(Id::UiText) == 0) {
        return;
    }
    glUseProgram(Program(Id::UiText));
    SetScreenUniform(Id::UiText);
    glUniform1i(Uniform(Id::UiText, kUiTex0), 0);
    glUniform4f(Uniform(Id::UiText, kUiTint), color.r, color.g, color.b, color.a);
    glUniform2f(Uniform(Id::UiText, kUiTextEdge), 0.0f, kTextEdgeReference); // coverage as it is
    BindUnit(font.texture, 0);
    const Vertex2d quad[4] = {{x, y, 0.0f, 0.0f},
                              {x + width, y, 1.0f, 0.0f},
                              {x, y + height, 0.0f, 1.0f},
                              {x + width, y + height, 1.0f, 1.0f}};
    DrawQuad(quad);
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
    for (std::size_t i = 0; i < length; ++i) {
        const assets::FontGlyph g = font.view.Find(static_cast<unsigned char>(text[i]));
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

void BeginWorld(bool cullBackFaces) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glFrontFace(GL_CW);
    glCullFace(GL_BACK);
    if (cullBackFaces) {
        glEnable(GL_CULL_FACE);
    } else {
        glDisable(GL_CULL_FACE);
    }
}

MeshDrawStats DrawMesh(const render::Mesh &mesh, const render::ResourceSet &set, const core::Mat4 &mvp) {
    MeshDrawStats stats;
    for (const render::MeshSurface &surface : mesh.surfaces) {
        const bool lightmap = surface.textureCount == 2;
        const Id id = lightmap ? Id::WorldFfpLm : Id::WorldFfp;
        const render::Texture *tex0 =
            surface.textureCount >= 1 ? set.FindTexture(surface.textures[0].name.c_str()) : nullptr;
        const render::Texture *tex1 = lightmap ? set.FindTexture(surface.textures[1].name.c_str()) : nullptr;
        float mode0[4];
        float mode1[4] = {};
        const bool modesOk = tex0 != nullptr && BlendMode(surface.textures[0].blend, mode0) &&
                             (!lightmap || (tex1 != nullptr && BlendMode(surface.textures[1].blend, mode1)));
        if (!modesOk || Program(id) == 0 || surface.vertexBuffer == 0) {
            ++stats.surfacesSkipped;
            continue;
        }
        glUseProgram(Program(id));
        const float brush[4] = {surface.color[0] / 255.0f, surface.color[1] / 255.0f, surface.color[2] / 255.0f,
                                surface.color[3] / 255.0f};
        if (!lightmap) {
            glUniformMatrix4fv(Uniform(id, kWMvp), 1, GL_FALSE, mvp.m);
            glUniform3f(Uniform(id, kWAmbient), 1.0f, 1.0f, 1.0f);
            glUniform4f(Uniform(id, kWBrush), brush[0], brush[1], brush[2], brush[3]);
            glUniform3f(Uniform(id, kWUvU0), 1.0f, 0.0f, 0.0f);
            glUniform3f(Uniform(id, kWUvV0), 0.0f, 1.0f, 0.0f);
            glUniform1i(Uniform(id, kWTex0), 0);
            glUniform4f(Uniform(id, kWMode0), mode0[0], mode0[1], mode0[2], mode0[3]);
            glUniform1f(Uniform(id, kWAlpha0), tex0->flags & assets::kTexFlagAlpha ? 1.0f : 0.0f);
            glUniform3f(Uniform(id, kWFogColor), 0.0f, 0.0f, 0.0f);
            glUniform2f(Uniform(id, kWFogParams), 1.0f, 0.0f); // fog off
        } else {
            glUniformMatrix4fv(Uniform(id, kLMvp), 1, GL_FALSE, mvp.m);
            glUniform3f(Uniform(id, kLAmbient), 1.0f, 1.0f, 1.0f);
            glUniform4f(Uniform(id, kLBrush), brush[0], brush[1], brush[2], brush[3]);
            glUniform3f(Uniform(id, kLUvU0), 1.0f, 0.0f, 0.0f);
            glUniform3f(Uniform(id, kLUvV0), 0.0f, 1.0f, 0.0f);
            glUniform3f(Uniform(id, kLUvU1), 1.0f, 0.0f, 0.0f);
            glUniform3f(Uniform(id, kLUvV1), 0.0f, 1.0f, 0.0f);
            glUniform1i(Uniform(id, kLTex0), 0);
            glUniform1i(Uniform(id, kLTex1), 1);
            glUniform4f(Uniform(id, kLMode0), mode0[0], mode0[1], mode0[2], mode0[3]);
            glUniform1f(Uniform(id, kLAlpha0), tex0->flags & assets::kTexFlagAlpha ? 1.0f : 0.0f);
            glUniform4f(Uniform(id, kLMode1), mode1[0], mode1[1], mode1[2], mode1[3]);
            glUniform1f(Uniform(id, kLAlpha1), tex1->flags & assets::kTexFlagAlpha ? 1.0f : 0.0f);
            glUniform3f(Uniform(id, kLFogColor), 0.0f, 0.0f, 0.0f);
            glUniform2f(Uniform(id, kLFogParams), 1.0f, 0.0f);
            BindUnit(tex1->id, 1);
        }
        BindUnit(tex0->id, 0);
        render::BindSurface(surface, lightmap);
        render::DrawSurface(surface);
        ++stats.surfacesDrawn;
        stats.triangles += surface.triangleCount;
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    return stats;
}

} // namespace painter
