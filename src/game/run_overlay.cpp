#include "game/run_overlay.h"

#include "core/blitz_primitives.h"
#include "engine/assets/string_file.h"
#include "engine/render/draw2d.h"
#include "game/act.h"

#include <cstdio>

namespace game {
namespace {

// Positions relative to (GraphicsWidth() / 2, GraphicsHeight() / 2); each line is a shadow (Color 10,10,10) drawn first
// and the text in the grey of PauseTimer 3 pixels up and to the right (docs/ARCHITECTURE.md, tests/draw2d_port.py).
constexpr int kPausedShadowX = -197, kPausedShadowY = -115;   // game.bb:895
constexpr int kPausedX = -194, kPausedY = -118;               // game.bb:897
constexpr int kContinueShadowY = 2, kContinueY = 0;           // game.bb:901, 903
constexpr int kQuitShadowY = 21, kQuitY = 19;                 // game.bb:906, 908
constexpr int kSensPromptShadowY = 41, kSensPromptY = 39;     // game.bb:910, 912
constexpr int kSensShadowX = -84, kSensShadowY = 61;          // game.bb:915
constexpr int kSensX = -81, kSensY = 59;                      // game.bb:917
constexpr int kCantPauseX = -151, kCantPauseFromBottom = 150; // game.bb:1846
constexpr int kDiedShadowX = -227, kDiedShadowY = -115;       // game.bb:5491 (the shadow of "YOU DIED")
constexpr int kDiedX = -224, kDiedY = -118;                   // game.bb:5493
// The prompts of the Vita are centred on the middle of the original's quit line (D-137 item 13): -111 + 198 / 2.
constexpr int kPromptCentreX = -111 + 198 / 2;
constexpr int kPromptShadowCentreX = kPromptCentreX - 3;

int Min(int a, int b) {
    return a < b ? a : b;
}

} // namespace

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
    return true;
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

    if (h.paused) {
        const int grey = h.pauseTimer;
        draw2d::SetFont(pretext_); // game.bb:893 (the pause loop's SetFont font, set by 958)
        draw2d::Color(10, 10, 10);
        draw2d::Text(cx + kPausedShadowX, cy + kPausedShadowY, "PAUSED");
        draw2d::Color(grey, grey, grey);
        draw2d::Text(cx + kPausedX, cy + kPausedY, "PAUSED");

        draw2d::SetFont(hud_); // 899
        // DEVIATION(D-123, D-138): the Vita prompts name the buttons of the Vita.
        const char *lines[3] = {text("prompt.resume"), text("prompt.quit"), text("prompt.sensitivity")};
        const int shadowY[3] = {kContinueShadowY, kQuitShadowY, kSensPromptShadowY};
        const int y[3] = {kContinueY, kQuitY, kSensPromptY};
        for (int k = 0; k < 3; ++k) {
            draw2d::Color(10, 10, 10);
            draw2d::Text(cx + kPromptShadowCentreX, cy + shadowY[k], lines[k], true, false);
            draw2d::Color(grey, grey, grey);
            draw2d::Text(cx + kPromptCentreX, cy + y[k], lines[k], true, false);
        }
        if (h.sensTimer > 10) { // 914-918: "Sensitivity: " + Int(sensitivity*100)/100.0
            const float shown = static_cast<float>(core::blitz::ToInt(h.sensitivity * 100.0f)) / 100.0f;
            char value[40];
            std::snprintf(value, sizeof value, "%s %s", text("pause.sensitivity"),
                          core::blitz::FloatToString(shown).c_str());
            const int sensGrey = Min(h.pauseTimer, h.sensTimer);
            draw2d::Color(10, 10, 10);
            draw2d::Text(cx + kSensShadowX, cy + kSensShadowY, value);
            draw2d::Color(sensGrey, sensGrey, sensGrey);
            draw2d::Text(cx + kSensX, cy + kSensY, value);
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
        std::snprintf(line, sizeof line, "EVENT to force: %s   (Select + L + Left / Right choose, + Up force it below)",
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
            "L alone (let go) next enemy preset   Select+L+Left/Right event -/+  +Up force it on the floor below");
        draw2d::Text(8, GraphicsHeight() - 4 * step - 4, line);
    }
}

} // namespace game
