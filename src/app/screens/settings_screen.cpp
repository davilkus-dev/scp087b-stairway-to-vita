// The PLACEHOLDER Settings screen (M6 step 6.1, D-150), which doubles as the toolkit's test page for the Vita: one of
// every widget (toggle, slider, choice, a button that opens the confirmation dialog) and a Back button. The values are
// local to the page and are not saved, except the language choice: that is the real Language setting of the save data
// (core::Save(), step 6.2), written when the page is left. It really switches the menus' language at once (the strings
// are looked up by key every frame), and the Russian text, the Cyrillic glyphs of the menu font and the button symbols
// are all on screen to look at. Step 6.5 replaces this file with the real settings (every row applied at once and saved
// by step 6.2's settings), step 6.6 with the language switch.

#include "app/screen_registry.h"
#include "core/save_data.h"

namespace {

class SettingsScreen : public ui::Screen {
  public:
    explicit SettingsScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        page_.SetTitle("ui.menu.settings");
        page_.SetSubtitle("ui.test.subtitle");
        page_.AddToggle("ui.test.toggle", &toggle_);
        page_.AddSlider("ui.test.slider", 0.0f, 100.0f, 5.0f, &slider_, "%.0f%%");
        page_.AddChoice(
            "ui.test.language", {"ui.language.en", "ui.language.ru"}, [this]() { return services_.Russian() ? 1 : 0; },
            [this](int index) { services_.SetRussian(index == 1); });
        page_.AddButton("ui.test.dialog", [this]() {
            ui::ConfirmSpec spec;
            spec.title = "ui.test.dialog.title";
            spec.text = "ui.test.dialog.text";
            spec.onYes = [this]() { services_.Log("UI: the test dialog was answered Yes"); };
            spec.onNo = [this]() { services_.Log("UI: the test dialog was answered No"); };
            ui::PushConfirm(*stack_, std::move(spec));
        });
        page_.AddButton("ui.back", [this]() {
            core::Save()
                .Commit(); // leaving Settings is a commit moment (core/save_data.h): the language choice is saved
            stack_->Pop();
        });
        page_.UseDefaultPrompts(true);
    }

    void OnCancel(ui::Context &ctx) override {
        core::Save().Commit();
        Screen::OnCancel(ctx);
    }

  private:
    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
    bool toggle_ = false;
    float slider_ = 50.0f;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<SettingsScreen>(services);
}
const app::ScreenRegistrar kRegister("settings", &Make);

} // namespace
