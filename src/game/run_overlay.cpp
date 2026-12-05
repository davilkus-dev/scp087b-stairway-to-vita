#include "game/run_overlay.h"

#include "core/blitz_primitives.h"
#include "engine/assets/string_file.h"
#include "engine/render/draw2d.h"
#include "game/act.h"
#include "game/intro_skip.h"

#include <cstdio>

namespace game {
namespace {

// Positions relative to (GraphicsWidth() / 2, GraphicsHeight() / 2); each line is a shadow (Color 10,10,10) drawn first
// and the text in the grey of PauseTimer 3 pixels up and to the right (docs/ARCHITECTURE.md, tests/draw2d_port.py).
constexpr int kPausedShadowX = -197, kPausedShadowY = -115;   // game.bb:895
constexpr int kPausedX = -194, kPausedY = -118;               // game.bb:897
constexpr int kContinueShadowY = 2, kContinueY = 0;           // game.bb:901, 903
constexpr int kQuitShadowY = 21, kQuitY = 19;                 // game.bb:906, 908
constexpr int kCantPauseX = -151, kCantPauseFromBottom = 150; // game.bb:1846
constexpr int kDiedShadowX = -227, kDiedShadowY = -115;       // game.bb:5491 (the shadow of "YOU DIED")
constexpr int kDiedX = -224, kDiedY = -118;                   // game.bb:5493
// The prompts of the Vita are centred on the middle of the original's quit line (D-137 item 13): -111 + 198 / 2.
constexpr int kPromptCentreX = -111 + 198 / 2;
constexpr int kPromptShadowCentreX = kPromptCentreX - 3;

} // namespace

RunOverlay::~RunOverlay() {
    Shutdown();
}

void RunOverlay::Shutdown() {
    for (render::Texture &tex : introRu_) {
        render::DestroyTexture(tex);
    }
    ruLoaded_ = false;
}

bool RunOverlay::Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log) {
    hud_ = resources.FindFont("gfx/courier.ttf.f18");
    pretext_ = resources.FindFont("gfx/pretext.ttf.f128");
    if (hud_ == nullptr || pretext_ == nullptr) {
        log.Write("GAME: FAIL font %s is not in the loaded set\n",
                  hud_ == nullptr ? "gfx/courier.ttf.f18" : "gfx/pretext.ttf.f128");
        return false;
    }
    if (!assets::LoadStringTable("app0:assets/strings/en.txt", strings_, log)) {
        return false;
    }
    strings_.SetEnterSymbol(enterButton == platform::EnterButton::Circle ? core::kSymbolCircle : core::kSymbolCross);

    // M5 step 5.4: the pictures of the intro and of the credits
    static const char *const kIntroNames[5] = {"gfx/intro1.jpg.img", "gfx/intro2.jpg.img", "gfx/intro3.jpg.img",
                                               "gfx/intro4.jpg.img", "gfx/intro5.jpg.img"};
    bool ok = true;
    for (int i = 0; i < 5; ++i) {
        intro_[i] = resources.FindTexture(kIntroNames[i]);
        if (intro_[i] == nullptr) {
            log.Write("GAME: FAIL texture %s is not in the loaded set\n", kIntroNames[i]);
            ok = false;
        }
    }
    logo_ = resources.FindTexture("gfx/scplogo.png.img");
    done_ = resources.FindTexture("gfx/scp.jpg.img");
    if (logo_ == nullptr || done_ == nullptr) {
        log.Write("GAME: FAIL texture %s is not in the loaded set\n",
                  logo_ == nullptr ? "gfx/scplogo.png.img" : "gfx/scp.jpg.img");
        ok = false;
    }
    // The Russian side: the intro pictures of ru.pak and the Russian prompt. If ru.pak or ru.txt cannot be read the
    // Russian intro is simply not available (the chord says so); the English one is complete (D-106; no second
    // backend).
    ruLoaded_ = assets::LoadStringTable("app0:assets/strings/ru.txt", stringsRu_, log);
    for (int i = 0; i < 5 && ruLoaded_; ++i) {
        const char *error = nullptr;
        if (!render::LoadLanguageTexture(render::Language::Russian, kIntroNames[i], introRu_[i], error)) {
            log.Write("GAME: the Russian intro picture %s is not available: %s\n", kIntroNames[i],
                      error != nullptr ? error : "?");
            ruLoaded_ = false;
        }
    }
    if (ruLoaded_) {
        stringsRu_.SetEnterSymbol(enterButton == platform::EnterButton::Circle ? core::kSymbolCircle
                                                                               : core::kSymbolCross);
    } else {
        Shutdown();
    }
    log.Write("GAME: run overlay pictures %s, Russian intro %s\n", ok ? "ok" : "FAIL",
              ruLoaded_ ? "ok" : "not available");
    return ok;
}

// M5 step 5.4: what the last Flip of a blocking loop of the original showed (game.bb:748, 770, 782, 4303-4349): a black
// screen with a picture or a centred text, drawn over the world; or the world itself under a black history (OB-006).
void RunOverlay::DrawScreen(const RunHud &h) const {
    const ScreenState &sc = h.screen;
    if (sc.kind == ScreenKind::World) {
        if (sc.blackAlpha > 0.0f) {
            draw2d::Fade(0, 0, 0, sc.blackAlpha); // the black copy of a cleared back buffer drawn over the frame
        }
        return;
    }
    draw2d::Fade(0, 0, 0, 1.0f); // Cls
    const int cx = draw2d::GraphicsWidth() / 2;
    const int cy = draw2d::GraphicsHeight() / 2;
    const auto centred = [&](const render::Texture *image) {
        if (image != nullptr && image->Valid()) {
            const draw2d::Point at = draw2d::CentredImage(draw2d::ImageWidth(*image), draw2d::ImageHeight(*image));
            draw2d::DrawImage(*image, at.x, at.y);
        }
    };
    switch (sc.kind) {
    case ScreenKind::Logo: // 4302: DrawImage(LogoImg, ...)
        centred(logo_);
        break;
    case ScreenKind::Text: { // 4332-4336, 4344-4348: the credits, in the HUD font (D-131)
        const char *text = sc.textId == kTextThankYou ? "Thank you for playing" : "Created by JackFastGame";
        draw2d::SetFont(hud_);
        draw2d::Color(sc.grey, sc.grey, sc.grey);
        draw2d::Text(cx, cy, text, true, false);
        break;
    }
    case ScreenKind::Done: { // 747: scpdone.jpg (the shared logo) and the Vita prompt (D-123 option A)
        centred(done_);
        const bool ru = h.russian && ruLoaded_;
        const char *prompt = (ru ? stringsRu_ : strings_).Get("prompt.continue");
        draw2d::SetFont(hud_);
        draw2d::Color(255, 255, 255);
        draw2d::Text(cx, cy + 140, prompt != nullptr ? prompt : "?", true, true);
        break;
    }
    case ScreenKind::Intro: { // 769, 781: introimg(i)
        const int i = sc.image < 5 ? sc.image : 4;
        centred(h.russian && ruLoaded_ ? &introRu_[i] : intro_[i]);
        break;
    }
    default:
        break;
    }
}

// M6 step 6.5 (plan 15.5, D-152): "Hold {enter} or press it N more times to skip the intro" and a bar that fills while
// the button is held (kHoldTicks). Port only (the original cannot skip). Drawn like the original's own prompts: a dark
// shadow, then the text in white, centred on the lower part of the picture.
void RunOverlay::DrawIntroSkip(const RunHud &h) const {
    const bool ru = h.russian && ruLoaded_;
    const char *key = h.introSkipPressesLeft <= 1 ? "intro.skip.1" : "intro.skip.2";
    const char *text = (ru ? stringsRu_ : strings_).Get(key);
    if (text == nullptr) {
        text = "?";
    }
    const int cx = draw2d::GraphicsWidth() / 2;
    const int y = draw2d::GraphicsHeight() - 84;
    draw2d::SetFont(hud_);
    draw2d::Color(10, 10, 10);
    draw2d::Text(cx - 2, y + 2, text, true, false);
    draw2d::Color(255, 255, 255);
    draw2d::Text(cx, y, text, true, false);
    constexpr int kBarWidth = 300, kBarHeight = 8;
    const int barX = cx - kBarWidth / 2;
    const int barY = y + 34;
    draw2d::Color(120, 120, 120);
    draw2d::Rect(barX, barY, kBarWidth, kBarHeight, false);
    const int hold =
        h.introSkipHold < 0 ? 0 : (h.introSkipHold > IntroSkip::kHoldTicks ? IntroSkip::kHoldTicks : h.introSkipHold);
    const int fill = (kBarWidth - 4) * hold / IntroSkip::kHoldTicks;
    if (fill > 0) {
        draw2d::Color(255, 255, 255);
        draw2d::Rect(barX + 2, barY + 2, fill, kBarHeight - 4, true);
    }
}

void RunOverlay::Draw(const RunHud &h) const {
    if (!h.valid || hud_ == nullptr || pretext_ == nullptr) {
        return;
    }
    using draw2d::GraphicsHeight;
    using draw2d::GraphicsWidth;
    draw2d::Reset();
    draw2d::Begin2d();
    const int cx = GraphicsWidth() / 2;
    const int cy = GraphicsHeight() / 2;
    const auto text = [&](const char *key) {
        const char *t = strings_.Get(key);
        return t != nullptr ? t : "?";
    };

    DrawScreen(h); // M5 step 5.4: the 2D screen of a blocking loop covers the world, under everything else

    if (h.paused) {
        // game.bb:887-934. M6 step 6.5 (DEVIATION(D-152)): the title and its grey ramp are the original's; the three
        // lines under it (898-912: "Press ESC to continue", "Press SPACEBAR to quit", "Press +/- to change mouse
        // sensitivity") and the "Sensitivity:" value (914-918) are the app's pause menu now (Resume, Settings,
        // Controls, Quit), drawn by the menu toolkit after this layer. While the menu's Settings or Controls page is
        // open the title is not drawn.
        if (h.pauseTitle) {
            const int grey = h.pauseTimer;
            draw2d::SetFont(pretext_); // game.bb:893 (the pause loop's SetFont font, set by 958)
            draw2d::Color(10, 10, 10);
            draw2d::Text(cx + kPausedShadowX, cy + kPausedShadowY, "PAUSED");
            draw2d::Color(grey, grey, grey);
            draw2d::Text(cx + kPausedX, cy + kPausedY, "PAUSED");
        }
    } else if (h.deathScreen) {
        // game.bb:5489-5504: the death screen. "YOU DIED" in Pretext, then the two prompts in the HUD font, each as a
        // dark shadow (Color 10,10,10) with the text 3 pixels up and to the right in the grey of PauseTimer.
        const int grey = h.deathGrey;
        draw2d::SetFont(pretext_); // 5489
        draw2d::Color(10, 10, 10);
        draw2d::Text(cx + kDiedShadowX, cy + kDiedShadowY, "YOU DIED");
        draw2d::Color(grey, grey, grey);
        draw2d::Text(cx + kDiedX, cy + kDiedY, "YOU DIED");

        draw2d::SetFont(hud_); // 5495
        // DEVIATION(D-123, D-138): "Press ESC to restart" and "Press SPACEBAR to quit" name the buttons of the Vita.
        const char *lines[2] = {text("prompt.restart"), text("prompt.quit")};
        const int shadowY[2] = {kContinueShadowY, kQuitShadowY};
        const int y[2] = {kContinueY, kQuitY};
        for (int k = 0; k < 2; ++k) {
            draw2d::Color(10, 10, 10);
            draw2d::Text(cx + kPromptShadowCentreX, cy + shadowY[k], lines[k], true, false);
            draw2d::Color(grey, grey, grey);
            draw2d::Text(cx + kPromptCentreX, cy + y[k], lines[k], true, false);
        }
    } else if (h.cantPause) { // 1843-1848
        draw2d::SetFont(hud_);
        draw2d::Color(h.cantPauseGrey, h.cantPauseGrey, h.cantPauseGrey);
        draw2d::Text(cx + kCantPauseX, GraphicsHeight() - kCantPauseFromBottom, "Can't pause on this floor");
    }

    if (h.introSkipPrompt) { // M6 step 6.5 (plan 15.5, D-152): the intro skip's prompt and its bar
        DrawIntroSkip(h);
    }

    if (h.debugShown) {
        draw2d::SetFont(hud_);
        const int step = draw2d::FontHeight() + 2;
        int y = 6;
        char line[200];
        auto put = [&](int r, int g, int b) {
            draw2d::Color(r, g, b);
            draw2d::Text(8, y, line);
            y += step;
        };
        std::snprintf(line, sizeof line, "RUN %s  seed %d (%s)  tick %u", SectionName(h.section),
                      static_cast<int>(h.seed), h.seedForced ? "forced" : "MilliSecs", static_cast<unsigned>(h.tick));
        put(255, 230, 80);
        std::snprintf(line, sizeof line, "FLOOR %d  ACT %s  TIMER %d   floors %d glimpses %d", h.playerFloor,
                      ActName(h.floorAction), h.floorTimer, h.floorsBuilt, h.glimpses);
        put(160, 255, 160);
        std::snprintf(line, sizeof line, "pos %.2f %.2f %.2f  stamina %.0f%s  intro %d%s%s",
                      static_cast<double>(h.colliderX), static_cast<double>(h.colliderY),
                      static_cast<double>(h.colliderZ), static_cast<double>(h.stamina),
                      h.staminaTimer > 0.0f ? " TIRED" : "", h.introtimer, h.gameStarted ? "  started" : "",
                      h.deathScreen ? "  DEAD" : (h.killTimer > 0 ? "  DYING" : ""));
        put(255, 255, 255);
        // step 5.2: the enemies (Select + L preset, + R spawn, + Start kill) and the death state
        std::snprintf(line, sizeof line, "ENEMIES %d/%d  killtimer %d  restarts %d  preset: %s", h.enemyCount,
                      h.enemyCapacity, h.killTimer, h.restarts, h.enemyPreset);
        put(255, 160, 160);
        std::snprintf(line, sizeof line, "EVENT to force: %s   (Select + R + Left / Right choose, + Up force it below)",
                      h.debugEvent);
        put(255, 200, 120);
        for (int k = 0; k < h.enemyShown; ++k) {
            const EnemyHud &e = h.enemies[k];
            std::snprintf(line, sizeof line, " %s#%d  %.2f %.2f %.2f  dist %.2f spd %.3f anim %.1f %s%s",
                          e.current ? "*" : " ", e.handle, static_cast<double>(e.x), static_cast<double>(e.y),
                          static_cast<double>(e.z), static_cast<double>(e.distance), static_cast<double>(e.speed),
                          static_cast<double>(e.anim), e.dorotation ? "turns" : "fixed", e.seen ? " SEES" : "");
            put(255, 200, 200);
        }
        // step 5.4: the event preset the chord forces and the blocking loop that runs
        static const char *const kSequenceNames[4] = {"-", "WHITE-OUT (4012)", "CREDITS (4294)",
                                                      "DONE SCREEN / INTRO (742)"};
        std::snprintf(line, sizeof line, "EVENT preset: %s   sequence: %s passes %d   language %s", h.eventPreset,
                      kSequenceNames[h.sequence & 3], h.sequencePasses, h.russian ? "ru" : "en");
        put(200, 255, 200);
        std::snprintf(line, sizeof line, "PAD L raw %u,%u dz %.2f,%.2f mag %.2f  R raw %u,%u dz %.2f,%.2f  moving %d",
                      static_cast<unsigned>(h.rawLX), static_cast<unsigned>(h.rawLY), static_cast<double>(h.leftX),
                      static_cast<double>(h.leftY), static_cast<double>(h.leftMag), static_cast<unsigned>(h.rawRX),
                      static_cast<unsigned>(h.rawRY), static_cast<double>(h.rightX), static_cast<double>(h.rightY),
                      h.moving ? 1 : 0);
        put(160, 200, 255);
        draw2d::Color(180, 180, 180);
        std::snprintf(line, sizeof line, "Select+: Up/Down floor -1/+1 (up the stairs / deeper)  Left/Right -10/+10");
        draw2d::Text(8, GraphicsHeight() - 2 * step - 4, line);
        std::snprintf(line, sizeof line,
                      "Cross restart  Circle seed  Square section  Triangle hide   L+R+Triangle render test");
        draw2d::Text(8, GraphicsHeight() - step - 4, line);
        std::snprintf(line, sizeof line,
                      "L enemy preset  R spawn it 2.5 ahead (last: remove all; they kill on touch)  Start kill me");
        draw2d::Text(8, GraphicsHeight() - 3 * step - 4, line);
        std::snprintf(
            line, sizeof line,
            "+L: X next set piece  O force it below  [] ending 1  /\\ ending 2   +R: X next step  O intro  [] "
            "language  /\\ skip");
        draw2d::Text(8, GraphicsHeight() - 4 * step - 4, line);
        std::snprintf(line, sizeof line,
                      "R alone (let go) spawn   Select+R+Left/Right event -/+  +Up force it on the floor below");
        draw2d::Text(8, GraphicsHeight() - 5 * step - 4, line);
    }
}

} // namespace game
