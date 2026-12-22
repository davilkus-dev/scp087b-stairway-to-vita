// The Settings screen (M6 step 6.5, plan 15.3, D-152, D-148 item 6): ONE screen for the main menu and the pause menu,
// every row applied at once and saved. The screen only writes core::Save().Settings() (the one copy of every setting,
// step 6.2); app::AppFlow::ApplySettings reads it every tick and hands what changed to the renderer (gamma), the clocks
// (Mode), the engine audio (volumes) and the run (brightness, look sensitivity, invert), so a row has the same effect
// whoever changed it. The screen commits (core::Save().Commit(), written off the simulation thread, only if something
// changed) when it is left, as D-149 item 6 says; the app also commits at quit.
//
// In the pause menu (Services::InGame) the page sits over the frozen world: a dark panel behind the rows, the world's
// gamma visible at its sides, and the Language row DISABLED with its hint (plan 15.3: the game's assets for the current
// language are already loaded; the language is changed in the main menu). Rows whose label or value does not fit the
// 720 px column at the menu font are the translators' to keep short (tools/check_strings.py checks the glyphs, not the
// width).

#include "app/app_state.h"
#include "app/screen_registry.h"
#include "core/save_data.h"

#include <cmath>
#include <utility>

namespace {

// Applies `edit` to a copy of the settings and stores it (SetSettings sanitizes and marks the save dirty only on a
// change).
template <class F> void Edit(F edit) {
    core::SaveSettings settings = core::Save().Settings();
    edit(settings);
    core::Save().SetSettings(settings);
}

class SettingsScreen : public ui::Screen {
  public:
    explicit SettingsScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        inGame_ = services_.InGame();
        page_.SetTitle("ui.menu.settings");

        // --- Display
        // Brightness: the original's `Brightness` (game.bb:46, 10..150, default 80; its launcher slider moved one step
        // per pixel). A step of 5 here: 29 positions, and 80 is one of them.
        page_
            .AddSlider(
                "ui.settings.brightness", 10.0f, 150.0f, 5.0f,
                []() { return static_cast<float>(core::Save().Settings().brightness); },
                [](float v) {
                    Edit([v](core::SaveSettings &s) { s.brightness = static_cast<std::int16_t>(std::lround(v)); });
                },
                "%.0f")
            .hint = "ui.settings.brightness.hint";
        // Display gamma: post_final, 0.80 .. 1.60 in steps of 0.05 (plan 15.3, D-148 item 6); 1.00 changes nothing.
        page_
            .AddSlider(
                "ui.settings.gamma", 0.80f, 1.60f, 0.05f,
                []() { return static_cast<float>(core::Save().Settings().gammaX100) / 100.0f; },
                [](float v) {
                    Edit([v](core::SaveSettings &s) {
                        s.gammaX100 = static_cast<std::uint16_t>(std::lround(v * 100.0f));
                    });
                },
                "%.2f")
            .hint = "ui.settings.gamma.hint";
        // The first-launch calibration screen again (post-port batch 2, D-170): the same gamma, with three example pictures.
        page_.AddButton("ui.settings.calibrate", [this]() { stack_->Push(app::kCalibrationScreen); }).hint =
            "ui.settings.calibrate.hint";
        // Mode: the D-108 clock profiles (Performance 60 fps, Battery saver 30 fps and no MSAA), switched at once.
        page_
            .AddChoice(
                "ui.settings.mode", {"ui.settings.mode.performance", "ui.settings.mode.battery"},
                []() { return static_cast<int>(core::Save().Settings().powerMode); },
                [](int index) {
                    Edit([index](core::SaveSettings &s) { s.powerMode = static_cast<std::uint8_t>(index); });
                })
            .hint = "ui.settings.mode.hint";

        // --- Controls
        // Look sensitivity: the original's range (`Sensitivity = Max(0.1, Min(10, Sensitivity))`, game.bb:948; default
        // 0.75). The original's pause keys moved it by 0.01, then by 0.05 after a long press; a step of 0.05 here (0.75
        // is on it).
        page_
            .AddSlider(
                "ui.settings.sensitivity", 0.1f, 10.0f, 0.05f, []() { return core::Save().Settings().lookSensitivity; },
                [](float v) { Edit([v](core::SaveSettings &s) { s.lookSensitivity = v; }); }, "%.2f")
            .hint = "ui.settings.sensitivity.hint";
        page_
            .AddToggle(
                "ui.settings.invert", []() { return core::Save().Settings().invertLookY != 0; },
                [](bool on) { Edit([on](core::SaveSettings &s) { s.invertLookY = on ? 1 : 0; }); })
            .hint = "ui.settings.invert.hint";

        // --- Audio (0..100 %): Master is SoLoud's global volume, Music and Effects are groups of the engine audio
        AddVolume(
            "ui.settings.volume.master", "ui.settings.volume.master.hint",
            [](const core::SaveSettings &s) { return s.volMaster; },
            [](core::SaveSettings &s, std::uint8_t v) { s.volMaster = v; });
        AddVolume(
            "ui.settings.volume.music", "ui.settings.volume.music.hint",
            [](const core::SaveSettings &s) { return s.volMusic; },
            [](core::SaveSettings &s, std::uint8_t v) { s.volMusic = v; });
        AddVolume(
            "ui.settings.volume.effects", "ui.settings.volume.effects.hint",
            [](const core::SaveSettings &s) { return s.volEffects; },
            [](core::SaveSettings &s, std::uint8_t v) { s.volEffects = v; });

        // --- Gameplay
        page_
            .AddToggle(
                "ui.settings.skipintro", []() { return core::Save().Settings().skipIntro != 0; },
                [](bool on) { Edit([on](core::SaveSettings &s) { s.skipIntro = on ? 1 : 0; }); })
            .hint = "ui.settings.skipintro.hint";
        // Classic balance (D-195): the original's numbers for the events instead of the rebalanced ones. It applies
        // from the next run; in the pause menu the row is shown disabled with the state of the run, which cannot
        // change.
        ui::Item &classic = page_.AddToggle(
            "ui.settings.classic", []() { return core::Save().Settings().classicBalance != 0; },
            [](bool on) { Edit([on](core::SaveSettings &s) { s.classicBalance = on ? 1 : 0; }); });
        classic.hint = inGame_ ? "ui.settings.classic.locked" : "ui.settings.classic.hint";
        if (inGame_) {
            classic.enabled = false;
        }
        page_
            .AddToggle(
                "ui.settings.unlock", []() { return core::Save().Settings().unlockAllSections != 0; },
                [](bool on) { Edit([on](core::SaveSettings &s) { s.unlockAllSections = on ? 1 : 0; }); })
            .hint = "ui.settings.unlock.hint";

        // --- Language: Automatic / English / Русский (the Language setting of the save data; the menus follow it at
        // once). Shown disabled in the pause menu: the game's assets of the current language are loaded (plan 15.3).
        ui::Item &language = page_.AddChoice(
            "ui.settings.language", {"ui.settings.language.auto", "ui.language.en", "ui.language.ru"},
            []() { return static_cast<int>(core::Save().Settings().language); },
            [this](int index) {
                Edit([index](core::SaveSettings &s) { s.language = static_cast<std::uint8_t>(index); });
                services_.Log(index == 1 ? "UI: language setting is now English"
                                         : (index == 2 ? "UI: language setting is now Russian"
                                                       : "UI: language setting is now Automatic"));
            });
        language.hint = inGame_ ? "ui.settings.language.locked" : "ui.settings.language.hint";
        if (inGame_) {
            language.enabled = false;
        }

        page_.AddButton("ui.back", [this]() { Leave(); });
        // The owner's addition (step 6.3's combination, D-153): a dim line, smallest menu font, not a row that can be
        // selected, at the very end of the list (below Back) telling players who want or need it how to open and close
        // the debug menu. Shown in both places the page is reached from: the pause menu's Settings is where a player in
        // a run looks.
        page_.AddLabel("ui.settings.debug");
        page_.UseDefaultPrompts(true);
    }

    void OnCancel(ui::Context &) override { Leave(); }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        if (inGame_) { // over the frozen world: a dark panel behind the rows, the picture and its gamma stay visible
                       // around it
            const ui::PageLayout &layout = page_.layout();
            out.Fill(layout.left - 24, 8, layout.width + 48, ui::kScreenHeight - 16, ui::Color{0, 0, 0, 170});
        }
        page_.Draw(out, ctx);
    }

  private:
    // The one way out: leaving Settings is a commit moment (core/save_data.h, D-149 item 6).
    void Leave() {
        core::Save().Commit();
        stack_->Pop();
    }

    template <class Get, class Set> void AddVolume(const char *label, const char *hint, Get get, Set set) {
        page_
            .AddSlider(
                label, 0.0f, 100.0f, 5.0f, [get]() { return static_cast<float>(get(core::Save().Settings())); },
                [set](float v) {
                    Edit([set, v](core::SaveSettings &s) { set(s, static_cast<std::uint8_t>(std::lround(v))); });
                },
                "%.0f%%")
            .hint = hint;
    }

    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
    bool inGame_ = false;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<SettingsScreen>(services);
}
const app::ScreenRegistrar kRegister("settings", &Make);

} // namespace
