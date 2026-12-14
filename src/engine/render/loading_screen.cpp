#include "engine/render/loading_screen.h"

#include "core/string_table.h"
#include "engine/assets/string_file.h"
#include "engine/render/circular_pool.h"
#include "engine/render/draw2d.h"
#include "engine/render/font.h"

#include <vitaGL.h>

namespace loading_screen {
namespace {

render::Texture g_image;
render::Font g_font;
core::StringTable g_strings;
bool g_active = false;

// The label sat at y 368-394 of the 640 x 480 picture (English; 369-397 Russian, centre about 381 and 383), centred on
// x = 320 (centres 327 and 318): its text is drawn centred at the same place as the done screen's prompt, y = 380 of
// the picture = GraphicsHeight() / 2 + 140 (docs/DECISIONS.md D-123, D-140).
constexpr int kLabelOffsetY = 140;
constexpr const char *kLogoName = "gfx/scp.jpg.img";
constexpr const char *kFontName = "gfx/courier.ttf.f18";
constexpr const char *kLabelKey = "loading.creating";

// The bar: 3 pixels high, along the bottom of the 640 x 480 picture's width (the picture is centred, so its left edge
// is x = 160), 12 pixels above the bottom of the screen. Grey on black so that it does not compete with the picture.
constexpr int kBarHeight = 3;
constexpr int kBarBottomMargin = 12;
constexpr int kBarGrey = 160;

} // namespace

bool Active() {
    return g_active;
}

bool Init(render::Language language, platform::Log &log) {
    Shutdown();
    if (!painter::Ready()) {
        log.Write("LOADING: not shown, the 2D programs are missing.\n");
        log.Flush();
        return false;
    }
    const char *error = nullptr;
    if (!render::LoadGameTexture(kLogoName, g_image, error)) {
        log.Write("LOADING: not shown, %s: %s\n", kLogoName, error != nullptr ? error : "?");
        log.Flush();
        return false;
    }
    if (!render::LoadGameFont(kFontName, g_font, error)) {
        log.Write("LOADING: not shown, %s: %s\n", kFontName, error != nullptr ? error : "?");
        log.Flush();
        Shutdown();
        return false;
    }
    const char *stringsPath =
        language == render::Language::English ? "app0:assets/strings/en.txt" : "app0:assets/strings/ru.txt";
    if (!assets::LoadStringTable(stringsPath, g_strings, log) || g_strings.Get(kLabelKey) == nullptr) {
        log.Write("LOADING: not shown, no \"%s\" in %s\n", kLabelKey, stringsPath);
        log.Flush();
        Shutdown();
        return false;
    }
    g_active = true;
    log.Write("LOADING: screen ready (%s %ux%u, label \"%s\" in %s, bar %d px high)\n", kLogoName,
              static_cast<unsigned>(g_image.width), static_cast<unsigned>(g_image.height), g_strings.Get(kLabelKey),
              language == render::Language::English ? "en" : "ru", kBarHeight);
    log.Flush();
    return true;
}

void Present(float fraction) {
    if (!g_active) {
        return;
    }
    const float f = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, draw2d::kGraphicsWidth, draw2d::kGraphicsHeight);
    draw2d::Reset();
    draw2d::ClsColor(0, 0, 0);
    draw2d::Cls();
    draw2d::Begin2d();
    const draw2d::Point at = draw2d::CentredImage(g_image.width, g_image.height);
    draw2d::DrawImage(g_image, at.x, at.y);
    draw2d::SetFont(&g_font);
    draw2d::Color(255, 255, 255);
    draw2d::Text(draw2d::GraphicsWidth() / 2, draw2d::GraphicsHeight() / 2 + kLabelOffsetY, g_strings.Get(kLabelKey),
                 true, true);
    const int left = at.x;
    const int width = static_cast<int>(static_cast<float>(g_image.width) * f);
    draw2d::Color(kBarGrey, kBarGrey, kBarGrey);
    draw2d::Rect(left, draw2d::kGraphicsHeight - kBarBottomMargin, width, kBarHeight, true);
    render::circular_pool::FrameEnd(); // D-176: the pool\'s use of this frame, read before the swap resets it
    vglSwapBuffers(GL_FALSE);
}

void Shutdown() {
    render::DestroyTexture(g_image);
    render::DestroyFont(g_font);
    g_active = false;
}

} // namespace loading_screen
