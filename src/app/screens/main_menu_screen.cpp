// The PLACEHOLDER main menu (M6 step 6.1, D-150): Play, a disabled Multiplayer item, and Settings, Credits and Manual
// as stubs that open a screen and come back. It proves the flow (menu -> loading -> intro -> run -> back to the menu)
// with the toolkit. Step 6.4 replaces this file with the real main menu and the section selector under the same id
// (kMainMenuScreen); plan 15.1: no Quit item, the PS button closes apps (D-119).

#include "app/screen_registry.h"

namespace {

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
        layout.listTop = 170;
        page_.SetTitle("ui.menu.title");
        page_.AddButton("ui.menu.play", [this]() { services_.RequestPlay(game::Section::Upper); });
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

    void OnCancel(ui::Context &) override {} // the root: nothing to go back to

  private:
    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<MainMenuScreen>(services);
}
const app::ScreenRegistrar kRegister(app::kMainMenuScreen, &Make);

} // namespace
