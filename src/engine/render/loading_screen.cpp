#include "engine/render/loading_screen.h"

#include "engine/render/draw2d.h"

#include <vitaGL.h>

namespace loading_screen {
namespace {

render::Texture g_image;
bool g_active = false;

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
    if (!render::LoadLanguageTexture(language, "gfx/scp.jpg.img", g_image, error)) {
        log.Write("LOADING: not shown, gfx/scp.jpg.img: %s\n", error != nullptr ? error : "?");
        log.Flush();
        return false;
    }
    g_active = true;
    log.Write("LOADING: screen ready (gfx/scp.jpg.img %ux%u, bar %d px high)\n", static_cast<unsigned>(g_image.width),
              static_cast<unsigned>(g_image.height), kBarHeight);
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
    const int left = at.x;
    const int width = static_cast<int>(static_cast<float>(g_image.width) * f);
    draw2d::Color(kBarGrey, kBarGrey, kBarGrey);
    draw2d::Rect(left, draw2d::kGraphicsHeight - kBarBottomMargin, width, kBarHeight, true);
    vglSwapBuffers(GL_FALSE);
}

void Shutdown() {
    render::DestroyTexture(g_image);
    g_active = false;
}

} // namespace loading_screen
