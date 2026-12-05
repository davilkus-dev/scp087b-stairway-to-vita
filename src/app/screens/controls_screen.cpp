// The Controls screen (M6 step 6.5, plan 15.4, D-152): the button map of D-105, read only, in both languages, with the
// button symbols of the menu font. Opened from the pause menu (and any later menu: it is a plain screen with the id
// "controls"). The texts are string-table keys, so the map follows the language setting and the system's enter button
// (Cross or Circle) at once. Nothing here can be changed: the controls are fixed (D-105; the stick dead zone too, owner
// 2026-12-03).

#include "app/screen_registry.h"

namespace {

class ControlsScreen : public ui::Screen {
  public:
    explicit ControlsScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        inGame_ = services_.InGame();
        page_.SetTitle("ui.controls.title");
        static const char *const kRows[] = {"ui.controls.move",     "ui.controls.look",  "ui.controls.sprint",
                                            "ui.controls.interact", "ui.controls.pause", "ui.controls.confirm",
                                            "ui.controls.skip"};
        for (const char *key : kRows) {
            page_.AddLabel(key);
        }
        page_.AddButton("ui.back", [this]() { stack_->Pop(); });
        page_.UseDefaultPrompts(true);
    }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        if (inGame_) { // over the frozen world, like the Settings page
            const ui::PageLayout &layout = page_.layout();
            out.Fill(layout.left - 24, 8, layout.width + 48, ui::kScreenHeight - 16, ui::Color{0, 0, 0, 170});
        }
        page_.Draw(out, ctx);
    }

  private:
    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
    bool inGame_ = false;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<ControlsScreen>(services);
}
const app::ScreenRegistrar kRegister("controls", &Make);

} // namespace
