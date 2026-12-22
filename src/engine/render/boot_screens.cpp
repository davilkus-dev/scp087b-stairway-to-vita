#include "engine/render/boot_screens.h"

#include "engine/render/circular_pool.h"
#include "engine/render/draw2d.h"
#include "engine/render/font.h"
#include "engine/render/painter.h"
#include "engine/render/resource_set.h"
#include "engine/render/video_surface.h"

#include <vitaGL.h>

namespace boot_screens {
namespace {

render::Texture g_logo;   // gfx/scplogo.png.img of game.pak, 960 x 540
render::Texture g_emblem; // gfx/scp_emblem.png.img of menu.pak, the SCP Foundation emblem, white (tools/assets/port_images.py, from the owner's SVG)
render::Font g_font;      // gfx/menu.ttf.f24 of menu.pak: ASCII, Cyrillic and the button symbols
render::VideoSurface g_video;

constexpr const char *kLogoName = "gfx/scplogo.png.img";
constexpr const char *kEmblemName = "gfx/scp_emblem.png.img";
constexpr const char *kFontName = "gfx/menu.ttf.f24";

// The card: the emblem's top, then the three lines, centred on the screen's middle line (x = 480).
constexpr int kEmblemTop = 96;
constexpr int kLineTop = 276;     // the first line's top
constexpr int kLineStep = 44;     // from one line to the next
constexpr int kTextGrey = 205;

void BeginFrame() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, draw2d::kGraphicsWidth, draw2d::kGraphicsHeight);
    draw2d::Reset();
    draw2d::ClsColor(0, 0, 0);
    draw2d::Cls();
    draw2d::Begin2d();
}

void EndFrame() {
    render::circular_pool::FrameEnd(); // D-176: the pool\'s use of this frame, read before the swap resets it
    vglSwapBuffers(GL_FALSE);
}

void Fade(float alpha) {
    const float a = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
    if (a < 1.0f) {
        draw2d::Fade(0, 0, 0, 1.0f - a);
    }
}

} // namespace

bool Init(platform::Log &log) {
    Shutdown();
    if (!painter::Ready()) {
        log.Write("BOOT: FAIL the 2D programs are not loaded, no boot picture can be drawn\n");
        log.Flush();
        return false;
    }
    const char *error = nullptr;
    if (!render::LoadGameTexture(kLogoName, g_logo, error)) {
        log.Write("BOOT: FAIL %s: %s\n", kLogoName, error != nullptr ? error : "?");
        log.Flush();
        return false;
    }
    if (!render::LoadMenuTexture(kEmblemName, g_emblem, error)) {
        log.Write("BOOT: FAIL %s: %s\n", kEmblemName, error != nullptr ? error : "?");
        log.Flush();
        Shutdown();
        return false;
    }
    if (!render::LoadMenuFont(kFontName, g_font, error)) {
        log.Write("BOOT: FAIL %s: %s\n", kFontName, error != nullptr ? error : "?");
        log.Flush();
        Shutdown();
        return false;
    }
    log.Write("BOOT: pictures ready (logo %ux%u, emblem %ux%u, card font %s)\n", static_cast<unsigned>(g_logo.width),
              static_cast<unsigned>(g_logo.height), static_cast<unsigned>(g_emblem.width),
              static_cast<unsigned>(g_emblem.height), kFontName);
    log.Flush();
    return true;
}

void Shutdown() {
    g_video.Shutdown();
    render::DestroyTexture(g_logo);
    render::DestroyTexture(g_emblem);
    render::DestroyFont(g_font);
}

void PresentLogo() {
    BeginFrame();
    const draw2d::Point at = draw2d::CentredImage(g_logo.width, g_logo.height);
    draw2d::DrawImage(g_logo, at.x, at.y);
    EndFrame();
}

void PresentBlack() {
    BeginFrame();
    EndFrame();
}

void PresentCard(const char *line1, const char *line2, const char *line3, float alpha) {
    BeginFrame();
    if (g_emblem.Valid()) {
        draw2d::DrawImage(g_emblem, draw2d::GraphicsWidth() / 2 - draw2d::ImageWidth(g_emblem) / 2, kEmblemTop);
    }
    if (g_font.Valid()) {
        draw2d::SetFont(&g_font);
        draw2d::Color(kTextGrey, kTextGrey, kTextGrey);
        const char *lines[3] = {line1, line2, line3};
        for (int i = 0; i < 3; ++i) {
            if (lines[i] != nullptr) {
                draw2d::Text(draw2d::GraphicsWidth() / 2, kLineTop + i * kLineStep, lines[i], true, false);
            }
        }
    }
    Fade(alpha);
    EndFrame();
}

bool VideoInit(platform::Log &log) {
    return g_video.Init(log);
}

void VideoShutdown() {
    g_video.Shutdown();
}

bool VideoSetFrame(const std::uint8_t *planes, std::uint32_t width, std::uint32_t height) {
    return g_video.SetFrame(planes, width, height);
}

bool VideoHasFrame() {
    return g_video.HasFrame();
}

void PresentVideo(float alpha) {
    BeginFrame();
    g_video.Draw();
    Fade(alpha);
    EndFrame();
}

} // namespace boot_screens
