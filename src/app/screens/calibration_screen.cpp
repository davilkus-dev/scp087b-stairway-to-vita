// The display-gamma calibration screen (post-port batch 2, owner request 2026-12-12, TODO C2, D-170): a console-style
// "adjust until the left image is barely visible" screen with three example pictures of the Smiler, a gamma slider and
// nothing else: the slider is the only row and the enter button confirms (owner, 2026-12-14). It opens once on the first
// launch, over the main menu (the menu music stays silent until it closes, AppFlow::MusicWanted), and again from Settings
// ("Calibrate display gamma").
//
// WHAT IT CHANGES: only the display gamma of post_final (D-137 item 9, the Settings row "Display gamma", the same
// `gammaX100`, 0.80 .. 1.60 in steps of 0.05, default 1.00), never the original's Brightness (AmbientLight, gameplay).
// It writes core::Save().Settings() like the Settings screen does; AppFlow::ApplySettings hands the value to the renderer.
//
// THE PICTURES. The menus are drawn after post_final, so the display gamma does not reach them (D-137 item 4). Each example
// image is therefore drawn THROUGH the post_final program (DrawCommand::Image, painter::DrawImageGamma): the full-brightness
// Smiler with rgb ^ (1 / gamma). The three levels are made by a black cover over it: because a power law factorises,
// (t * v) ^ (1 / gamma) = t^(1/gamma) * v^(1/gamma), the cover's alpha is 1 - t^(1/gamma) for the level t. So the stored picture
// never holds near-black values (DXT1 would band them) and the levels are exact for every gamma.
//
// THE FLAG. `calibrationDone` (settings byte 18 of the save layout since version 1, never set before this screen) is set and
// committed when the player confirms (the enter button) the first time. Every save written by 1.0.0 has it 0, so the screen is shown once
// to existing players too. On the first launch the cancel button does nothing (the screen has to be confirmed); from Settings
// the cancel button leaves, keeping what the slider says (as every Settings row does).

#include "app/app_state.h"
#include "app/calibration_levels.h"
#include "app/screen_registry.h"
#include "core/save_data.h"
#include "engine/ui/font_set.h"

#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

namespace {

// Layout, in the 960 x 544 pixels of the screen.
constexpr int kTile = 224;                                     // the stored picture's size (tools/assets/port_images.py)
constexpr int kGap = 40;
constexpr int kTilesX = (ui::kScreenWidth - (3 * kTile + 2 * kGap)) / 2; // 104
constexpr int kTilesY = 64;
constexpr int kTextY = kTilesY + kTile + 10;                   // the instruction under the pictures
constexpr int kTextWidth = 800;
constexpr int kSliderY = 392; // the slider's row (one row: 38 px pitch, then the prompt row at 502)
constexpr int kRowLeft = 272, kRowWidth = 416; // the row: its track (200 px) is centred on x = 480, see OnPush

constexpr ui::Color kBlack{0, 0, 0, 255};

int GammaX100() {
    return core::Save().Settings().gammaX100;
}

class CalibrationScreen : public ui::Screen {
  public:
    explicit CalibrationScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        firstTime_ = core::Save().Settings().calibrationDone == 0;
        ui::PageLayout &layout = page_.layout();
        // The slider row has NO label (owner, 2026-12-14: the title at the top says what it is; this replaces the fix of the label
        // that ran into the track): only the track and the number. The page draws the track at left + width - 20 - 76 - 12 - 200,
        // so this row puts the 200 px track at x 380..580, centred on the 960 px screen, the number to its right.
        layout.left = kRowLeft;
        layout.width = kRowWidth;
        layout.titleY = 12;
        layout.listTop = kSliderY;
        layout.listBottom = kSliderY + layout.rowPitch + 4;
        page_.SetTitle("ui.calibration.title");
        // The same value and range as Settings > Display gamma (D-148 item 6, plan 15.3).
        page_.AddSlider(
            "", 0.80f, 1.60f, 0.05f, []() { return static_cast<float>(GammaX100()) / 100.0f; },
            [](float v) {
                core::SaveSettings settings = core::Save().Settings();
                settings.gammaX100 = static_cast<std::uint16_t>(std::lround(v * 100.0f));
                core::Save().SetSettings(settings);
            },
            "%.2f");
        // The slider is the only row: the enter button (or a tap on the Continue prompt) confirms the value.
        page_.SetConfirmHandler([this]() { Confirm(); });
        // First time: the screen has to be confirmed, so there is no Back; from Settings there is.
        std::vector<ui::Prompt> prompts = {{"ui.prompt.adjust", ui::PromptAction::None},
                                           {"ui.prompt.continue", ui::PromptAction::Confirm}};
        if (!firstTime_) {
            prompts.push_back({"ui.prompt.back", ui::PromptAction::Cancel});
        }
        page_.SetPrompts(std::move(prompts));
        if (firstTime_) {
            services_.Log("UI: the display gamma calibration screen opens (the first time: calibrationDone is 0)");
        }
    }

    void OnCancel(ui::Context &) override {
        if (firstTime_) {
            return; // confirmed with Continue only
        }
        core::Save().Commit(); // the slider changed the gamma: leaving is a commit moment, as in Settings
        stack_->Pop();
    }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        // The whole screen black: it covers the hallway picture of the main menu (or the frozen world of the pause menu).
        out.Fill(0, 0, ui::kScreenWidth, ui::kScreenHeight, kBlack);
        const int gamma = GammaX100();
        for (int i = 0; i < 3; ++i) {
            const int x = kTilesX + i * (kTile + kGap);
            out.Image(ui::ImageId::CalibrationSmiler, x, kTilesY, kTile, kTile, gamma);
            // the black cover that leaves t ^ (1 / gamma) of the picture (calibration_levels.h)
            out.Fill(x, kTilesY, kTile, kTile,
                     ui::Color{0, 0, 0, static_cast<std::uint8_t>(app::CalibrationCoverAlpha(app::kCalibrationLevels[i], gamma))});
        }
        // The instruction, centred, wrapped to 800 px.
        ui::WrappedText text;
        ui::Wrap(ctx.fonts, ui::FontId::Small, ctx.Text("ui.calibration.text"), kTextWidth, text);
        const int lineHeight = ctx.fonts.Height(ui::FontId::Small) + 4;
        for (int i = 0; i < text.count; ++i) {
            const int width = ctx.fonts.Width(ui::FontId::Small, text.line[i]);
            out.Text(ui::FontId::Small, (ui::kScreenWidth - width) / 2, kTextY + i * lineHeight, text.line[i],
                     ui::Color{200, 200, 200, 255});
        }
        page_.Draw(out, ctx);
    }

  private:
    void Confirm() {
        core::SaveSettings settings = core::Save().Settings();
        settings.calibrationDone = 1;
        core::Save().SetSettings(settings);
        core::Save().Commit();
        char line[96];
        std::snprintf(line, sizeof line, "UI: display gamma calibrated: gamma %.2f, calibrationDone 1 (saved)",
                      static_cast<double>(settings.gammaX100) / 100.0);
        services_.Log(line);
        stack_->Pop();
    }

    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
    bool firstTime_ = false;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<CalibrationScreen>(services);
}
const app::ScreenRegistrar kRegister(app::kCalibrationScreen, &Make);

} // namespace
