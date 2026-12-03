#include "debug/overlay_test.h"

#include "debug/test_input.h"
#include "engine/assets/string_file.h"
#include "engine/render/draw2d.h"

#include <cstdio>

namespace debug {

const float kBlurPresets[kBlurPresetCount] = {0.0f, 0.4f, 0.7f, 0.93f, 0.97f, 1.0f};
const float kGammaPresets[kGammaPresetCount] = {1.0f, 0.8f, 1.25f, 1.5f};

namespace {

const char *const kPictureNames[kPictureCount] = {"none", "intro1", "logo + prompt", "logo + loading label"};
const char *const kTextNames[kTextScreenCount] = {"none", "PAUSED", "YOU DIED", "Can't pause"};

constexpr unsigned kFadeTicks = 120; // to black and back: 60 + 60 ticks
constexpr unsigned kFlashTicks = 60;

// Positions of the original, relative to (GraphicsWidth() / 2, GraphicsHeight() / 2) unless noted. Each pair is the
// dark shadow (Color 10,10,10) drawn first and the text in the PauseTimer grey drawn 3 pixels up and to the right.
constexpr int kPausedShadowX = -197, kPausedShadowY = -115; // game.bb:895
constexpr int kPausedX = -194, kPausedY = -118;             // game.bb:897
constexpr int kDiedShadowX = -227, kDiedShadowY = -115;     // game.bb:5491
constexpr int kDiedX = -224, kDiedY = -118;                 // game.bb:5493
constexpr int kContinueShadowY = 2;           // game.bb:901 and 5497 (Press ESC to ...): y of the shadow line
constexpr int kContinueY = 0;                 // game.bb:903
constexpr int kQuitShadowY = 21, kQuitY = 19; // game.bb:906, 908, 5502, 5504
constexpr int kCantPauseX = -151,
              kCantPauseFromBottom = 150; // game.bb:1846: (GraphicsWidth()/2)-151, GraphicsHeight()-150
// The original's quit line starts at x = -111 and is 198 px wide in the HUD font ("Press SPACEBAR to quit", 22
// characters of 9 px), so its middle is at -12. The Vita prompt has another width in each language: it is centred on
// that middle (D-137 Proposed; D-123 option A).
// The "Press ESC to continue / restart" lines start at the same x = -111 (game.bb:901-903, 5497-5499) and are 189 and
// 180 px wide; their Vita prompts (Start symbol, another width in each language, D-138) are centred on the same middle
// as the quit line, so the three lines of the block stay aligned (the original's own middles are -17 and -21).
constexpr int kQuitCentreX = -111 + 198 / 2;
constexpr int kQuitShadowCentreX = kQuitCentreX - 3;
constexpr int kContinueCentreX = kQuitCentreX, kContinueShadowCentreX = kQuitShadowCentreX;
// scpdone.jpg (now the shared logo, D-140): the prompt line of the picture sat at y 362-398 of the 640 x 480 image
// (centre 380); the picture is centred on 544 (top 32), so the Vita prompt is centred on y = 412 = GraphicsHeight() / 2
// + 140 (D-123; tests/d123_report.py).
constexpr int kDonePromptY = 140;

} // namespace

bool OverlayTest::Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log) {
    Shutdown();
    bool ok = true;
    hud_ = resources.FindFont("gfx/courier.ttf.f18");
    pretext_ = resources.FindFont("gfx/pretext.ttf.f128");
    if (hud_ == nullptr || pretext_ == nullptr) {
        log.Write("OVERLAY: FAIL font %s is not in the loaded set\n",
                  hud_ == nullptr ? "gfx/courier.ttf.f18" : "gfx/pretext.ttf.f128");
        ok = false;
    }
    // intro1 is a picture of each language; the logo of the done screen and of the loading screen is ONE image in
    // game.pak (M4 step 4.2, D-140): the English set holds it, the Russian side shows the same texture.
    static const char *const kNames[3] = {"gfx/intro1.jpg.img", "gfx/scp.jpg.img", "gfx/scp.jpg.img"};
    for (unsigned i = 0; i < 3; ++i) {
        en_[i] = resources.FindTexture(kNames[i]);
        if (en_[i] == nullptr) {
            log.Write("OVERLAY: FAIL texture %s is not in the loaded set\n", kNames[i]);
            ok = false;
        }
        if (i == 0) {
            const char *error = nullptr;
            if (!render::LoadLanguageTexture(render::Language::Russian, kNames[i], ru_[i], error)) {
                log.Write("OVERLAY: FAIL Russian %s: %s\n", kNames[i], error != nullptr ? error : "?");
                ok = false;
            }
        }
    }
    ruLoaded_ = ok;
    const char *const paths[2] = {"app0:assets/strings/en.txt", "app0:assets/strings/ru.txt"};
    for (unsigned i = 0; i < 2; ++i) {
        if (!assets::LoadStringTable(paths[i], strings_[i], log)) {
            ok = false;
            continue;
        }
        strings_[i].SetEnterSymbol(enterButton == platform::EnterButton::Circle ? core::kSymbolCircle
                                                                                : core::kSymbolCross);
    }
    if (ok) {
        log.Write("OVERLAY: 2D test page ready (L+Select), enter button %s; prompts en: \"%s\" ru: \"%s\"\n",
                  platform::EnterButtonName(enterButton), Text("prompt.continue", false),
                  Text("prompt.continue", true));
    }
    log.Flush();
    return ok;
}

void OverlayTest::Shutdown() {
    for (render::Texture &t : ru_) {
        render::DestroyTexture(t);
    }
    ruLoaded_ = false;
}

const render::Texture *OverlayTest::Picture(unsigned which, bool russian) const {
    // which: 1 intro1 (a picture per language), 2 and 3 the shared logo (index into the arrays is which - 1)
    if (which < 1 || which > 3) {
        return nullptr;
    }
    return (russian && which == 1) ? &ru_[0] : en_[which - 1];
}

const char *OverlayTest::Text(const char *key, bool russian) const {
    const char *text = strings_[russian ? 1 : 0].Get(key);
    return text != nullptr ? text : "?";
}

bool OverlayTest::Tick(std::uint32_t pressed, bool lHeld, LogQueue &queue, bool &callUpdateBlur, float &blurPower) {
    callUpdateBlur = false;
    blurPower = 0.0f;
    if (lHeld && (pressed & kButtonSelect) != 0) {
        const bool wasBlurred = state_.blur != 0;
        const bool open = !state_.open;
        state_ = OverlayState{}; // closing or opening: everything back to the defaults (gamma 1.0, blur off)
        state_.open = open;
        fadeTicks_ = fadeKind_ = 0;
        pauseBool_ = false;
        if (wasBlurred) { // UpdateBlur(0) once, so that the history is no longer drawn
            callUpdateBlur = true;
        }
        queue.Push("OVERLAY: 2D test page %s", open ? "opened" : "closed (blur off, gamma 1.0)");
        return true;
    }
    if (!state_.open) {
        return false;
    }
    if ((pressed & kButtonCross) != 0) {
        state_.blur = static_cast<std::uint8_t>((state_.blur + 1) % kBlurPresetCount);
        callUpdateBlur = true; // also for "off": UpdateBlur(0)
        queue.Push("OVERLAY: blur preset %u power %.2f (UpdateBlur once per tick while it is not off)", state_.blur,
                   static_cast<double>(kBlurPresets[state_.blur]));
    }
    if ((pressed & kButtonCircle) != 0) {
        state_.gamma = static_cast<std::uint8_t>((state_.gamma + 1) % kGammaPresetCount);
        queue.Push("OVERLAY: display gamma %.2f (post_final invGamma %.3f)",
                   static_cast<double>(kGammaPresets[state_.gamma]),
                   static_cast<double>(1.0f / kGammaPresets[state_.gamma]));
    }
    if ((pressed & kButtonTriangle) != 0) {
        state_.picture = static_cast<std::uint8_t>((state_.picture + 1) % kPictureCount);
        queue.Push("OVERLAY: picture %s (%s)", kPictureNames[state_.picture], state_.russian ? "ru" : "en");
    }
    if ((pressed & kButtonSquare) != 0) {
        state_.text = static_cast<std::uint8_t>((state_.text + 1) % kTextScreenCount);
        queue.Push("OVERLAY: text screen %s (%s)", kTextNames[state_.text], state_.russian ? "ru" : "en");
    }
    if ((pressed & (kButtonLeft | kButtonRight)) != 0) {
        state_.russian = !state_.russian;
        queue.Push("OVERLAY: language %s (prompts and pictures)", state_.russian ? "ru" : "en");
    }
    if ((pressed & kButtonUp) != 0) {
        fadeKind_ = 1;
        fadeTicks_ = 0;
        queue.Push("OVERLAY: fade to black and back (%u ticks)", kFadeTicks);
    }
    if ((pressed & kButtonDown) != 0) {
        fadeKind_ = 2;
        fadeTicks_ = 0;
        queue.Push("OVERLAY: white flash (%u ticks)", kFlashTicks);
    }

    // The fades.
    state_.fadeAlpha = 0.0f;
    if (fadeKind_ == 1) {
        const unsigned half = kFadeTicks / 2;
        state_.fadeAlpha = fadeTicks_ < half ? static_cast<float>(fadeTicks_) / half
                                             : static_cast<float>(kFadeTicks - fadeTicks_) / half;
        state_.fadeLevel = 0;
        if (++fadeTicks_ > kFadeTicks) {
            fadeKind_ = 0;
        }
    } else if (fadeKind_ == 2) {
        state_.fadeAlpha = 1.0f - static_cast<float>(fadeTicks_) / kFlashTicks;
        state_.fadeLevel = 255;
        if (++fadeTicks_ > kFlashTicks) {
            fadeKind_ = 0;
        }
    }

    // PauseTimer, game.bb:924-933: between 100 and 200.
    if (state_.pauseTimer > 200) {
        pauseBool_ = true;
    } else if (state_.pauseTimer < 100) {
        pauseBool_ = false;
    }
    state_.pauseTimer = static_cast<std::uint16_t>(pauseBool_ ? state_.pauseTimer - 1 : state_.pauseTimer + 1);

    if (state_.blur != 0) {
        callUpdateBlur = true;
    }
    blurPower = kBlurPresets[state_.blur];
    return true;
}

void OverlayTest::Draw(const OverlayState &s) const {
    if (!s.open || hud_ == nullptr || pretext_ == nullptr || !ruLoaded_) {
        return;
    }
    using draw2d::GraphicsHeight;
    using draw2d::GraphicsWidth;
    draw2d::Reset();
    draw2d::Begin2d();
    const int cx = GraphicsWidth() / 2;
    const int cy = GraphicsHeight() / 2;
    const int grey = s.pauseTimer;

    if (s.picture != 0) {
        draw2d::Fade(0, 0, 0, 1.0f); // the black screen of the game's Cls
        const render::Texture *image = Picture(s.picture, s.russian);
        if (image != nullptr && image->Valid()) {
            const draw2d::Point at = draw2d::CentredImage(draw2d::ImageWidth(*image), draw2d::ImageHeight(*image));
            draw2d::DrawImage(*image, at.x, at.y);
            if (s.picture == 2) { // game.bb:746-755 with the Vita prompt (D-123 option A)
                draw2d::SetFont(hud_);
                draw2d::Color(255, 255, 255);
                draw2d::Text(cx, cy + kDonePromptY, Text("prompt.continue", s.russian), true, true);
            } else if (s.picture == 3) {
                // the loading screen: the label as text, then the bar at the fraction of the PauseTimer sweep
                draw2d::SetFont(hud_);
                draw2d::Color(255, 255, 255);
                draw2d::Text(cx, cy + kDonePromptY, Text("loading.creating", s.russian), true, true);
                const int width =
                    static_cast<int>(static_cast<float>(image->width) * static_cast<float>(grey - 100) / 100.0f);
                draw2d::Color(160, 160, 160);
                draw2d::Rect(at.x, GraphicsHeight() - 12, width, 3, true);
            }
        }
    }

    if (s.text == 1 || s.text == 2) {
        const bool died = s.text == 2;
        draw2d::SetFont(pretext_); // game.bb:893 / 5489
        draw2d::Color(10, 10, 10);
        draw2d::Text(cx + (died ? kDiedShadowX : kPausedShadowX), cy + (died ? kDiedShadowY : kPausedShadowY),
                     died ? "YOU DIED" : "PAUSED");
        draw2d::Color(grey, grey, grey);
        draw2d::Text(cx + (died ? kDiedX : kPausedX), cy + (died ? kDiedY : kPausedY), died ? "YOU DIED" : "PAUSED");

        draw2d::SetFont(hud_); // game.bb:899 / 5495
        // DEVIATION(D-123, D-138): "Press ESC to continue / restart" names the Start button in the active language.
        const char *line = Text(died ? "prompt.restart" : "prompt.resume", s.russian);
        draw2d::Color(10, 10, 10);
        draw2d::Text(cx + kContinueShadowCentreX, cy + kContinueShadowY, line, true, false);
        draw2d::Color(grey, grey, grey);
        draw2d::Text(cx + kContinueCentreX, cy + kContinueY, line, true, false);
        const char *quit = Text("prompt.quit", s.russian);
        draw2d::Color(10, 10, 10);
        draw2d::Text(cx + kQuitShadowCentreX, cy + kQuitShadowY, quit, true, false);
        draw2d::Color(grey, grey, grey);
        draw2d::Text(cx + kQuitCentreX, cy + kQuitY, quit, true, false);
    } else if (s.text == 3) { // game.bb:1843-1848
        draw2d::SetFont(hud_);
        draw2d::Color(grey, grey, grey);
        draw2d::Text(cx + kCantPauseX, GraphicsHeight() - kCantPauseFromBottom, "Can't pause on this floor");
    }

    if (s.fadeAlpha > 0.0f) {
        draw2d::Fade(s.fadeLevel, s.fadeLevel, s.fadeLevel, s.fadeAlpha);
    }

    // The legend of the page, over everything.
    char line[200];
    const int step = draw2d::FontHeight() + 2;
    draw2d::SetFont(hud_);
    draw2d::Color(255, 220, 90);
    int y = GraphicsHeight() - 3 * step - 4;
    std::snprintf(line, sizeof line,
                  "2D PAGE (L+Select closes)  blur X: %.2f  gamma O: %.2f  picture /\\: %s  text []: %s",
                  static_cast<double>(kBlurPresets[s.blur]), static_cast<double>(kGammaPresets[s.gamma]),
                  kPictureNames[s.picture], kTextNames[s.text]);
    draw2d::Text(8, y, line);
    y += step;
    std::snprintf(line, sizeof line, "language </>: %s   Up: fade to black   Down: white flash   PauseTimer %d",
                  s.russian ? "ru" : "en", grey);
    draw2d::Text(8, y, line);
}

} // namespace debug
