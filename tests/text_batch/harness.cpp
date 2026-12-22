// Host proof of the batched text (D-189), driven by tests/test_text_batch.py. The real painter, draw2d, menu renderer,
// menu toolkit, screens, run HUD and debug overlay are compiled against a GL stub (vitaGL.h beside this file) with the
// real baked fonts and string tables.
//
// Two streams of triangles are kept:
//   actual    what glDrawArrays was given, in order, each with its program, texture, tint, edge rule and blend;
//   expected  what one draw call per letter (the path before D-189) gives: every DrawText call is intercepted
//             (ld --wrap) and laid out by ReferenceText, a copy of that loop; every other draw is immediate in both,
//             so it is appended to both when it happens.
// They must be equal, vertex bit for vertex bit, after every top-level draw: the same triangles, the same state, the
// same order, nothing left waiting.
//
// Output: "COUNT <scenario> <draw calls before> <after> <glyphs>" lines, then "OK" or "FAIL <why>".

#include "app/screen_registry.h"
#include "core/save_data.h"
#include "core/string_table.h"
#include "core/utf8.h"
#include "debug/debug_overlay.h"
#include "engine/assets/font_entry.h"
#include "engine/assets/string_file.h"
#include "engine/render/draw2d.h"
#include "engine/render/painter.h"
#include "engine/render/resource_set.h"
#include "engine/render/shader_registry.h"
#include "engine/ui/screen.h"
#include "engine/ui/ui_renderer.h"
#include "game/run_overlay.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

struct Triangle {
    unsigned program;
    unsigned texture;
    float tint[4];
    float edge[2];
    bool blend;
    float v[3][4];
};

std::vector<Triangle> g_actual, g_expected;
unsigned g_newDraws = 0, g_oldDraws = 0, g_glyphs = 0, g_maxVertices = 0;

struct Attribute {
    int size = 0, stride = 0;
    const unsigned char *pointer = nullptr;
    bool enabled = false;
};
Attribute g_attribute[3];
unsigned g_program = 0, g_texture = 0;
bool g_blend = false;
std::map<int, std::vector<float>> g_uniform; // by location

constexpr unsigned kTextProgram = 1 + static_cast<unsigned>(shader_programs::Id::UiText);
int Location(unsigned program, unsigned index) {
    return static_cast<int>(program * 16 + index);
}

std::string g_root, g_blobs;
std::string g_failure;

void Fail(const std::string &why) {
    if (g_failure.empty()) {
        g_failure = why;
    }
}

} // namespace

// --- the GL stub -----------------------------------------------------------------------------------------------------

void glUseProgram(GLuint program) {
    g_program = program;
}
void glUniform1i(GLint, GLint) {}
void glUniform1f(GLint location, GLfloat a) {
    g_uniform[location] = {a};
}
void glUniform2f(GLint location, GLfloat a, GLfloat b) {
    g_uniform[location] = {a, b};
}
void glUniform4f(GLint location, GLfloat a, GLfloat b, GLfloat c, GLfloat d) {
    g_uniform[location] = {a, b, c, d};
}
void glActiveTexture(GLenum) {}
void glBindTexture(GLenum, GLuint texture) {
    g_texture = texture;
}
void glBindBuffer(GLenum, GLuint) {}
void glVertexAttribPointer(GLuint index, GLint size, GLenum, GLboolean, GLsizei stride, const void *pointer) {
    g_attribute[index].size = size;
    g_attribute[index].stride = stride;
    g_attribute[index].pointer = static_cast<const unsigned char *>(pointer);
}
void glEnableVertexAttribArray(GLuint index) {
    g_attribute[index].enabled = true;
}
void glDisableVertexAttribArray(GLuint index) {
    g_attribute[index].enabled = false;
}
void glEnable(GLenum cap) {
    g_blend = g_blend || cap == GL_BLEND;
}
void glDisable(GLenum cap) {
    g_blend = g_blend && cap != GL_BLEND;
}
void glBlendFunc(GLenum, GLenum) {}
void glClearColor(GLfloat, GLfloat, GLfloat, GLfloat) {}
void glClear(GLenum) {}

void glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    ++g_newDraws;
    Triangle t{};
    t.program = g_program;
    t.texture = g_program == 1 + static_cast<unsigned>(shader_programs::Id::FxFade) ? 0 : g_texture;
    t.blend = g_blend;
    // tint / fadeColor / uvMap, and textEdge: the uniforms that change what a triangle looks like
    const unsigned colourIndex =
        g_program == kTextProgram || g_program == 1 + static_cast<unsigned>(shader_programs::Id::Ui2d)
            ? 2
            : (g_program == 1 + static_cast<unsigned>(shader_programs::Id::FxFade) ? 1 : 0);
    const auto &colour = g_uniform[Location(g_program, colourIndex)];
    for (std::size_t i = 0; i < colour.size() && i < 4; ++i) {
        t.tint[i] = colour[i];
    }
    if (g_program == kTextProgram) {
        const auto &edge = g_uniform[Location(g_program, 3)];
        t.edge[0] = edge.at(0);
        t.edge[1] = edge.at(1);
        g_maxVertices = static_cast<unsigned>(count) > g_maxVertices ? static_cast<unsigned>(count) : g_maxVertices;
    }
    const auto vertex = [&](int i, float(&out)[4]) {
        std::memset(out, 0, sizeof out);
        int at = 0;
        for (const Attribute &a : g_attribute) {
            if (a.enabled && at + a.size <= 4) {
                std::memcpy(out + at, a.pointer + static_cast<std::size_t>(i) * a.stride, a.size * sizeof(float));
                at += a.size;
            }
        }
    };
    const auto emit = [&](int a, int b, int c) {
        vertex(a, t.v[0]);
        vertex(b, t.v[1]);
        vertex(c, t.v[2]);
        g_actual.push_back(t);
        if (g_program != kTextProgram) {
            g_expected.push_back(t);
        }
    };
    if (mode == GL_TRIANGLES) {
        for (int i = first; i + 2 < first + count; i += 3) {
            emit(i, i + 1, i + 2);
        }
    } else {
        for (int i = first; i + 2 < first + count; ++i) {
            const bool odd = ((i - first) & 1) != 0; // GL's strip rule: every second triangle swaps its first two
            emit(odd ? i + 1 : i, odd ? i : i + 1, i + 2);
        }
    }
    if (g_program != kTextProgram) {
        ++g_oldDraws;
    }
}

namespace shader_registry {
const Program &Get(shader_programs::Id id) {
    static Program programs[32];
    const unsigned i = static_cast<unsigned>(id);
    programs[i].handle = i + 1;
    for (unsigned u = 0; u < shader_programs::kMaxUniforms; ++u) {
        programs[i].uniform[u] = Location(i + 1, u);
    }
    return programs[i];
}
} // namespace shader_registry

// --- the resources ---------------------------------------------------------------------------------------------------

namespace {

std::map<std::string, std::unique_ptr<render::Font>> g_fonts;
std::map<std::string, std::unique_ptr<render::Texture>> g_textures;
std::map<std::string, std::vector<std::uint8_t>> g_fontData;

bool LoadFont(const std::string &name, unsigned texture) {
    std::ifstream file(g_blobs + "/" + name.substr(name.find('/') + 1), std::ios::binary);
    std::vector<std::uint8_t> &data = g_fontData[name];
    data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if (data.size() < assets::kFontHeaderBytes) {
        return false;
    }
    assets::Entry entry{};
    // meta0 / meta1: the atlas size, from the header (docs/ASSETS.md "Fonts"); the Python test passes it in a file
    std::ifstream meta(g_blobs + "/" + name.substr(name.find('/') + 1) + ".meta");
    meta >> entry.meta0 >> entry.meta1;
    auto font = std::make_unique<render::Font>();
    if (assets::ParseFont(entry, data.data(), data.size(), font->view) != assets::ParseStatus::Ok) {
        return false;
    }
    font->texture = texture;
    g_fonts[name] = std::move(font);
    return true;
}

const render::Texture *Picture(const std::string &name) {
    auto &slot = g_textures[name];
    if (slot == nullptr) {
        slot = std::make_unique<render::Texture>();
        slot->id = 100 + static_cast<unsigned>(g_textures.size());
        slot->width = 640;
        slot->height = 480;
    }
    return slot.get();
}

} // namespace

namespace render {
const Font *ResourceSet::FindFont(const char *name) const {
    const auto found = g_fonts.find(name);
    return found != g_fonts.end() ? found->second.get() : nullptr;
}
const Texture *ResourceSet::FindTexture(const char *name) const {
    return Picture(name);
}
} // namespace render

namespace platform {
Log::Log(const char *, Mode mode) : mode_(mode) {
    path_[0] = '\0';
}
Log::~Log() = default;
void Log::Write(const char *, ...) {}
void Log::Flush() {}
const char *ClockProfileName(ClockProfile) {
    return "performance";
}
} // namespace platform

namespace assets {
bool LoadStringTable(const char *path, core::StringTable &table, platform::Log &) {
    const std::string relative = std::string(path).substr(std::strlen("app0:"));
    std::ifstream file(g_root + "/" + relative, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    unsigned line = 0;
    return !text.empty() && table.Parse(text.data(), text.size(), line) == core::StringTable::Status::Ok;
}
} // namespace assets

// --- the old path, one draw call per letter
// ----------------------------------------------------------------------------

extern "C" int __real__ZN7painter8DrawTextERKN6render4FontEPKciiRKNS_5ColorE(const render::Font &, const char *, int,
                                                                             int, const painter::Color &);

namespace {

// painter::DrawText as it was before D-189: one four-vertex strip per glyph, immediately.
int ReferenceText(const render::Font &font, const char *text, int x, int y, const painter::Color &color) {
    const std::size_t length = std::strlen(text);
    const float atlasW = static_cast<float>(font.view.atlasWidth);
    const float atlasH = static_cast<float>(font.view.atlasHeight);
    int pen = x;
    for (std::size_t i = 0; i < length;) {
        const assets::FontGlyph g = font.view.Find(core::DecodeUtf8(text, length, i));
        if (g.w != 0) {
            const float x0 = static_cast<float>(pen + g.xoff);
            const float y0 = static_cast<float>(y + g.yoff);
            const float u0 = g.x / atlasW;
            const float v0 = g.y / atlasH;
            const float u1 = (g.x + g.w) / atlasW;
            const float v1 = (g.y + g.h) / atlasH;
            const float quad[4][4] = {
                {x0, y0, u0, v0}, {x0 + g.w, y0, u1, v0}, {x0, y0 + g.h, u0, v1}, {x0 + g.w, y0 + g.h, u1, v1}};
            Triangle t{};
            t.program = kTextProgram;
            t.texture = font.texture;
            t.blend = g_blend;
            t.tint[0] = color.r;
            t.tint[1] = color.g;
            t.tint[2] = color.b;
            t.tint[3] = color.a;
            t.edge[0] = font.view.antialiased ? 0.0f : 1.0f;
            t.edge[1] = 128.0f / 255.0f;
            std::memcpy(t.v[0], quad[0], sizeof t.v[0]);
            std::memcpy(t.v[1], quad[1], sizeof t.v[1]);
            std::memcpy(t.v[2], quad[2], sizeof t.v[2]);
            g_expected.push_back(t);
            std::memcpy(t.v[0], quad[2], sizeof t.v[0]);
            std::memcpy(t.v[1], quad[1], sizeof t.v[1]);
            std::memcpy(t.v[2], quad[3], sizeof t.v[2]);
            g_expected.push_back(t);
            ++g_oldDraws;
            ++g_glyphs;
        }
        pen += g.advance;
    }
    return pen - x;
}

} // namespace

extern "C" int __wrap__ZN7painter8DrawTextERKN6render4FontEPKciiRKNS_5ColorE(const render::Font &font, const char *text,
                                                                             int x, int y,
                                                                             const painter::Color &color) {
    const int expected = ReferenceText(font, text, x, y, color);
    const int width = __real__ZN7painter8DrawTextERKN6render4FontEPKciiRKNS_5ColorE(font, text, x, y, color);
    if (width != expected) {
        Fail(std::string("width of ") + text);
    }
    return width;
}

// --- the scenarios
// ----------------------------------------------------------------------------------------------------

namespace {

struct Counts {
    unsigned before = 0, after = 0, glyphs = 0;
};

// Runs one frame's worth of 2D drawing and compares the two streams.
template <typename Draw> Counts Frame(const std::string &what, Draw draw) {
    g_actual.clear();
    g_expected.clear();
    g_newDraws = g_oldDraws = g_glyphs = 0;
    draw();
    if (g_actual.size() != g_expected.size()) {
        Fail(what + ": " + std::to_string(g_actual.size()) + " triangles drawn, " + std::to_string(g_expected.size()) +
             " expected");
    } else if (!g_actual.empty() &&
               std::memcmp(g_actual.data(), g_expected.data(), g_actual.size() * sizeof(Triangle)) != 0) {
        Fail(what + ": the triangles differ");
    }
    return {g_oldDraws, g_newDraws, g_glyphs};
}

void Report(const char *name, const Counts &c) {
    std::printf("COUNT %s %u %u %u\n", name, c.before, c.after, c.glyphs);
}

class Tools : public debug::Tools {
  public:
    void FreezeRun(bool) override {}
    bool RunLive() const override { return true; }
    bool TestMode() const override { return false; }
    game::DebugReply EnterTestMode() override { return {}; }
    game::DebugReply LeaveTestMode() override { return {}; }
    debug::TestView View() const override { return debug::TestView::Free; }
    game::DebugReply SetView(debug::TestView) override { return {}; }
    void DisableDebug() override {}
    bool Noclip() const override { return false; }
    game::DebugReply SetNoclip(bool) override { return {}; }
    int PlayerFloor() const override { return 12; }
    int FloorCount() const override { return 168; }
    game::DebugReply JumpToFloor(int) override { return {}; }
    void Restart() override {}
    void RestartThen(int, const game::DebugRequest &) override {}
    int SeedCount() const override { return 2; }
    const char *SeedName(int) const override { return "MilliSecs"; }
    int Seed() const override { return 0; }
    void SetSeed(int) override {}
    int SectionCount() const override { return 3; }
    const char *SectionLabel(int) const override { return "Upper sector"; }
    int Section() const override { return 0; }
    void SetSection(int) override {}
    int EnemyPresetCount() const override { return 2; }
    const char *EnemyPresetName(int) const override { return "mental"; }
    int EnemyPreset() const override { return 0; }
    void SetEnemyPreset(int) override {}
    game::DebugReply SpawnEnemy() override { return {}; }
    game::DebugReply KillPlayer() override { return {}; }
    int EventCount() const override { return 38; }
    const char *EventName(int) const override { return "BREATH"; }
    int Event() const override { return 0; }
    void SetEvent(int) override {}
    game::DebugReply ForceEvent() override { return {}; }
    int SetPieceCount() const override { return 11; }
    const char *SetPieceName(int) const override { return "TROLL"; }
    int SetPiece() const override { return 0; }
    void SetSetPiece(int) override {}
    game::DebugReply ForceSetPiece() override { return {}; }
    game::DebugReply JumpToEnding(int) override { return {}; }
    game::DebugReply AdvanceEvent() override { return {}; }
    game::DebugReply PlayIntro() override { return {}; }
    bool PicturesRussian() const override { return false; }
    void SetPicturesRussian(bool) override {}
    game::DebugReply SkipSequence() override { return {}; }
};

class Services : public app::Services {
  public:
    bool russian = false;
    bool inGame = false;
    debug::DebugState debugState;
    Tools tools;
    void RequestPlay(game::Section) override {}
    debug::DebugAccess DebugApi() override { return {debugState, tools}; }
    bool Russian() const override { return russian; }
    void SetRussian(bool value) override { russian = value; }
    void Log(const char *) override {}
    bool InGame() const override { return inGame; }
    void ResumeGame() override {}
    void QuitToMenu() override {}
};

const char *const kLanguage[2] = {"en", "ru"};

void Screens(const render::ResourceSet &resources, const core::StringTable (&strings)[2]) {
    platform::Log log("test");
    ui::Renderer renderer;
    if (!renderer.Init(resources, log)) {
        Fail("the menu renderer");
        return;
    }
    Services services;
    for (int language = 0; language < 2; ++language) {
        services.russian = language != 0;
        std::vector<std::string> ids;
        for (const app::RegisteredScreen &screen : app::RegisteredScreens()) {
            ids.push_back(screen.id);
        }
        ids.push_back("confirm"); // the quit question over the pause menu
        for (const std::string &id : ids) {
            services.inGame = id == "pause" || id == "confirm";
            ui::ScreenStack stack;
            for (const app::RegisteredScreen &screen : app::RegisteredScreens()) {
                const app::ScreenFactory factory = screen.factory;
                stack.Register(screen.id, [factory, &services]() { return factory(services); });
            }
            ui::Context ctx{stack, strings[language], renderer.Fonts()};
            if (id == "confirm") {
                stack.Push("pause");
                ui::ConfirmSpec spec;
                spec.title = "ui.pause.title";
                spec.text = "ui.pause.title";
                ui::PushConfirm(stack, spec);
            } else {
                stack.Push(id);
            }
            stack.ApplyPending(ctx);
            if (stack.Empty()) {
                Fail("no screen " + id);
                continue;
            }
            static ui::DrawList list;
            Counts first, densest, most; // at the top, with the most letters, with the most draw calls left
            // 80 presses of Down: every focused row of a list and every scroll position of the credits
            for (int step = 0; step <= 80; ++step) {
                list.Clear();
                stack.Draw(list, ctx);
                const std::string what = id + " " + kLanguage[language] + " step " + std::to_string(step);
                const Counts c = Frame(what, [&]() { renderer.Draw(list); });
                if (step == 0) {
                    first = c;
                }
                if (c.glyphs >= densest.glyphs) {
                    densest = c;
                }
                if (c.after >= most.after) {
                    most = c;
                }
                ui::UiInput down;
                down.held = ui::kDown;
                stack.Tick(ctx, down);
                stack.Tick(ctx, ui::UiInput{});
            }
            Report((std::string("screen:") + id + ":" + kLanguage[language] + ":first").c_str(), first);
            Report((std::string("screen:") + id + ":" + kLanguage[language] + ":densest").c_str(), densest);
            Report((std::string("screen:") + id + ":" + kLanguage[language] + ":most-calls").c_str(), most);
        }
    }
}

void Hud(const render::ResourceSet &resources) {
    platform::Log log("test");
    game::RunOverlay overlay;
    if (!overlay.Init(resources, platform::EnterButton::Cross, log)) {
        Fail("the run overlay");
        return;
    }
    for (int language = 0; language < 2; ++language) {
        const std::string suffix = std::string(":") + kLanguage[language];
        game::RunHud base;
        base.valid = true;
        base.russian = language != 0;
        const auto run = [&](const std::string &name, const game::RunHud &hud) {
            Report(("hud:" + name + suffix).c_str(), Frame("hud " + name + suffix, [&]() { overlay.Draw(hud); }));
        };
        run("play", base);
        game::RunHud h = base;
        h.paused = true;
        h.pauseTimer = 150;
        run("paused", h);
        h = base;
        h.deathScreen = true;
        h.deathGrey = 100;
        run("death", h);
        h = base;
        h.cantPause = true;
        h.cantPauseGrey = 90;
        run("cant-pause", h);
        h = base;
        h.introSkipPrompt = true;
        h.introSkipHold = 30;
        run("intro-skip", h);
        h = base;
        h.debugShown = true;
        h.enemyShown = game::kHudEnemies;
        h.enemyPreset = "mental";
        h.debugEvent = "BREATH";
        h.eventPreset = "TROLL";
        run("debug-lines", h);
        for (int kind = 1; kind <= static_cast<int>(game::ScreenKind::Intro); ++kind) {
            for (int text = game::kTextCreatedBy; text <= game::kTextThankYou; ++text) {
                h = base;
                h.screen.kind = static_cast<game::ScreenKind>(kind);
                h.screen.textId = static_cast<std::uint8_t>(text);
                h.screen.grey = 128;
                run("screen-" + std::to_string(kind) + "-" + std::to_string(text), h);
            }
        }
    }
}

void DebugLayer(const render::Font &font) {
    debug::DebugHud hud;
    hud.enabled = true;
    hud.overlays = {false, true, true, true, true};
    hud.counters.audioActive = true;
    debug::DebugRenderNumbers numbers;
    numbers.valid = true;
    numbers.memoryValid = true;
    Report("debug-overlay:all", Frame("debug overlay", [&]() { debug::DrawDebugOverlay(font, hud, numbers, 0); }));
}

// Every string of both languages in every font that has its own drawing path, alone and as one long run of equal state
// (which overflows the glyph array), then with a different colour per string and with pictures and rectangles between.
void Strings(const std::vector<std::string> (&values)[2]) {
    for (const auto &font : g_fonts) {
        for (int language = 0; language < 2; ++language) {
            const std::vector<std::string> &lines = values[language];
            const std::string what = font.first + " " + kLanguage[language];
            const painter::Color white{1, 1, 1, 1}, black{0, 0, 0, 1}, faded{1, 1, 1, 0.35f};
            Frame(what + " singly", [&]() {
                painter::Begin2d();
                for (const std::string &s : lines) {
                    painter::DrawText(*font.second, s.c_str(), 3, 7, white);
                }
            });
            const Counts run = Frame(what + " one run", [&]() {
                painter::Begin2d();
                const painter::TextBatch batch;
                const painter::TextBatch nested;
                for (const std::string &s : lines) {
                    painter::DrawText(*font.second, s.c_str(), -5, 11, white);
                }
            });
            Report(("strings:" + font.first + ":" + kLanguage[language]).c_str(), run);
            if (run.glyphs > painter::kMaxBatchGlyphs &&
                run.after != (run.glyphs + painter::kMaxBatchGlyphs - 1) / painter::kMaxBatchGlyphs) {
                Fail(what + ": a full array is not drawn and continued");
            }
            Frame(what + " mixed", [&]() {
                painter::Begin2d();
                const painter::TextBatch batch;
                int n = 0;
                for (const std::string &s : lines) {
                    const painter::Color &colour = n % 3 == 0 ? white : (n % 3 == 1 ? black : faded);
                    painter::DrawText(*font.second, s.c_str(), n, 2 * n, colour);
                    if (n % 7 == 0) {
                        painter::FillRect(0, 0, 10, 10, black);
                    }
                    if (n % 11 == 0) {
                        painter::DrawImage(*Picture("x"), 1, 2);
                    }
                    if (n % 13 == 0) {
                        painter::DrawImageGamma(*Picture("x"), 1, 2, 32, 32, 0.8f);
                    }
                    ++n;
                }
            });
        }
    }
    if (g_maxVertices != painter::kMaxBatchGlyphs * 6) {
        Fail("the glyph array was never full, or a draw went past it");
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        return 2;
    }
    g_root = argv[1];
    g_blobs = argv[2];
    const char *const fontNames[4] = {"gfx/menu.ttf.f30", "gfx/menu.ttf.f24", "gfx/courier.ttf.f18",
                                      "gfx/pretext.ttf.f128"};
    for (unsigned i = 0; i < 4; ++i) {
        if (!LoadFont(fontNames[i], i + 1)) {
            std::printf("FAIL font %s\n", fontNames[i]);
            return 1;
        }
    }
    // never constructed: only the two Find functions above are called on it
    alignas(render::ResourceSet) static unsigned char storage[sizeof(render::ResourceSet)];
    const render::ResourceSet &resources = *reinterpret_cast<const render::ResourceSet *>(storage);

    core::StringTable strings[2];
    std::vector<std::string> values[2];
    platform::Log log("test");
    for (int language = 0; language < 2; ++language) {
        const std::string path = std::string("app0:assets/strings/") + kLanguage[language] + ".txt";
        if (!assets::LoadStringTable(path.c_str(), strings[language], log)) {
            std::printf("FAIL %s\n", path.c_str());
            return 1;
        }
        std::ifstream file(g_root + "/" + path.substr(5));
        for (std::string line; std::getline(file, line);) {
            const std::size_t equals = line.find('=');
            if (line.empty() || line[0] == '#' || equals == std::string::npos) {
                continue;
            }
            std::string key = line.substr(0, equals);
            key.erase(key.find_last_not_of(" \t") + 1);
            const char *value = strings[language].Get(key.c_str()); // with the button symbols put in
            if (value == nullptr) {
                Fail("no key " + key);
            } else {
                values[language].push_back(value);
            }
        }
    }

    Strings(values);
    Screens(resources, strings);
    Hud(resources);
    DebugLayer(*g_fonts.at("gfx/courier.ttf.f18"));

    if (!g_failure.empty()) {
        std::printf("FAIL %s\n", g_failure.c_str());
        return 1;
    }
    std::printf("OK\n");
    return 0;
}
