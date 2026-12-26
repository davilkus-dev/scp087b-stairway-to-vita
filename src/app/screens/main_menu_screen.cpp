// D-197: with a saved run a "Continue" row comes first and has the focus; its hint names the section and the floor. AppFlow
// makes a new screen whenever it enters the main menu, so the row follows the run that has just ended.
//
// The main menu (M6 step 6.4, D-151; plan 15.1; replaces the launcher of game.bb:96-190): Play (opens the section
// selector), Multiplayer (shown but disabled, D-104), Settings, Credits and Manual. No Quit item: on the Vita the PS
// button closes apps (D-119). The background is plain black with the game's title and a thin rule; the owner's
// pre-rendered picture and the music come at the end of development (plan 15.1, TODO), so there is no menu music here.

#include "app/screen_registry.h"
#include "core/run_save.h"
#include "game/section.h"

#include <string>

namespace {

constexpr const char *kSectionNames[game::kSectionCount] = {"ui.section.upper", "ui.section.lower", "ui.section.second"};

constexpr ui::Color kRule{150, 24, 24, 255};

class MainMenuScreen : public ui::Screen {
  public:
    explicit MainMenuScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        ui::PageLayout &layout = page_.layout();
        layout.centeredRows = true;
        layout.left = 280;
        layout.width = 400;
        layout.titleY = 70;
        layout.listTop = 180;
        page_.SetTitle("ui.menu.title");
        Build(ctx, 0);
        // no Back at the root of the menu
        page_.SetPrompts(
            {{"ui.prompt.navigate", ui::PromptAction::None}, {"ui.prompt.select", ui::PromptAction::Confirm}});
    }

    // Back from a page: the language of the hint may have changed. The rows are the same: a saved run ends only in a run.
    void OnResume(ui::Context &ctx) override { Build(ctx, page_.Focus()); }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        out.Fill(330, 160, 300, 2, kRule); // under the title (the "PS Vita port" subtitle was removed by the owner, 2026-12-07)
        page_.Draw(out, ctx);
    }

    void OnCancel(ui::Context &) override {} // the root: nothing to go back to

  private:
    void Build(ui::Context &ctx, int focus) {
        page_.Clear();
        if (core::RunSave().HasRun()) {
            page_.AddButton("ui.menu.continue", [this]() { services_.RequestContinue(); }).hint = SavedRunText(ctx);
        }
        page_.AddButton("ui.menu.play", [this]() { stack_->Push("section_select"); });
        ui::Item &multiplayer = page_.AddButton("ui.menu.multiplayer", []() {});
        multiplayer.enabled = false; // shown but disabled (D-104, D-119): focusable, so that its hint can say why
        multiplayer.hint = "ui.menu.multiplayer.hint";
        page_.AddButton("ui.menu.settings", [this]() { stack_->Push("settings"); });
        page_.AddButton("ui.menu.credits", [this]() { stack_->Push("credits"); });
        page_.AddButton("ui.menu.manual", [this]() { stack_->Push("manual"); });
        page_.SetFocus(focus);
    }

    // "The First — Upper sector, floor 57, classic balance"
    static std::string SavedRunText(const ui::Context &ctx) {
        const core::RunInfo &info = core::RunSave().Info();
        std::string text;
        if (info.section < game::kSectionCount) {
            text = std::string(ctx.Text(kSectionNames[info.section])) + ", ";
        }
        text += std::string(ctx.Text("ui.continue.floor")) + " " + std::to_string(info.floor);
        if (info.classicBalance != 0) {
            text += std::string(", ") + ctx.Text("ui.continue.classic");
        }
        return text;
    }

    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<MainMenuScreen>(services);
}
const app::ScreenRegistrar kRegister(app::kMainMenuScreen, &Make);

} // namespace
