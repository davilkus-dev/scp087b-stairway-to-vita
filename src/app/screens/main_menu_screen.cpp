// The main menu (M6 step 6.4, D-151; plan 15.1; replaces the launcher of game.bb:96-190): Play (opens the section
// selector), Multiplayer (shown but disabled, D-104), Settings, Credits and Manual. No Quit item: on the Vita the PS
// button closes apps (D-119). The background is plain black with the game's title and a thin rule; the owner's
// pre-rendered picture and the music come at the end of development (plan 15.1, TODO), so there is no menu music here.

#include "app/screen_registry.h"

namespace {

constexpr ui::Color kRule{150, 24, 24, 255};

class MainMenuScreen : public ui::Screen {
  public:
    explicit MainMenuScreen(app::Services &) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        ui::PageLayout &layout = page_.layout();
        layout.centeredRows = true;
        layout.left = 280;
        layout.width = 400;
        layout.titleY = 70;
        layout.listTop = 180;
        page_.SetTitle("ui.menu.title");
        page_.AddButton("ui.menu.play", [this]() { stack_->Push("section_select"); });
        ui::Item &multiplayer = page_.AddButton("ui.menu.multiplayer", []() {});
        multiplayer.enabled = false; // shown but disabled (D-104, D-119): focusable, so that its hint can say why
        multiplayer.hint = "ui.menu.multiplayer.hint";
        page_.AddButton("ui.menu.settings", [this]() { stack_->Push("settings"); });
        page_.AddButton("ui.menu.credits", [this]() { stack_->Push("credits"); });
        page_.AddButton("ui.menu.manual", [this]() { stack_->Push("manual"); });
        // no Back at the root of the menu
        page_.SetPrompts(
            {{"ui.prompt.navigate", ui::PromptAction::None}, {"ui.prompt.select", ui::PromptAction::Confirm}});
    }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        out.Fill(330, 160, 300, 2, kRule); // under the title (the "PS Vita port" subtitle was removed by the owner, 2026-12-07)
        page_.Draw(out, ctx);
    }

    void OnCancel(ui::Context &) override {} // the root: nothing to go back to

  private:
    ui::ScreenStack *stack_ = nullptr;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<MainMenuScreen>(services);
}
const app::ScreenRegistrar kRegister(app::kMainMenuScreen, &Make);

} // namespace
