#pragma once

// The game's shader set: the single list shared by Shader Baker (tools/shader_baker/main.cpp), the game's
// shader registry (shader_registry.cpp) and, through its program lines, tools/check_shaders.py. Plain C++, no
// vitaGL: the attribute and uniform names are the contract between the shader sources in
// src/engine/render/shaders/ and the renderer (D-133, docs/ARCHITECTURE.md).
//
// Keep one program per line starting with {"name", : tools/check_shaders.py reads the names and source files
// from those lines. The order is the order of Id.

#include <cstddef>

namespace shader_programs {

constexpr std::size_t kMaxAttributes = 4;
constexpr std::size_t kMaxUniforms = 16;

enum class Id : unsigned {
    WorldFfp,
    WorldFfpLm,
    SignText,
    Ui2d,
    UiText,
    FxBlur,
    FxFade,
    PostFinal,
    WorldSkinned,
    WorldFfpBump,
    Count
};

struct ProgramInfo {
    const char *name;     // program name, file name of the baked binary (<name>.bin) and of its log lines
    const char *vertex;   // source file in src/engine/render/shaders/
    const char *fragment; // source file in src/engine/render/shaders/
    // Vertex attributes. The array index is the attribute location the baker binds before linking
    // (glBindAttribLocation) and the renderer uses with glVertexAttribPointer. Ends with nullptr.
    const char *attributes[kMaxAttributes + 1];
    // Every uniform and sampler the renderer sets. The registry looks them up in this order (Program::uniform).
    // Ends with nullptr. A name missing from the linked program is a failure at bake time and at boot.
    const char *uniforms[kMaxUniforms + 1];
};

// clang-format off
inline constexpr ProgramInfo kPrograms[] = {
    {"world_ffp", "world_ffp.vert", "world_ffp.frag",
     {"position", "uv0", nullptr},
     {"mvp", "ambient", "brushColor", "uvU0", "uvV0", "tex0", "stage0Mode", "stage0Alpha", "fogColor", "fogParams", nullptr}},
    {"world_ffp_lm", "world_ffp_lm.vert", "world_ffp_lm.frag",
     {"position", "uv0", "uv1", nullptr},
     {"mvp", "ambient", "brushColor", "uvU0", "uvV0", "uvU1", "uvV1", "tex0", "tex1", "stage0Mode", "stage0Alpha", "stage1Mode", "stage1Alpha", "fogColor", "fogParams", nullptr}},
    {"sign_text", "sign_text.vert", "sign_text.frag",
     {"position", "uv0", nullptr},
     {"mvp", "ambient", "brushColor", "tex0", "fogColor", "fogParams", nullptr}},
    {"ui_2d", "ui_2d.vert", "ui_2d.frag",
     {"position", "uv0", nullptr},
     {"screen", "tex0", "tint", nullptr}},
    {"ui_text", "ui_2d.vert", "ui_text.frag",
     {"position", "uv0", nullptr},
     {"screen", "tex0", "tint", "textEdge", nullptr}},
    {"fx_blur", "fullscreen.vert", "fx_blur.frag",
     {"position", nullptr},
     {"uvMap", "tex0", "power", nullptr}},
    {"fx_fade", "fx_fade.vert", "fx_fade.frag",
     {"position", nullptr},
     {"screen", "fadeColor", nullptr}},
    {"post_final", "fullscreen.vert", "post_final.frag",
     {"position", nullptr},
     {"uvMap", "tex0", "invGamma", nullptr}},
    // M4 step 4.2 (D-140): mental.b3d. The fragment stage is world_ffp.frag (the same program text), so the lighting, fog
    // and texture equations are those of world_ffp. boneRows is the 108 float4 palette of anim::BonePalette.
    {"world_skinned", "world_skinned.vert", "world_ffp.frag",
     {"position", "uv0", "boneIds", "boneWeights", nullptr},
     {"mvp", "ambient", "brushColor", "uvU0", "uvV0", "boneRows", "tex0", "stage0Mode", "stage0Alpha", "fogColor", "fogParams", nullptr}},
    // OB-002 (D-183): world_ffp plus the relief of a normal map (tex1), for the brick walls.
    {"world_ffp_bump", "world_ffp_bump.vert", "world_ffp_bump.frag",
     {"position", "uv0", "tangent", "bitangent", nullptr},
     {"mvp", "model", "lightPos", "ambient", "brushColor", "uvU0", "uvV0", "bumpUv", "tex0", "tex1", "stage0Mode", "stage0Alpha", "bumpStrength", "fogColor", "fogParams", nullptr}},
};
// clang-format on

inline constexpr std::size_t kProgramCount = sizeof(kPrograms) / sizeof(kPrograms[0]);
static_assert(kProgramCount == static_cast<std::size_t>(Id::Count), "Id and kPrograms must list the same programs");

inline constexpr const ProgramInfo &Info(Id id) {
    return kPrograms[static_cast<std::size_t>(id)];
}

} // namespace shader_programs
