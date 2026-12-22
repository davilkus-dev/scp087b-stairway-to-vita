// Anisotropy probe, round 2: a developer-only app (Title ID DAVG00092, never shipped). Round 1 showed that the setting
// of D-172 (min filter 2, mag filter 2, ratio in bits 14-16) does nothing for the texture kind vitaGL uses for DXT,
// type 5. Apple's driver for the same GPU writes the same setting, but only for other texture types. This round asks:
//   1. does the setting work for type 0 (and tiled, linear; DXT, PVRTC, ETC1, uncompressed)?
//   2. do the control words reach the GPU's own data unchanged?
//   3. does any unknown bit, alone or in pairs, switch it on? (only if 1 finds nothing)
//   4. what do 2 and 4 taps in the game's own world shader cost?
// Why, and what is known: docs/research/ANISOTROPIC_FILTERING.md. How to run it: README.md next to this file.
//
// Everything is a step with a name. A step that ends the app is skipped on the next start and the run goes on where it
// was: aniso_probe.state remembers finished steps and their results, aniso_probe.running the one that is running.

#include "analysis.h"
#include "engine/render/shader_binary.h"
#include "font.h"
#include "quick.h"
#include "tap_shaders.h"

#include <psp2/ctrl.h>
#include <psp2/gxm.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/power.h>
#include <vitaGL.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace aniso_probe;

constexpr int kWidth = 960;
constexpr int kHeight = 544;
constexpr int kTextBand = 60;
constexpr char kDirectory[] = "ux0:data/DAVG00087";
constexpr char kLogPath[] = "ux0:data/DAVG00087/aniso_probe.log";
// Not round 1's name (aniso_probe.step): its last marker, "compile-gradient", may still be on the card.
constexpr char kStepPath[] = "ux0:data/DAVG00087/aniso_probe.running";
constexpr char kStatePath[] = "ux0:data/DAVG00087/aniso_probe.state";
constexpr char kOldLogPath[] = "ux0:data/DAVG00087/aniso_probe.previous.log";

// ---- log and crash marker ----

void AppendLine(const char *path, const char *text, const char *mode = "a") {
    std::FILE *file = std::fopen(path, mode);
    if (file != nullptr) {
        std::fprintf(file, "%s\n", text);
        std::fclose(file);
    }
}

void Log(const char *format, ...) __attribute__((format(printf, 1, 2)));
void Log(const char *format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    AppendLine(kLogPath, line);
}

std::string ReadText(const char *path) {
    std::string text;
    std::FILE *file = std::fopen(path, "r");
    if (file != nullptr) {
        char buffer[256];
        std::size_t got;
        while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
            text.append(buffer, got);
        }
        std::fclose(file);
    }
    return text;
}

// One line per finished step ("+name result") or per step that ended the app ("-name").
std::string g_state;

const char *FindState(char mark, const std::string &name) {
    const std::string key = std::string("\n") + mark + name;
    for (std::size_t at = g_state.find(key); at != std::string::npos; at = g_state.find(key, at + 1)) {
        const char next = g_state[at + key.size()];
        if (next == ' ' || next == '\n') {
            return g_state.c_str() + at + key.size();
        }
    }
    return nullptr;
}

void AddState(char mark, const std::string &name, const std::string &result = "") {
    const std::string line = mark + name + (result.empty() ? "" : " " + result);
    AppendLine(kStatePath, line.c_str());
    g_state += line + "\n";
}

// False if the step ended the app before or is already finished.
bool BeginStep(const std::string &name) {
    if (FindState('+', name) != nullptr) {
        return false;
    }
    if (FindState('-', name) != nullptr) {
        Log("STEP %s: SKIPPED, it ended the app in an earlier start", name.c_str());
        return false;
    }
    AppendLine(kStepPath, name.c_str(), "w");
    return true;
}

void EndStep(const std::string &name, const std::string &result = "") {
    AddState('+', name, result);
    sceIoRemove(kStepPath);
}

[[noreturn]] void Fail(const char *message) {
    Log("FAIL: %s", message);
    sceIoRemove(kStepPath);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.65f, 0.f, 0.f, 1.f);
    for (;;) {
        glClear(GL_COLOR_BUFFER_BIT);
        vglSwapBuffers(GL_FALSE);
    }
}

// What the two GXM hooks at the end of this file do and have seen.
struct Hook {
    bool watch = false;
    std::uint32_t orBits = 0;
    std::uint32_t given[4]{};
    bool contextFound = false;
    std::uint32_t contextWord = 0, contextOffset = 0;
    int gpuCopies = 0;
    std::uint32_t gpuWord = 0, gpuBytes = 0;
};
Hook g_hook;
constexpr std::uint32_t kContextBytes = 2048; // SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE

// ---- programs ----

enum class Shader { Game, Plain, Gradient, World, WorldTwo, WorldFour, WorldTwoCheap, Count };
constexpr const char *kShaderNames[] = {"world_ffp",    "ui_2d",        "gradient",          "world",
                                        "world-2-taps", "world-4-taps", "world-2-taps-cheap"};

struct Program {
    GLuint id = 0;
    GLint mvp = -1, tint = -1, screen = -1;
};
Program g_programs[static_cast<int>(Shader::Count)];
Program &Get(Shader shader) {
    return g_programs[static_cast<int>(shader)];
}

void LoadBaked(Shader shader, const char *path) {
    std::vector<unsigned char> bytes;
    if (shader_binary::Read(path, bytes) != shader_binary::ReadResult::Loaded) {
        Fail("a packaged shader program is missing or damaged");
    }
    Program &p = Get(shader);
    p.id = glCreateProgram();
    glProgramBinary(p.id, 0, bytes.data(), static_cast<GLsizei>(bytes.size()));
    GLint linked = GL_FALSE;
    glGetProgramiv(p.id, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        Fail("glProgramBinary did not link a packaged program");
    }
    p.mvp = glGetUniformLocation(p.id, "mvp");
    p.screen = glGetUniformLocation(p.id, "screen");
    p.tint = glGetUniformLocation(p.id, shader == Shader::Game ? "brushColor" : "tint");
}

// The world program as plain "texture x brush colour": one multiply stage, white ambient, no fog, identity texture
// matrix.
void SetGameUniforms(GLuint id) {
    glUseProgram(id);
    glUniform3f(glGetUniformLocation(id, "ambient"), 1.f, 1.f, 1.f);
    glUniform3f(glGetUniformLocation(id, "uvU0"), 1.f, 0.f, 0.f);
    glUniform3f(glGetUniformLocation(id, "uvV0"), 0.f, 1.f, 0.f);
    glUniform4f(glGetUniformLocation(id, "stage0Mode"), 0.f, 0.f, 1.f, 0.f);
    glUniform1f(glGetUniformLocation(id, "stage0Alpha"), 0.f);
    glUniform3f(glGetUniformLocation(id, "fogColor"), 0.f, 0.f, 0.f);
    glUniform2f(glGetUniformLocation(id, "fogParams"), 1.f, 0.f);
}

GLuint CompileStage(GLenum type, const std::string &text, const char *name) {
    // The _CG_ types: vitaGL takes GL_VERTEX_SHADER for GLSL, postpones it and hands GXM a null program (round 1's
    // crash).
    const GLuint shader = glCreateShader(type);
    const char *source = text.c_str();
    const auto length = static_cast<GLint>(text.size());
    glShaderSource(shader, 1, &source, &length);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    char info[400]{};
    glGetShaderInfoLog(shader, sizeof(info), nullptr, info);
    if (info[0] != '\0') {
        Log("COMPILE %s: compiler says: %s", name, info);
    }
    return compiled == GL_TRUE ? shader : 0;
}

// vitaGL cannot report a missing compiler module: asking it to compile without one ends the app.
bool CompilerPresent() {
    SceIoStat stat{};
    return sceIoGetstat("ur0:data/libshacccg.suprx", &stat) >= 0 ||
           sceIoGetstat("ur0:data/external/libshacccg.suprx", &stat) >= 0;
}

void Compile(Shader shader, const std::string &vertexText, const std::string &fragmentText, const char *tintName) {
    const char *name = kShaderNames[static_cast<int>(shader)];
    const std::string step = std::string("compile-") + name;
    // Programs do not survive a restart, so a finished compile runs again; only one that ended the app is left out.
    if (FindState('-', step) != nullptr) {
        Log("STEP %s: SKIPPED, it ended the app in an earlier start", step.c_str());
        return;
    }
    AppendLine(kStepPath, step.c_str(), "w");
    const GLuint vertex = CompileStage(GL_CG_VERTEX_SHADER_EXT, vertexText, name);
    const GLuint fragment = vertex != 0 ? CompileStage(GL_CG_FRAGMENT_SHADER_EXT, fragmentText, name) : 0;
    GLint linked = GL_FALSE;
    if (fragment != 0) {
        const GLuint id = glCreateProgram();
        glAttachShader(id, vertex);
        glAttachShader(id, fragment);
        glBindAttribLocation(id, 0, "position");
        glBindAttribLocation(id, 1, "uv0");
        glLinkProgram(id);
        glGetProgramiv(id, GL_LINK_STATUS, &linked);
        if (linked == GL_TRUE) {
            Get(shader) = {id, glGetUniformLocation(id, "mvp"), glGetUniformLocation(id, tintName), -1};
        }
    }
    Log("COMPILE %s: %s", name, linked == GL_TRUE ? "ok" : fragment == 0 ? "failed" : "link failed");
    sceIoRemove(kStepPath);
}

void CompileAll() {
    if (!CompilerPresent()) {
        Log("COMPILE: ur0:data/libshacccg.suprx is not there, the shader variants are left out");
        return;
    }
    Compile(Shader::Gradient, kTapVertex, kGradientFragment, "tint");
    // The game's own world shader, once as it is and with its one lookup replaced by several.
    const std::string vertex = ReadText("app0:shaders/world_ffp.vert"),
                      fragment = ReadText("app0:shaders/world_ffp.frag");
    const std::size_t lookup = fragment.find(kGameLookup), start = fragment.find("float4 main(");
    if (vertex.empty() || lookup == std::string::npos || start == std::string::npos || start > lookup) {
        Log("COMPILE: the packaged world_ffp source has changed, its variants are left out");
        return;
    }
    const auto with = [&](const char *function) {
        std::string text = fragment;
        text.replace(lookup, std::strlen(kGameLookup), kTapLookup);
        return text.insert(start, function);
    };
    Compile(Shader::World, vertex, fragment, "brushColor");
    Compile(Shader::WorldTwo, vertex, with(kTwoTaps), "brushColor");
    Compile(Shader::WorldFour, vertex, with(kFourTaps), "brushColor");
    Compile(Shader::WorldTwoCheap, vertex, with(kTwoTapsCheap), "brushColor");
    for (Shader shader : {Shader::World, Shader::WorldTwo, Shader::WorldFour, Shader::WorldTwoCheap}) {
        if (Get(shader).id != 0) {
            SetGameUniforms(Get(shader).id);
        }
    }
}

// ---- variants ----

struct Variant {
    const char *label;
    Shader shader;
    bool typeZero; // the floor texture as type 0 instead of vitaGL's type 5: the same bytes, another descriptor
    std::uint32_t minFilter, magFilter, ratio; // ratio code, control word 0 bits 14-16
    int bias;                                  // eighths of a mip level
};

// The first one is the reference of all others.
constexpr Variant kVariants[] = {
    {"TRILINEAR (REFERENCE)", Shader::Game, false, 1, 1, 0, 0},
    {"TRILINEAR, BIAS -0.5 (GAME TODAY)", Shader::Game, false, 1, 1, 0, -4},
    {"TYPE 5, HARDWARE 2X (ROUND 1)", Shader::Game, false, 2, 2, 1, 0},
    {"TYPE 0, TRILINEAR", Shader::Game, true, 1, 1, 0, 0},
    {"TYPE 0, HARDWARE 2X", Shader::Game, true, 2, 2, 1, 0},
    {"TYPE 0, HARDWARE 4X", Shader::Game, true, 2, 2, 2, 0},
    {"TYPE 0, HARDWARE 8X", Shader::Game, true, 2, 2, 3, 0},
    {"TYPE 0, HARDWARE 16X", Shader::Game, true, 2, 2, 4, 0},
    {"PLAIN LOOKUP, TRILINEAR", Shader::Plain, true, 1, 1, 0, 0},
    {"PLAIN LOOKUP, TYPE 0, HARDWARE 2X", Shader::Plain, true, 2, 2, 1, 0},
    {"GRADIENTS, TRILINEAR", Shader::Gradient, true, 1, 1, 0, 0},
    {"GRADIENTS, TYPE 0, HARDWARE 2X", Shader::Gradient, true, 2, 2, 1, 0},
    {"GAME SHADER, COMPILED HERE", Shader::World, false, 1, 1, 0, 0},
    {"GAME SHADER, 2 TAPS", Shader::WorldTwo, false, 1, 1, 0, 0},
    {"GAME SHADER, 4 TAPS", Shader::WorldFour, false, 1, 1, 0, 0},
    {"GAME SHADER, 2 TAPS, CHEAP", Shader::WorldTwoCheap, false, 1, 1, 0, -8},
};
constexpr int kVariantCount = static_cast<int>(sizeof(kVariants) / sizeof(kVariants[0]));

struct Result {
    bool measured = false;
    Measurement measurement;
    Summary summary;
    float milliseconds[4]{};
};
Result g_results[kVariantCount];
bool g_hardwareWorks = false;

GLuint g_floorTexture = 0, g_fontTexture = 0;
GLuint g_levelTexture = 0, g_rowTexture = 0, g_columnTexture = 0;
std::uint32_t g_plainSize[4]{}; // control word 1 as vitaGL made it, in the order floor, level, row, column

std::uint32_t *BoundWords() {
    auto *words = reinterpret_cast<std::uint32_t *>(vglGetGxmTexture(GL_TEXTURE_2D));
    if (words == nullptr) {
        Fail("vitaGL gave no texture descriptor");
    }
    return words;
}

// Binds one of the four vitaGL textures and writes the variant into its control words. vitaGL copies them as they are
// at every draw.
std::uint32_t *Apply(const Variant &v, GLuint texture) {
    glBindTexture(GL_TEXTURE_2D, texture);
    std::uint32_t *words = BoundWords();
    const int slot = texture == g_floorTexture ? 0 : texture == g_levelTexture ? 1 : texture == g_rowTexture ? 2 : 3;
    if (g_plainSize[slot] == 0) {
        g_plainSize[slot] = words[1];
    }
    words[1] = g_plainSize[slot];
    if (v.typeZero && !ToTypeZero(words[1])) {
        Fail("a texture of the probe cannot be described as type 0");
    }
    SetFilter(words[0], v.minFilter, v.magFilter, v.ratio, v.bias);
    return words;
}

// ---- textures and drawing ----

GLuint NewTexture(GLint wrap) {
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    return id;
}

GLuint MakePatternTexture(Pattern pattern) {
    const GLuint id = NewTexture(GL_REPEAT);
    for (int level = 0; level < kLevelCount; ++level) {
        const std::vector<std::uint8_t> blocks = MakeLevel(pattern, level);
        glCompressedTexImage2D(GL_TEXTURE_2D, level, GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, kTextureSize >> level,
                               kTextureSize >> level, 0, static_cast<GLsizei>(blocks.size()), blocks.data());
        sceGxmTransferFinish(); // vitaGL does not wait for its own upload (D-175)
    }
    return id;
}

// 512 x 512 floor tiles with dark joints, fine lines and grain, box-filtered mip chain, DXT1.
GLuint MakeFloorTexture() {
    constexpr int size = 512;
    std::vector<std::uint8_t> level(static_cast<std::size_t>(size * size * 4));
    std::uint32_t random = 12345;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            random = random * 1664525u + 1013904223u;
            const int tile = (x / 64 * 7 + y / 64 * 13) % 5;
            int value = 120 + tile * 18 + static_cast<int>(random >> 27);
            if (x % 64 < 4 || y % 64 < 4) {
                value = 24;
            } else if ((x % 64 > 40 && y % 8 < 2) || (x % 64 <= 40 && x % 8 < 2 && y % 64 > 20)) {
                value -= 70;
            }
            std::uint8_t *texel = &level[static_cast<std::size_t>((y * size + x) * 4)];
            texel[0] = static_cast<std::uint8_t>(value);
            texel[1] = static_cast<std::uint8_t>(value * 15 / 16);
            texel[2] = static_cast<std::uint8_t>(value * 13 / 16);
            texel[3] = 255;
        }
    }
    const GLuint id = NewTexture(GL_REPEAT);
    int index = 0;
    for (int side = size; side >= 4; side /= 2, ++index) {
        glTexImage2D(GL_TEXTURE_2D, index, GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     level.data());
        sceGxmTransferFinish();
        const int half = side / 2;
        std::vector<std::uint8_t> next(static_cast<std::size_t>(half * half * 4));
        for (int y = 0; y < half; ++y) {
            for (int x = 0; x < half; ++x) {
                for (int c = 0; c < 4; ++c) {
                    const auto at = [&](int px, int py) {
                        return static_cast<int>(level[static_cast<std::size_t>((py * side + px) * 4 + c)]);
                    };
                    next[static_cast<std::size_t>((y * half + x) * 4 + c)] =
                        static_cast<std::uint8_t>((at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) +
                                                   at(2 * x + 1, 2 * y + 1) + 2) /
                                                  4);
                }
            }
        }
        level.swap(next);
    }
    return id;
}

GLuint MakeFontTexture() {
    std::vector<std::uint8_t> pixels(128 * 64 * 4, 255);
    for (int i = 0; i < 128 * 64; ++i) {
        pixels[static_cast<std::size_t>(i * 4 + 3)] = 0;
    }
    for (int glyph = 0; glyph < kFontCount; ++glyph) {
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 5; ++x) {
                if ((kFont[glyph][y] >> (4 - x) & 1) != 0) {
                    pixels[static_cast<std::size_t>(((glyph / 16 * 8 + y) * 128 + glyph % 16 * 8 + x) * 4 + 3)] = 255;
                }
            }
        }
    }
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    sceGxmTransferFinish();
    return id;
}

struct Target {
    GLuint texture = 0, framebuffer = 0;
};

Target MakeTarget(int width, int height) {
    Target target;
    glGenTextures(1, &target.texture);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &target.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        Fail("a render target is incomplete");
    }
    return target;
}

GLuint g_vertexBuffer = 0;

void DrawVertices(const std::vector<Vertex> &vertices, bool flat) {
    glBindBuffer(GL_ARRAY_BUFFER, g_vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(),
                 GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, flat ? 2 : 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offsetof(Vertex, u)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
}

// Pixels of a width x height target, origin top left, y down.
void UseFlat(Shader shader, int width, int height, float alpha) {
    const Program &p = Get(shader);
    glUseProgram(p.id);
    const float sx = 2.f / static_cast<float>(width), sy = -2.f / static_cast<float>(height);
    if (shader == Shader::Plain) {
        glUniform4f(p.screen, sx, sy, -1.f, 1.f);
    } else {
        const float mvp[16] = {sx, 0, 0, 0, 0, sy, 0, 0, 0, 0, 1, 0, -1, 1, 0, 1};
        glUniformMatrix4fv(p.mvp, 1, GL_FALSE, mvp);
    }
    glUniform4f(p.tint, 1.f, 1.f, 1.f, alpha);
}

void Text(int x, int y, int scale, const char *text) {
    std::vector<Vertex> v;
    const float size = static_cast<float>(8 * scale);
    float left = static_cast<float>(x);
    const float top = static_cast<float>(y);
    for (; *text != '\0'; ++text, left += static_cast<float>(6 * scale)) {
        const int glyph = *text - kFontFirst;
        if (glyph <= 0 || glyph >= kFontCount) {
            continue;
        }
        const float u = static_cast<float>(glyph % 16) / 16.f, w = static_cast<float>(glyph / 16) / 8.f;
        const Vertex a{left, top, 0, u, w}, b{left + size, top, 0, u + 1.f / 16.f, w},
            c{left, top + size, 0, u, w + 0.125f}, d{left + size, top + size, 0, u + 1.f / 16.f, w + 0.125f};
        v.insert(v.end(), {a, b, c, c, b, d});
    }
    if (v.empty()) {
        return;
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindTexture(GL_TEXTURE_2D, g_fontTexture);
    UseFlat(Shader::Plain, kWidth, kHeight, 1.f);
    DrawVertices(v, true);
    glDisable(GL_BLEND);
}

void ShowProgress(const char *what, const char *part, int number, int count) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kWidth, kHeight);
    glClearColor(0.03f, 0.04f, 0.08f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    char line[64];
    std::snprintf(line, sizeof(line), "%s %d OF %d", part, number, count);
    Text(48, 200, 4, "ANISOTROPY PROBE");
    Text(48, 250, 3, line);
    Text(48, 290, 3, what);
    Text(48, 420, 2, "THIS RUNS BY ITSELF. NOTHING TO PRESS YET.");
    Text(48, 446, 2, "IF THE APP CLOSES OR FREEZES: START IT AGAIN. IT GOES ON WHERE IT WAS.");
    vglSwapBuffers(GL_FALSE);
}

// ---- measuring ----

Target g_cells, g_screen;
bool g_flipped = false;
std::vector<std::uint8_t> g_pixels(static_cast<std::size_t>(kTarget *kTarget * 4));

// Draws cells with the bound texture and its words as they are, and reads the picture back.
void DrawBound(Shader shader, const std::vector<Vertex> &vertices) {
    glBindFramebuffer(GL_FRAMEBUFFER, g_cells.framebuffer);
    glViewport(0, 0, kTarget, kTarget);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    UseFlat(shader, kTarget, kTarget, 1.f);
    DrawVertices(vertices, shader == Shader::Plain);
    glFinish();
    glReadPixels(0, 0, kTarget, kTarget, GL_RGBA, GL_UNSIGNED_BYTE, g_pixels.data());
}

void DrawCells(const Variant &variant, GLuint texture, const std::vector<Cell> &cells) {
    std::vector<Vertex> vertices;
    vertices.reserve(cells.size() * 6);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        AppendCell(vertices, static_cast<int>(i), cells[i]);
    }
    Apply(variant, texture);
    DrawBound(variant.shader, vertices);
}

// Which way up the picture comes back: one magnified cell of the coarse, bright levels in the top row, nothing at the
// bottom.
void FindOrientation() {
    DrawCells(kVariants[0], g_levelTexture, std::vector<Cell>(1, Cell{40.f, 40.f, 0.f, 128.5f, 128.5f}));
    const int upright = ReadCell(g_pixels.data(), 0, false), turned = ReadCell(g_pixels.data(), 0, true);
    g_flipped = turned > upright;
    Log("ORIENTATION: upright %d turned %d -> %s", upright, turned, g_flipped ? "turned" : "upright");
    if (std::max(upright, turned) < 100 || std::min(upright, turned) > 20) {
        Fail("the read-back picture is not what was drawn");
    }
}

void MeasureKernels(const Variant &variant, GLuint texture, const std::vector<Cell> &cells, const char *name,
                    Kernel *out) {
    DrawCells(variant, texture, cells);
    for (int r = 0; r < kRatioCount; ++r) {
        float samples[kPhases];
        char curve[kPhases + 1]{};
        for (int i = 0; i < kPhases; ++i) {
            const int value = ReadCell(g_pixels.data(), r * kPhases + i, g_flipped);
            samples[i] = static_cast<float>(value) / 255.f;
            curve[i] = value < 6 ? '.' : static_cast<char>('0' + std::min(value * 10 / 256, 9));
        }
        out[r] = MeasureKernel(samples);
        Log("  %s %4.1f:1 level0 %.2f peak %.2f taps %.2f span %.2f ramp %d |%s|", name,
            static_cast<double>(kRatios[r]), static_cast<double>(out[r].weight), static_cast<double>(out[r].peak),
            static_cast<double>(out[r].taps), static_cast<double>(out[r].span), out[r].ramp, curve);
    }
}

void LogWords(const Variant &variant) {
    const std::uint32_t *w = Apply(variant, g_floorTexture);
    Log("  words %08x %08x %08x %08x validate %08x", static_cast<unsigned>(w[0]), static_cast<unsigned>(w[1]),
        static_cast<unsigned>(w[2]), static_cast<unsigned>(w[3]),
        static_cast<unsigned>(sceGxmTextureValidate(vglGetGxmTexture(GL_TEXTURE_2D))));
}

// What GXM's own setters say to the filter value 2 (on a copy, never drawn).
void LogSetters() {
    glBindTexture(GL_TEXTURE_2D, g_floorTexture);
    SceGxmTexture copy = *vglGetGxmTexture(GL_TEXTURE_2D);
    const int minResult = sceGxmTextureSetMinFilter(&copy, static_cast<SceGxmTextureFilter>(2));
    const int magResult = sceGxmTextureSetMagFilter(&copy, static_cast<SceGxmTextureFilter>(2));
    std::uint32_t word = 0;
    std::memcpy(&word, &copy, sizeof(word));
    Log("SETTERS: SetMinFilter(2) %08x SetMagFilter(2) %08x word0 %08x validate %08x", static_cast<unsigned>(minResult),
        static_cast<unsigned>(magResult), static_cast<unsigned>(word),
        static_cast<unsigned>(sceGxmTextureValidate(&copy)));
}

// ---- texture kinds, read-back and sweep ----

// A block of GPU memory the probe owns, borrowed from an ordinary texture. The second aligned megabyte holds the
// texels, the first is where swept palette addresses may point.
constexpr std::uint32_t kMegabyte = 1024 * 1024;
GLuint g_blockTexture = 0;
std::uint32_t g_blockBase = 0;

void MakeBlock() {
    glGenTextures(1, &g_blockTexture);
    glBindTexture(GL_TEXTURE_2D, g_blockTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1024, 1024, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    sceGxmTransferFinish();
    void *data = vglGetTexDataPointer(GL_TEXTURE_2D);
    if (data == nullptr) {
        Fail("no memory for the texture kinds");
    }
    const auto start = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(data));
    g_blockBase = (start + kMegabyte - 1) & ~(kMegabyte - 1);
}

std::uint32_t TexelAddress() {
    return g_blockBase + kMegabyte;
}

void LoadKind(const Kind &kind) {
    glFinish(); // nothing may still read the block
    const std::vector<std::uint8_t> data = MakeQuickTexture(kind);
    std::memcpy(reinterpret_cast<void *>(static_cast<std::uintptr_t>(TexelAddress())), data.data(), data.size());
}

const std::vector<Vertex> &QuickVertices() {
    static const std::vector<Vertex> vertices = [] {
        std::vector<Vertex> v;
        const std::vector<Cell> cells = QuickCells();
        for (std::size_t i = 0; i < cells.size(); ++i) {
            AppendCell(v, static_cast<int>(i), cells[i]);
        }
        return v;
    }();
    return vertices;
}

// highBits: bits 29 and 30 of word 0, which GXM clears; the hook below puts them into its context.
Measurement MeasureQuick(const Words &words, std::uint32_t highBits = 0) {
    glBindTexture(GL_TEXTURE_2D, g_blockTexture);
    std::memcpy(BoundWords(), words.w, sizeof(words.w));
    g_hook.orBits = highBits;
    DrawBound(Shader::Plain, QuickVertices());
    g_hook.orBits = 0;
    return ReadQuick([](int cell, int channel) { return ReadCell(g_pixels.data() + channel, cell, g_flipped); });
}

bool LooksAnisotropic(const Summary &s) {
    return s.gain >= 0.2f && std::fabs(s.squareShift) < 0.2f;
}

void RunKind(int index) {
    const Kind &kind = kKinds[index];
    const std::string step = "kind-" + std::to_string(index);
    if (const char *text = FindState('+', step)) {
        g_hardwareWorks = g_hardwareWorks || std::strstr(text, "works") == text + 1;
        return;
    }
    if (!BeginStep(step)) {
        return;
    }
    ShowProgress(kind.label, "TEXTURE KIND", index + 1, kKindCount);
    LoadKind(kind);
    Words words = MakeWords(kind, TexelAddress());
    const Measurement base = MeasureQuick(words);
    Log("KIND %d %s: words %08x %08x %08x %08x, levels 1:1 %.2f 2:1 %.2f 4:1 %.2f 8:1 %.2f square %.2f, taps %.2f at "
        "1.3:1",
        index, kind.label, static_cast<unsigned>(words.w[0]), static_cast<unsigned>(words.w[1]),
        static_cast<unsigned>(words.w[2]), static_cast<unsigned>(words.w[3]), static_cast<double>(base.level[0][0]),
        static_cast<double>(base.level[0][2]), static_cast<double>(base.level[0][3]),
        static_cast<double>(base.level[0][4]), static_cast<double>(base.squareLevel[0]),
        static_cast<double>(base.majorV[1].taps));
    if (std::fabs(base.level[0][0]) > 0.3f || std::fabs(base.level[0][2] - 1.f) > 0.3f ||
        std::fabs(base.level[0][3] - 2.f) > 0.3f) {
        Log("  THIS KIND DOES NOT READ AS EXPECTED, its results below mean nothing");
    }
    bool works = false;
    for (std::uint32_t ratio = 1; ratio <= 4; ++ratio) {
        SetFilter(words.w[0], 2, 2, ratio, 0);
        const Measurement m = MeasureQuick(words);
        const Summary s = Judge(m, base);
        works = works || LooksAnisotropic(s);
        Log("  %2dx: word0 %08x finer %.2f square %.2f taps %.2f at %.0f:1 (4:1 level %.2f, 8:1 %.2f, 16:1 %.2f) %s%s",
            1 << ratio, static_cast<unsigned>(words.w[0]), static_cast<double>(s.gain),
            static_cast<double>(s.squareShift), static_cast<double>(s.taps), static_cast<double>(s.tapRatio),
            static_cast<double>(m.level[0][3]), static_cast<double>(m.level[0][4]), static_cast<double>(m.level[0][5]),
            Name(s.verdict), LooksAnisotropic(s) ? "  <<<<< WORKS" : "");
    }
    g_hardwareWorks = g_hardwareWorks || works;
    EndStep(step, works ? "works" : "nothing");
}

// Follows the words of one draw: what GXM keeps in its context, and what it writes for the GPU.
void RunReadBack() {
    const std::string step = "read-back";
    if (!BeginStep(step)) {
        return;
    }
    for (int index : {0, 1}) {
        LoadKind(kKinds[index]);
        Words words = MakeWords(kKinds[index], TexelAddress());
        SetFilter(words.w[0], 2, 2, 1, 0);
        g_hook = {};
        g_hook.watch = true;
        MeasureQuick(words);
        g_hook.watch = false;
        Log("READ-BACK %s: given %08x, GXM context %s %08x at +0x%x, GPU data %s %08x (%d copies in %d bytes)",
            kKinds[index].label, static_cast<unsigned>(words.w[0]), g_hook.contextFound ? "holds" : "NOT FOUND",
            static_cast<unsigned>(g_hook.contextWord), static_cast<unsigned>(g_hook.contextOffset),
            g_hook.gpuCopies > 0 ? "holds" : "NOT FOUND", static_cast<unsigned>(g_hook.gpuWord), g_hook.gpuCopies,
            static_cast<int>(g_hook.gpuBytes));
    }
    EndStep(step);
}

constexpr int kMaxSweepCrashes = 4;

int SweepCrashes() {
    int count = 0;
    for (std::size_t at = g_state.find("\n-sweep"); at != std::string::npos; at = g_state.find("\n-sweep", at + 1)) {
        ++count;
    }
    return count;
}

struct Sweep {
    std::string name;
    Words set; // the full 2x setting
    Words plain;
    Measurement base;
    std::vector<SweepBit> bits;
    int changed = 0, tried = 0;
};

Measurement MeasureToggled(const Words &from, const SweepBit *a, const SweepBit *b) {
    Words words = from;
    std::uint32_t high = 0;
    for (const SweepBit *bit : {a, b}) {
        if (bit != nullptr) {
            (bit->word == 0 && bit->bit >= 29 ? high : words.w[bit->word]) ^= 1u << bit->bit;
        }
    }
    return MeasureQuick(words, high);
}

void TryBits(Sweep &sweep, const std::string &name, const SweepBit *a, const SweepBit *b) {
    if (FindState('-', name) != nullptr) {
        return;
    }
    AppendLine(kStepPath, name.c_str(), "w");
    const Measurement m = MeasureToggled(sweep.set, a, b);
    ++sweep.tried;
    const float change = LargestChange(m, sweep.base);
    if (change < 0.1f) {
        return;
    }
    ++sweep.changed;
    const Summary s = Judge(m, sweep.base);
    // A bit may move the plain setting just as much; only the difference between the two is the ratio's work.
    const Measurement plain = MeasureToggled(sweep.plain, a, b);
    const Summary own = Judge(m, plain);
    const bool works = LooksAnisotropic(own) && own.taps >= 1.3f;
    if (b == nullptr || works || LargestChange(m, plain) >= 0.1f) {
        Log("  %s: word %d bit %d%s: change %.2f, 2:1 %.2f 4:1 %.2f 8:1 %.2f square %.2f; against the same bits "
            "without the ratio: finer %.2f taps "
            "%.2f %s%s",
            name.c_str(), a->word, a->bit,
            b != nullptr ? (" and word " + std::to_string(b->word) + " bit " + std::to_string(b->bit)).c_str() : "",
            static_cast<double>(change), static_cast<double>(m.level[0][2]), static_cast<double>(m.level[0][3]),
            static_cast<double>(m.level[0][4]), static_cast<double>(m.squareLevel[0]), static_cast<double>(own.gain),
            static_cast<double>(own.taps), Name(s.verdict), works ? "  <<<<< WORKS" : "");
    }
    g_hardwareWorks = g_hardwareWorks || works;
}

void RunSweep(int kindIndex, bool pairs) {
    const Kind &kind = kKinds[kindIndex];
    Sweep sweep;
    sweep.name = "sweep-" + std::to_string(kindIndex);
    sweep.bits = SweepBits(kind.layout);
    sweep.plain = MakeWords(kind, TexelAddress());
    sweep.plain.w[3] |= g_blockBase >> 6; // so that every swept palette bit still points into the block
    sweep.set = sweep.plain;
    SetFilter(sweep.set.w[0], 2, 2, 1, 0);
    LoadKind(kind);
    sweep.base = MeasureQuick(sweep.plain);
    const int count = static_cast<int>(sweep.bits.size());
    for (int first = -1; first < (pairs ? count - 1 : 0); ++first) {
        const std::string step = sweep.name + (first < 0 ? "-single" : "-" + std::to_string(first));
        const auto single = [&](int bit) { return sweep.name + "-single:" + std::to_string(bit); };
        if (first >= 0 && FindState('-', single(first)) != nullptr) {
            continue; // this bit alone ends the app
        }
        if (SweepCrashes() >= kMaxSweepCrashes) {
            Log("SWEEP %s: STOPPED, %d of its settings ended the app", sweep.name.c_str(), SweepCrashes());
            return;
        }
        if (!BeginStep(step)) {
            continue;
        }
        ShowProgress(kind.label, first < 0 ? "SINGLE BITS" : "PAIRS OF BITS", std::max(first, 0) + 1, count);
        for (int second = first + 1; second < count; ++second) {
            if (first < 0) {
                TryBits(sweep, single(second), &sweep.bits[static_cast<std::size_t>(second)], nullptr);
            } else if (FindState('-', single(second)) == nullptr) {
                TryBits(sweep, step + ":" + std::to_string(second), &sweep.bits[static_cast<std::size_t>(first)],
                        &sweep.bits[static_cast<std::size_t>(second)]);
            }
        }
        EndStep(step);
    }
    Log("SWEEP %s %s: %d settings tried in this start, %d changed anything", sweep.name.c_str(), kind.label,
        sweep.tried, sweep.changed);
}

void Measure(int index) {
    const Variant &variant = kVariants[index];
    Result &result = g_results[index];
    Measurement &m = result.measurement;
    DrawCells(variant, g_levelTexture, LodCells());
    for (int a = 0; a < kAngleCount; ++a) {
        for (int r = 0; r < kRatioCount; ++r) {
            m.level[a][r] = static_cast<float>(ReadCell(g_pixels.data(), a * kRatioCount + r, g_flipped)) / kLevelStep;
        }
        Log("  level, long axis at %2.0f deg: 1:1 %.2f  1.3:1 %.2f  2:1 %.2f  4:1 %.2f  8:1 %.2f  16:1 %.2f",
            static_cast<double>(kAngles[a]), static_cast<double>(m.level[a][0]), static_cast<double>(m.level[a][1]),
            static_cast<double>(m.level[a][2]), static_cast<double>(m.level[a][3]), static_cast<double>(m.level[a][4]),
            static_cast<double>(m.level[a][5]));
    }
    for (int i = 0; i < 2; ++i) {
        m.squareLevel[i] =
            static_cast<float>(ReadCell(g_pixels.data(), kAngleCount * kRatioCount + i, g_flipped)) / kLevelStep;
    }
    Log("  level, square footprint: 2x2 %.2f  4x4 %.2f", static_cast<double>(m.squareLevel[0]),
        static_cast<double>(m.squareLevel[1]));
    MeasureKernels(variant, g_rowTexture, MajorKernelCells(false), "long axis v", m.majorV);
    MeasureKernels(variant, g_columnTexture, MajorKernelCells(true), "long axis u", m.majorU);
    MeasureKernels(variant, g_columnTexture, MinorKernelCells(), "short axis u", m.minor);
    result.summary = Judge(m, g_results[0].measurement);
    result.measured = true;
}

// GPU time of 12 blended full-screen layers with one constant footprint, the middle of 7 runs. Blending keeps the tile
// renderer from throwing hidden layers away.
void Time(int index) {
    constexpr int layers = 12, runs = 7;
    constexpr float ratios[4] = {1.f, 2.f, 4.f, 8.f};
    const Variant &variant = kVariants[index];
    for (int r = 0; r < 4; ++r) {
        const float right = static_cast<float>(kWidth) / 512.f,
                    bottom = static_cast<float>(kHeight) * ratios[r] / 512.f;
        std::vector<Vertex> v;
        for (int layer = 0; layer < layers; ++layer) {
            const float shift = static_cast<float>(layer) * 0.37f;
            const Vertex a{0, 0, 0, shift, shift}, b{kWidth, 0, 0, shift + right, shift},
                c{0, kHeight, 0, shift, shift + bottom}, d{kWidth, kHeight, 0, shift + right, shift + bottom};
            v.insert(v.end(), {a, b, c, c, b, d});
        }
        std::uint64_t times[runs];
        for (std::uint64_t &time : times) {
            glFinish();
            const std::uint64_t start = sceKernelGetProcessTimeWide();
            glBindFramebuffer(GL_FRAMEBUFFER, g_screen.framebuffer);
            glViewport(0, 0, kWidth, kHeight);
            glClear(GL_COLOR_BUFFER_BIT);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            Apply(variant, g_floorTexture);
            UseFlat(variant.shader, kWidth, kHeight, 0.5f);
            DrawVertices(v, variant.shader == Shader::Plain);
            glFinish();
            time = sceKernelGetProcessTimeWide() - start;
            glDisable(GL_BLEND);
        }
        std::sort(times, times + runs);
        g_results[index].milliseconds[r] = static_cast<float>(times[runs / 2]) / 1000.f;
    }
    const float *t = g_results[index].milliseconds, *base = g_results[0].milliseconds;
    Log("  time of %d layers, ms: 1:1 %.2f  2:1 %.2f  4:1 %.2f  8:1 %.2f (reference %.2f %.2f %.2f %.2f)", layers,
        static_cast<double>(t[0]), static_cast<double>(t[1]), static_cast<double>(t[2]), static_cast<double>(t[3]),
        static_cast<double>(base[0]), static_cast<double>(base[1]), static_cast<double>(base[2]),
        static_cast<double>(base[3]));
}

std::string VariantStep(int index) {
    return "variant-" + std::to_string(index);
}

// A finished variant of an earlier start: its verdict and times are in the state file, for the floor view and the
// summary.
bool RestoreVariant(int index) {
    const char *text = FindState('+', VariantStep(index));
    int verdict = 0;
    Result &r = g_results[index];
    float *t = r.milliseconds;
    if (text == nullptr || std::sscanf(text, " %d %f %f %f %f %f %f %f", &verdict, &r.summary.gain, &r.summary.taps,
                                       &r.summary.tapRatio, &t[0], &t[1], &t[2], &t[3]) != 8) {
        return false;
    }
    r.summary.verdict = static_cast<Verdict>(verdict);
    r.measured = true;
    return true;
}

void RunVariant(int index) {
    const Variant &variant = kVariants[index];
    if (Get(variant.shader).id == 0) {
        Log("VARIANT %d %s: SKIPPED, its shader was not compiled", index, variant.label);
        return;
    }
    // The reference is needed to judge the others, so every start measures it again.
    if ((RestoreVariant(index) && index != 0) || (index != 0 && !BeginStep(VariantStep(index)))) {
        return;
    }
    ShowProgress(variant.label, "VARIANT", index + 1, kVariantCount);
    Log("VARIANT %d %s (%s)", index, variant.label, kShaderNames[static_cast<int>(variant.shader)]);
    LogWords(variant);
    Measure(index);
    Time(index);
    const Result &r = g_results[index];
    const Summary &s = r.summary;
    Log("  VERDICT %s: up to %.2f levels finer, square footprint %.2f, taps %.2f at %.0f:1", Name(s.verdict),
        static_cast<double>(s.gain), static_cast<double>(s.squareShift), static_cast<double>(s.taps),
        static_cast<double>(s.tapRatio));
    if (index != 0) {
        char result[160];
        std::snprintf(result, sizeof(result), "%d %.3f %.3f %.1f %.3f %.3f %.3f %.3f", static_cast<int>(s.verdict),
                      static_cast<double>(s.gain), static_cast<double>(s.taps), static_cast<double>(s.tapRatio),
                      static_cast<double>(r.milliseconds[0]), static_cast<double>(r.milliseconds[1]),
                      static_cast<double>(r.milliseconds[2]), static_cast<double>(r.milliseconds[3]));
        EndStep(VariantStep(index), result);
    }
}

// ---- the floor ----

std::vector<Vertex> MakeCorridor() {
    std::vector<Vertex> v;
    const auto quad = [&](const Vertex &a, const Vertex &b, const Vertex &c, const Vertex &d) {
        v.insert(v.end(), {a, b, c, c, b, d});
    };
    constexpr float nearZ = -0.4f, farZ = -40.f, side = 1.6f, top = 1.6f, floor = -1.f;
    quad({-side, floor, nearZ, 0, 0}, {side, floor, nearZ, 1.6f, 0}, {-side, floor, farZ, 0, 20},
         {side, floor, farZ, 1.6f, 20});
    quad({-side, top, nearZ, 0, 0}, {-side, floor, nearZ, 1.3f, 0}, {-side, top, farZ, 0, 20},
         {-side, floor, farZ, 1.3f, 20});
    quad({side, floor, nearZ, 0, 0}, {side, top, nearZ, 1.3f, 0}, {side, floor, farZ, 0, 20},
         {side, top, farZ, 1.3f, 20});
    return v;
}

void DrawCorridor(const Variant &variant, int left, int width, const std::vector<Vertex> &corridor) {
    glViewport(left, kTextBand, width, kHeight - 2 * kTextBand); // the text bands stay black
    Apply(variant, g_floorTexture);
    const Program &p = Get(variant.shader);
    glUseProgram(p.id);
    constexpr float zoom = 1.4f, zNear = 0.1f, zFar = 100.f;
    const float aspect = static_cast<float>(width) / static_cast<float>(kHeight - 2 * kTextBand);
    const float mvp[16] = {zoom / aspect,
                           0,
                           0,
                           0,
                           0,
                           zoom,
                           0,
                           0,
                           0,
                           0,
                           (zFar + zNear) / (zNear - zFar),
                           -1,
                           0,
                           0,
                           2 * zFar * zNear / (zNear - zFar),
                           0};
    glUniformMatrix4fv(p.mvp, 1, GL_FALSE, mvp);
    glUniform4f(p.tint, 1.f, 1.f, 1.f, 1.f);
    DrawVertices(corridor, false);
    glViewport(0, 0, kWidth, kHeight);
}

bool CanShow(int index) {
    return g_results[index].measured && kVariants[index].shader != Shader::Plain;
}

void Mark(int index, const char *opinion, const char *brief, std::string &note) {
    Log("OWNER: variant %d %s: %s", index, kVariants[index].label, opinion);
    note = std::string("NOTED: ") + brief;
}

void Show() {
    const std::vector<Vertex> corridor = MakeCorridor();
    int current = kVariantCount - 1;
    for (int i = kVariantCount - 1; i > 0; --i) { // the first variant that really filters, the hardware ones come first
        if (CanShow(i) && g_results[i].summary.verdict == Verdict::Anisotropic) {
            current = i;
        }
    }
    const bool found = CanShow(current) && g_results[current].summary.verdict == Verdict::Anisotropic;
    if (!CanShow(current)) {
        current = 0;
    }
    bool split = true;
    unsigned previous = ~0u;
    std::string note;
    for (;;) {
        SceCtrlData input{};
        sceCtrlPeekBufferPositive(0, &input, 1);
        const unsigned pressed = input.buttons & ~previous;
        previous = input.buttons;
        if ((pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) != 0) {
            const int step = (pressed & SCE_CTRL_RIGHT) != 0 ? 1 : kVariantCount - 1;
            do {
                current = (current + step) % kVariantCount;
            } while (!CanShow(current) && current != 0);
            note.clear();
        }
        if ((pressed & SCE_CTRL_RTRIGGER) != 0) {
            split = !split;
        }
        if ((pressed & SCE_CTRL_TRIANGLE) != 0) {
            Mark(current, "SHARPER AND CLEAN", "SHARPER", note);
        }
        if ((pressed & SCE_CTRL_SQUARE) != 0) {
            Mark(current, "NO DIFFERENCE", "SAME", note);
        }
        if ((pressed & SCE_CTRL_CIRCLE) != 0) {
            Mark(current, "BLOCKY, SHIMMERING OR BROKEN", "BROKEN", note);
        }
        if ((pressed & SCE_CTRL_START) != 0) {
            Log("END: left by the owner");
            sceKernelExitProcess(0);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, kWidth, kHeight);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (!found) {
            Text(48, 180, 4, "FINISHED");
            Text(48, 240, 3, "NOTHING FILTERS ANISOTROPICALLY");
            Text(48, 276, 3, "SO THERE IS NOTHING TO JUDGE");
            Text(48, 340, 2, "PLEASE SEND THE LOG. START: EXIT");
            vglSwapBuffers(GL_FALSE);
            continue;
        }
        const bool reference = (input.buttons & SCE_CTRL_LTRIGGER) != 0;
        if (split) {
            DrawCorridor(kVariants[0], 0, kWidth / 2 - 2, corridor);
            DrawCorridor(kVariants[reference ? 0 : current], kWidth / 2 + 2, kWidth / 2 - 2, corridor);
            Text(16, 36, 2, kVariants[0].label);
            Text(kWidth / 2 + 16, 36, 2, kVariants[reference ? 0 : current].label);
        } else {
            DrawCorridor(kVariants[reference ? 0 : current], 0, kWidth, corridor);
            Text(16, 36, 2, kVariants[reference ? 0 : current].label);
        }
        const Result &result = g_results[current];
        char line[96];
        std::snprintf(line, sizeof(line), "MEASURED: %s, %.1f TAPS, 4:1 TIME %+.0f%%", Name(result.summary.verdict),
                      static_cast<double>(result.summary.taps),
                      static_cast<double>(
                          (result.milliseconds[2] / std::max(g_results[0].milliseconds[2], 0.001f) - 1.f) * 100.f));
        Text(16, 12, 2, line);
        Text(730, 12, 2, note.c_str());
        Text(16, 492, 2, "LEFT/RIGHT: VARIANT   HOLD L: REFERENCE   R: SPLIT/FULL   START: EXIT");
        Text(16, 516, 2, "TRIANGLE: SHARPER, CLEAN   SQUARE: NO DIFFERENCE   CIRCLE: BLOCKY/BROKEN");
        vglSwapBuffers(GL_FALSE);
    }
}

} // namespace

// The linker sends vitaGL's calls of these two GXM functions here (-Wl,--wrap, CMakeLists.txt). They always do the real
// call.
extern "C" {
int __real_sceGxmSetFragmentTexture(SceGxmContext *context, unsigned int index, const SceGxmTexture *texture);
int __wrap_sceGxmSetFragmentTexture(SceGxmContext *context, unsigned int index, const SceGxmTexture *texture);
int __real_sceGxmDraw(SceGxmContext *context, SceGxmPrimitiveType type, SceGxmIndexFormat format, const void *indices,
                      unsigned int count);
int __wrap_sceGxmDraw(SceGxmContext *context, SceGxmPrimitiveType type, SceGxmIndexFormat format, const void *indices,
                      unsigned int count);
}

// GXM's context keeps the four words. Words 1 to 3 are unique enough to find them, whatever the system version's
// layout.
int __wrap_sceGxmSetFragmentTexture(SceGxmContext *context, unsigned int index, const SceGxmTexture *texture) {
    const int result = __real_sceGxmSetFragmentTexture(context, index, texture);
    if (!g_hook.watch && g_hook.orBits == 0) {
        return result;
    }
    std::memcpy(g_hook.given, texture, sizeof(g_hook.given));
    auto *words = reinterpret_cast<std::uint32_t *>(context);
    for (std::uint32_t i = 0; i + 4 <= kContextBytes / 4; ++i) {
        if (std::memcmp(&words[i + 1], &g_hook.given[1], 12) == 0) {
            words[i] |= g_hook.orBits;
            g_hook.contextFound = true;
            g_hook.contextWord = words[i];
            g_hook.contextOffset = i * 4;
            break;
        }
    }
    return result;
}

// Reading the library showed the write position of the fragment data at +0x30 of the context (3.74). What a draw adds
// there is what the GPU reads. Only looked at when both ends are inside one block of our own memory.
int __wrap_sceGxmDraw(SceGxmContext *context, SceGxmPrimitiveType type, SceGxmIndexFormat format, const void *indices,
                      unsigned int count) {
    const auto *position =
        reinterpret_cast<std::uint32_t *const *>(reinterpret_cast<const std::uint8_t *>(context) + 0x30);
    const std::uint32_t *from = *position;
    const int result = __real_sceGxmDraw(context, type, format, indices, count);
    const std::uint32_t *to = *position;
    if (!g_hook.watch || from == nullptr || to <= from || to - from > 0x4000) {
        return result;
    }
    SceKernelMemBlockInfo info{};
    info.size = sizeof(info);
    if (sceKernelGetMemBlockInfoByAddr(const_cast<std::uint32_t *>(from), &info) < 0 ||
        reinterpret_cast<const std::uint8_t *>(to) >
            static_cast<const std::uint8_t *>(info.mappedBase) + info.mappedSize) {
        return result;
    }
    g_hook.gpuBytes += static_cast<std::uint32_t>((to - from) * 4);
    for (const std::uint32_t *word = from; word + 4 <= to; ++word) {
        if (std::memcmp(word + 1, &g_hook.given[1], 12) == 0) {
            g_hook.gpuWord = *word;
            ++g_hook.gpuCopies;
        }
    }
    return result;
}

int main() {
    sceIoMkdir(kDirectory, 0777);
    g_state = "\n" + ReadText(kStatePath);
    std::string died = ReadText(kStepPath);
    while (!died.empty() && died.back() == '\n') {
        died.pop_back();
    }
    if (FindState('+', "all") != nullptr) { // the last run was complete: start a new one and keep its log
        sceIoRemove(kStatePath);
        sceIoRemove(kOldLogPath);
        sceIoRename(kLogPath, kOldLogPath);
        g_state = "\n";
        died.clear();
    }
    sceIoRemove(kStepPath);
    AppendLine(kLogPath, "ANISOTROPY PROBE, format 2", g_state.size() <= 1 && died.empty() ? "w" : "a");
    if (!died.empty()) {
        AddState('-', died);
        Log("GOING ON: the last start ended in step %s, it is left out from now on", died.c_str());
    }

    vglInitExtended(0, kWidth, kHeight, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    glDisable(GL_DEPTH_TEST);
    glGenBuffers(1, &g_vertexBuffer);
    Log("CLOCKS: cpu %d bus %d gpu %d xbar %d MHz (the app sets none)", scePowerGetArmClockFrequency(),
        scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
    LoadBaked(Shader::Game, "app0:shaders/world_ffp.bin");
    LoadBaked(Shader::Plain, "app0:shaders/ui_2d.bin");
    SetGameUniforms(Get(Shader::Game).id);
    g_fontTexture = MakeFontTexture();
    ShowProgress("PREPARING", "PART", 0, 4);
    g_floorTexture = MakeFloorTexture();
    g_levelTexture = MakePatternTexture(Pattern::LevelCode);
    g_rowTexture = MakePatternTexture(Pattern::ImpulseRow);
    g_columnTexture = MakePatternTexture(Pattern::ImpulseColumn);
    g_cells = MakeTarget(kTarget, kTarget);
    g_screen = MakeTarget(kWidth, kHeight);
    MakeBlock();
    LogSetters();
    FindOrientation();
    RunVariant(0);

    // The most promising first, the settings that might end the app last.
    for (int i = 0; i < kKindCount; ++i) {
        RunKind(i);
    }
    RunReadBack();
    bool compiled = false;
    for (int i = 1; i < kVariantCount; ++i) {
        if (!compiled && kVariants[i].shader > Shader::Plain) {
            compiled = true;
            ShowProgress("COMPILING THE SHADER VARIANTS", "VARIANT", i + 1, kVariantCount);
            CompileAll();
        }
        RunVariant(i);
    }
    if (g_hardwareWorks) {
        Log("SWEEP: not needed, a texture kind above works");
    } else {
        RunSweep(1, true);  // DXT1 as type 0
        RunSweep(0, true);  // DXT1 as type 5, the game's own
        RunSweep(7, false); // PVRTC
        RunSweep(2, false); // uncompressed
    }

    Log("SUMMARY: hardware %s", g_hardwareWorks ? "WORKS, see the lines marked <<<<<" : "nothing found");
    for (int i = 0; i < kVariantCount; ++i) {
        const Result &r = g_results[i];
        Log("  %2d %-36s %-22s finer %.2f taps %.2f ms %.2f/%.2f/%.2f/%.2f", i, kVariants[i].label,
            r.measured ? Name(r.summary.verdict) : "NOT MEASURED", static_cast<double>(r.summary.gain),
            static_cast<double>(r.summary.taps), static_cast<double>(r.milliseconds[0]),
            static_cast<double>(r.milliseconds[1]), static_cast<double>(r.milliseconds[2]),
            static_cast<double>(r.milliseconds[3]));
    }
    AddState('+', "all");
    Log("DONE: all steps ran; the floor view follows");
    Show();
}
