#include "app/app_draw.h"

#include "engine/render/draw2d.h"
#include "engine/render/painter.h"

namespace app {
namespace {

// The same numbers as engine/render/loading_screen.cpp (D-137 item 6, D-140): the label where the original's sat, the
// bar 3 px high, 12 px above the bottom, as wide as the picture, grey 160.
constexpr int kLabelOffsetY = 140;
constexpr int kBarHeight = 3;
constexpr int kBarBottomMargin = 12;
constexpr int kBarGrey = 160;
constexpr const char *kLogoName = "gfx/scp.jpg.img";
constexpr const char *kFontName = "gfx/courier.ttf.f18";
constexpr const char *kLabelKey = "loading.creating";
constexpr const char *kMenuBackgroundName = "gfx/menu_background.png.img";
// The picture at full brightness is the game's own light (Brightness 80, fog 1-2.8): dark enough for the white menu text, so it is
// not darkened further; the flicker only ever takes light away (MenuFlicker::kMinimum).
constexpr float kMenuBackgroundLevel = 1.0f;

} // namespace

AppDraw::~AppDraw() {
    render::DestroyTexture(logo_);
    render::DestroyFont(hud_);
}

bool AppDraw::Init(const core::StringTable &english, const core::StringTable &russian, platform::Log &log) {
    strings_[0] = &english;
    strings_[1] = &russian;
    const char *error = nullptr;
    if (!render::LoadGameTexture(kLogoName, logo_, error) || !render::LoadGameFont(kFontName, hud_, error)) {
        log.Write("APP: FAIL the loading screen needs %s and %s from game.pak: %s\n", kLogoName, kFontName,
                  error != nullptr ? error : "?");
        log.Flush();
        return false;
    }
    if (english.Get(kLabelKey) == nullptr || russian.Get(kLabelKey) == nullptr) {
        log.Write("APP: FAIL the string tables have no \"%s\"\n", kLabelKey);
        log.Flush();
        return false;
    }
    return true;
}

bool AppDraw::InitMenuBackground(const render::ResourceSet &menu, platform::Log &log) {
    menuBackground_ = menu.FindTexture(kMenuBackgroundName);
    if (menuBackground_ == nullptr || !menuBackground_->Valid()) {
        menuBackground_ = nullptr;
        log.Write("APP: FAIL the menu set has no %s\n", kMenuBackgroundName);
        log.Flush();
        return false;
    }
    log.Write("APP: menu background %s %ux%u (D-159)\n", kMenuBackgroundName, static_cast<unsigned>(menuBackground_->width),
              static_cast<unsigned>(menuBackground_->height));
    return true;
}

void AppDraw::DrawMenuBackground(std::uint64_t nowMicros) {
    if (menuBackground_ == nullptr) {
        return;
    }
    const float b = kMenuBackgroundLevel * flicker_.Sample(nowMicros);
    painter::Begin2d();
    painter::DrawImage(*menuBackground_, 0.0f, 0.0f, static_cast<float>(painter::kScreenWidth),
                       static_cast<float>(painter::kScreenHeight), painter::Color{b, b, b, 1.0f});
}

void AppDraw::DrawLoading(float fraction, bool russian) const {
    if (!logo_.Valid() || !hud_.Valid()) {
        return;
    }
    const float f = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    draw2d::Reset();
    draw2d::Begin2d();
    const draw2d::Point at = draw2d::CentredImage(logo_.width, logo_.height);
    draw2d::DrawImage(logo_, at.x, at.y);
    draw2d::SetFont(&hud_);
    draw2d::Color(255, 255, 255);
    draw2d::Text(draw2d::GraphicsWidth() / 2, draw2d::GraphicsHeight() / 2 + kLabelOffsetY,
                 strings_[russian ? 1 : 0]->Get(kLabelKey), true, true);
    draw2d::Color(kBarGrey, kBarGrey, kBarGrey);
    draw2d::Rect(at.x, draw2d::kGraphicsHeight - kBarBottomMargin,
                 static_cast<int>(static_cast<float>(logo_.width) * f), kBarHeight, true);
}

} // namespace app
