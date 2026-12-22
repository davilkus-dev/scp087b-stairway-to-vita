// Anisotropy probe: a developer-only app (Title ID DAVG00092, never shipped) that settles in one console run whether
// the Vita's texture unit can filter anisotropically when the whole setting is written into the texture's control word.
// Why and what is known: docs/research/ANISOTROPIC_FILTERING.md. How to run it: README.md next to this file.
//
// The setting (control word 0, the word sceGxmSetFragmentTexture copies): min filter (bits 10-11) = 2, mag filter (bits
// 12-13) = 2 and the ratio in bits 14-16 (1 = 2x, 2 = 4x, 3 = 8x, 4 = 16x), all together. D-172 only ever drew the min
// filter alone.
//
// The run: every variant is measured on small cells with a known footprint (analysis.h), then timed, then shown on a
// floor beside plain trilinear. Everything goes to ux0:data/DAVG00087/aniso_probe.log. A step that kills the app is
// skipped on the next start (aniso_probe.step), so one bad variant cannot hide the others.

#include "analysis.h"
#include "engine/render/shader_binary.h"
#include "font.h"
#include "tap_shaders.h"

#include <psp2/ctrl.h>
#include <psp2/gxm.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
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
constexpr char kStepPath[] = "ux0:data/DAVG00087/aniso_probe.step";
constexpr char kSkipPath[] = "ux0:data/DAVG00087/aniso_probe.skip";

// ---- log and crash marker
// -----------------------------------------------------------------------------------------------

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

std::string g_skipped; // one step name per line: steps that killed the app before

bool BeginStep(const char *name) {
    if (("\n" + g_skipped).find(std::string("\n") + name + "\n") != std::string::npos) {
        Log("STEP %s: SKIPPED, it ended the app in an earlier run", name);
        return false;
    }
    AppendLine(kStepPath, name, "w");
    return true;
}

void EndStep() {
    sceIoRemove(kStepPath);
}

[[noreturn]] void Fail(const char *message) {
    Log("FAIL: %s", message);
    EndStep();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.65f, 0.f, 0.f, 1.f);
    for (;;) {
        glClear(GL_COLOR_BUFFER_BIT);
        vglSwapBuffers(GL_FALSE);
    }
}

// ---- programs
// -----------------------------------------------------------------------------------------------------------

enum class Shader { Game, Plain, Gradient, TwoTap, FourTap, Count };
constexpr const char *kShaderNames[] = {"world_ffp", "ui_2d", "gradient", "two-tap", "four-tap"};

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
void SetGameUniforms() {
    const GLuint id = Get(Shader::Game).id;
    glUseProgram(id);
    glUniform3f(glGetUniformLocation(id, "ambient"), 1.f, 1.f, 1.f);
    glUniform3f(glGetUniformLocation(id, "uvU0"), 1.f, 0.f, 0.f);
    glUniform3f(glGetUniformLocation(id, "uvV0"), 0.f, 1.f, 0.f);
    glUniform4f(glGetUniformLocation(id, "stage0Mode"), 0.f, 0.f, 1.f, 0.f);
    glUniform1f(glGetUniformLocation(id, "stage0Alpha"), 0.f);
    glUniform3f(glGetUniformLocation(id, "fogColor"), 0.f, 0.f, 0.f);
    glUniform2f(glGetUniformLocation(id, "fogParams"), 1.f, 0.f);
}

GLuint CompileStage(GLenum type, const char *text, const char *name) {
    const GLuint shader = glCreateShader(type);
    const GLint length = static_cast<GLint>(std::strlen(text));
    glShaderSource(shader, 1, &text, &length);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled == GL_TRUE) {
        return shader;
    }
    char info[400]{};
    glGetShaderInfoLog(shader, sizeof(info), nullptr, info);
    Log("COMPILE %s: failed: %s", name, info);
    return 0;
}

// vitaGL cannot report a missing compiler module: asking it to compile without one ends the app.
bool CompilerPresent() {
    SceIoStat stat{};
    return sceIoGetstat("ur0:data/libshacccg.suprx", &stat) >= 0 ||
           sceIoGetstat("ur0:data/external/libshacccg.suprx", &stat) >= 0;
}

void CompileTap(Shader shader, const char *fragmentText) {
    const char *name = kShaderNames[static_cast<int>(shader)];
    const std::string step = std::string("compile-") + name;
    if (!BeginStep(step.c_str())) {
        return;
    }
    const GLuint vertex = CompileStage(GL_VERTEX_SHADER, kTapVertex, "tap vertex");
    const GLuint fragment = vertex != 0 ? CompileStage(GL_FRAGMENT_SHADER, fragmentText, name) : 0;
    if (fragment != 0) {
        const GLuint id = glCreateProgram();
        glAttachShader(id, vertex);
        glAttachShader(id, fragment);
        glBindAttribLocation(id, 0, "position");
        glBindAttribLocation(id, 1, "uv0");
        glLinkProgram(id);
        GLint linked = GL_FALSE;
        glGetProgramiv(id, GL_LINK_STATUS, &linked);
        if (linked == GL_TRUE) {
            Get(shader) = {id, glGetUniformLocation(id, "mvp"), glGetUniformLocation(id, "tint"), -1};
        }
        Log("COMPILE %s: %s", name, linked == GL_TRUE ? "ok" : "link failed");
    }
    EndStep();
}

// ---- variants
// -----------------------------------------------------------------------------------------------------------

struct Variant {
    const char *label;
    Shader shader;
    std::uint32_t minFilter, magFilter, ratio; // ratio code, control word 0 bits 14-16
    int bias;                                  // eighths of a mip level
};

// From known to be harmless to never tried. The first one is the reference of all others.
constexpr Variant kVariants[] = {
    {"TRILINEAR (REFERENCE)", Shader::Game, 1, 1, 0, 0},
    {"TRILINEAR, BIAS -0.5 (GAME TODAY)", Shader::Game, 1, 1, 0, -4},
    {"TRILINEAR, BIAS -1", Shader::Game, 1, 1, 0, -8},
    {"MIN 2 ALONE (D-172 MODE 2)", Shader::Game, 2, 1, 0, 0},
    {"MIN 3 ALONE (D-172 MODE 3)", Shader::Game, 3, 1, 0, 0},
    {"MIN 2 + MAG 2, NO RATIO", Shader::Game, 2, 2, 0, 0},
    {"RATIO 2X ALONE", Shader::Game, 1, 1, 1, 0},
    {"MIN 2 + RATIO 2X", Shader::Game, 2, 1, 1, 0},
    {"HARDWARE 2X", Shader::Game, 2, 2, 1, 0},
    {"HARDWARE 4X", Shader::Game, 2, 2, 2, 0},
    {"HARDWARE 8X", Shader::Game, 2, 2, 3, 0},
    {"HARDWARE 16X", Shader::Game, 2, 2, 4, 0},
    {"PLAIN LOOKUP, TRILINEAR", Shader::Plain, 1, 1, 0, 0},
    {"PLAIN LOOKUP, HARDWARE 2X", Shader::Plain, 2, 2, 1, 0},
    {"PLAIN LOOKUP, HARDWARE 4X", Shader::Plain, 2, 2, 2, 0},
    {"GRADIENTS, TRILINEAR", Shader::Gradient, 1, 1, 0, 0},
    {"GRADIENTS + HARDWARE 4X", Shader::Gradient, 2, 2, 2, 0},
    {"SHADER, 2 TAPS", Shader::TwoTap, 1, 1, 0, 0},
    {"SHADER, 4 TAPS", Shader::FourTap, 1, 1, 0, 0},
};
constexpr int kVariantCount = static_cast<int>(sizeof(kVariants) / sizeof(kVariants[0]));

struct Result {
    bool measured = false;
    Measurement measurement;
    Summary summary;
    float milliseconds[4]{};
};
Result g_results[kVariantCount];

constexpr std::uint32_t kFilterMask = 0x00000c00u | 0x00003000u | 0x0001c000u | 0x07e00000u;

// Writes the variant into the bound texture's control word. vitaGL copies the four words as they are at every draw.
std::uint32_t *Apply(const Variant &v) {
    auto *words = reinterpret_cast<std::uint32_t *>(vglGetGxmTexture(GL_TEXTURE_2D));
    if (words == nullptr) {
        Fail("vitaGL gave no texture descriptor");
    }
    words[0] = (words[0] & ~kFilterMask) | v.minFilter << 10 | v.magFilter << 12 | v.ratio << 14 |
               static_cast<std::uint32_t>(31 + v.bias) << 21;
    return words;
}

// ---- textures and drawing
// -----------------------------------------------------------------------------------------------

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
GLuint g_floorTexture = 0, g_fontTexture = 0;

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

void ShowProgress(const char *what, int number, int count) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kWidth, kHeight);
    glClearColor(0.03f, 0.04f, 0.08f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    char line[64];
    std::snprintf(line, sizeof(line), "STEP %d OF %d", number, count);
    Text(48, 200, 4, "ANISOTROPY PROBE");
    Text(48, 250, 3, line);
    Text(48, 290, 3, what);
    vglSwapBuffers(GL_FALSE);
}

// ---- measuring
// ----------------------------------------------------------------------------------------------------------

Target g_cells, g_screen;
GLuint g_levelTexture = 0, g_rowTexture = 0, g_columnTexture = 0;
bool g_flipped = false;
std::vector<std::uint8_t> g_pixels(static_cast<std::size_t>(kTarget *kTarget * 4));

void DrawCells(const Variant &variant, GLuint texture, const std::vector<Cell> &cells) {
    std::vector<Vertex> vertices;
    vertices.reserve(cells.size() * 6);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        AppendCell(vertices, static_cast<int>(i), cells[i]);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, g_cells.framebuffer);
    glViewport(0, 0, kTarget, kTarget);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindTexture(GL_TEXTURE_2D, texture);
    Apply(variant);
    UseFlat(variant.shader, kTarget, kTarget, 1.f);
    DrawVertices(vertices, variant.shader == Shader::Plain);
    glFinish();
    glReadPixels(0, 0, kTarget, kTarget, GL_RGBA, GL_UNSIGNED_BYTE, g_pixels.data());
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
    glBindTexture(GL_TEXTURE_2D, g_floorTexture);
    const std::uint32_t *w = Apply(variant);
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
            glBindTexture(GL_TEXTURE_2D, g_floorTexture);
            Apply(variant);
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

void RunVariant(int index) {
    const Variant &variant = kVariants[index];
    if (Get(variant.shader).id == 0) {
        Log("VARIANT %d %s: SKIPPED, its shader was not compiled", index, variant.label);
        return;
    }
    char step[32];
    std::snprintf(step, sizeof(step), "variant-%d", index);
    if (!BeginStep(step)) {
        return;
    }
    ShowProgress(variant.label, index + 1, kVariantCount);
    Log("VARIANT %d %s (%s)", index, variant.label, kShaderNames[static_cast<int>(variant.shader)]);
    LogWords(variant);
    Measure(index);
    Time(index);
    const Summary &s = g_results[index].summary;
    Log("  VERDICT %s: up to %.2f levels finer, square footprint %.2f, taps %.2f at %.0f:1", Name(s.verdict),
        static_cast<double>(s.gain), static_cast<double>(s.squareShift), static_cast<double>(s.taps),
        static_cast<double>(s.tapRatio));
    EndStep();
}

// ---- the floor
// ----------------------------------------------------------------------------------------------------------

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
    glBindTexture(GL_TEXTURE_2D, g_floorTexture);
    Apply(variant);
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
    int current = CanShow(8) ? 8 : 0;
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
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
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

int main() {
    sceIoMkdir(kDirectory, 0777);
    const std::string died = ReadText(kStepPath);
    if (!died.empty()) {
        std::FILE *skip = std::fopen(kSkipPath, "a");
        if (skip != nullptr) {
            std::fputs(died.c_str(), skip);
            std::fclose(skip);
        }
        EndStep();
    }
    g_skipped = ReadText(kSkipPath);
    AppendLine(kLogPath, "ANISOTROPY PROBE, format 1",
               died.empty() ? "w" : "a"); // a run after a crash continues the same log
    if (!died.empty()) {
        Log("The run before this one ended in step %s", died.c_str());
    }

    vglInitExtended(0, kWidth, kHeight, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    glDisable(GL_DEPTH_TEST);
    glGenBuffers(1, &g_vertexBuffer);
    Log("CLOCKS: cpu %d bus %d gpu %d xbar %d MHz (the app sets none)", scePowerGetArmClockFrequency(),
        scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
    LoadBaked(Shader::Game, "app0:shaders/world_ffp.bin");
    LoadBaked(Shader::Plain, "app0:shaders/ui_2d.bin");
    SetGameUniforms();
    g_fontTexture = MakeFontTexture();
    ShowProgress("PREPARING", 0, kVariantCount);
    g_floorTexture = MakeFloorTexture();
    g_levelTexture = MakePatternTexture(Pattern::LevelCode);
    g_rowTexture = MakePatternTexture(Pattern::ImpulseRow);
    g_columnTexture = MakePatternTexture(Pattern::ImpulseColumn);
    g_cells = MakeTarget(kTarget, kTarget);
    g_screen = MakeTarget(kWidth, kHeight);
    LogSetters();
    FindOrientation();

    // The hardware first: nothing the shader compiler does can lose its answer.
    bool compiled = false;
    for (int i = 0; i < kVariantCount; ++i) {
        if (!compiled && kVariants[i].shader > Shader::Plain) {
            compiled = true;
            ShowProgress("COMPILING THE SHADER VARIANTS", i, kVariantCount);
            if (CompilerPresent()) {
                CompileTap(Shader::Gradient, kGradientFragment);
                CompileTap(Shader::TwoTap, kTwoTapFragment);
                CompileTap(Shader::FourTap, kFourTapFragment);
            } else {
                Log("COMPILE: ur0:data/libshacccg.suprx is not there, the shader variants are left out");
            }
        }
        RunVariant(i);
        if (i == 0 && !g_results[0].measured) {
            Fail("the reference could not be measured");
        }
    }

    Log("SUMMARY");
    for (int i = 0; i < kVariantCount; ++i) {
        const Result &r = g_results[i];
        Log("  %2d %-36s %-22s finer %.2f taps %.2f ms %.2f/%.2f/%.2f/%.2f", i, kVariants[i].label,
            r.measured ? Name(r.summary.verdict) : "NOT MEASURED", static_cast<double>(r.summary.gain),
            static_cast<double>(r.summary.taps), static_cast<double>(r.milliseconds[0]),
            static_cast<double>(r.milliseconds[1]), static_cast<double>(r.milliseconds[2]),
            static_cast<double>(r.milliseconds[3]));
    }
    Log("DONE: all steps ran; the floor view follows");
    Show();
}
