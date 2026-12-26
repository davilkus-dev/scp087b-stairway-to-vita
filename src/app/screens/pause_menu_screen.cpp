// The pause menu (M6 step 6.5, plan 15.4, D-152): Resume, Settings, Controls and Quit to main menu (a confirmation
// dialog). It is the root of the screen stack while the app is in the Pause state (AppFlow::OpenPauseMenu) and is drawn
// OVER the original's pause screen: the frozen, blurred frame and the "PAUSED" title (game.bb:887-934, ported in M5,
// drawn by the run's own 2D layer) stay as they were; the three prompt lines of the original and the sensitivity keys
// are this menu and the Settings row now. The simulation does not tick while paused (the run's loop passes only freeze
// and blur).
//
// Start closes it as it opened it; so does the back button (the cancel button of the system's pair). Resume does what
// Start did in the original: the run's own `KeyHit(1)` ends the pause loop (Services::ResumeGame). Quit asks first
// (default answer No) and says what is lost: the whole game, or, with a saved run (D-197), what came after it; on Yes the run takes the quit through its own loop (Services::QuitToMenu) and the app goes to
// the main menu.

#include "app/app_state.h"
#include "app/screen_registry.h"
#include "core/run_save.h"

#include <string>

namespace {

class PauseMenuScreen : public ui::Screen {
  public:
    explicit PauseMenuScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        ui::PageLayout &layout = page_.layout();
        layout.centeredRows = true;
        layout.left = 300;
        layout.width = 360;
        layout.listTop = 300; // under the 128 px "PAUSED" of the original (drawn at GraphicsHeight / 2 - 118)
        layout.listBottom = 452;
        page_.AddButton("ui.pause.resume", [this]() { services_.ResumeGame(); });
        page_.AddButton("ui.pause.settings", [this]() { stack_->Push("settings"); });
        page_.AddButton("ui.pause.controls", [this]() { stack_->Push("controls"); });
        strings_ = &ctx.strings;
        page_.AddButton("ui.pause.quit", [this]() {
            ui::ConfirmSpec spec;
            spec.title = "ui.pause.quit.title";
            spec.text = QuitText();
            spec.onYes = [this]() { services_.QuitToMenu(); };
            ui::PushConfirm(*stack_, std::move(spec));
        });
        page_.SetPrompts({{"ui.prompt.navigate", ui::PromptAction::None},
                          {"ui.prompt.select", ui::PromptAction::Confirm},
                          {"ui.prompt.resume", ui::PromptAction::None}});
    }

    void Tick(ui::Context &ctx, const ui::UiEvents &events) override {
        if (events.start) { // Start opened the pause screen and closes it
            services_.ResumeGame();
            return;
        }
        Screen::Tick(ctx, events);
    }

    // The back button closes the menu too (a convenience; the plan names Start).
    void OnCancel(ui::Context &) override { services_.ResumeGame(); }

    // Not opaque: the frame under it is the world, and the stack draws only what is above the topmost opaque screen.
    bool Opaque() const override { return false; }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        const ui::PageLayout &layout = page_.layout();
        out.Fill(layout.left - 20, layout.listTop - 8, layout.width + 40, 4 * layout.rowPitch + 12,
                 ui::Color{0, 0, 0, 150});
        page_.Draw(out, ctx);
    }

  private:
    std::string QuitText() const {
        const char *saved = strings_->Get("ui.pause.quit.saved"), *after = strings_->Get("ui.pause.quit.after");
        if (!core::RunSave().HasRun() || saved == nullptr || after == nullptr) {
            return "ui.pause.quit.text";
        }
        return std::string(saved) + " " + std::to_string(core::RunSave().Info().floor) + ". " + after;
    }

    app::Services &services_;
    const core::StringTable *strings_ = nullptr; // the language cannot change while the game is paused
    ui::ScreenStack *stack_ = nullptr;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<PauseMenuScreen>(services);
}
const app::ScreenRegistrar kRegister(app::kPauseMenuScreen, &Make);

} // namespace
