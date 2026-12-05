// The test views page of the debug menu (M6 step 6.3, D-146, D-153): the render TEST scene of M3 and M4 with its views, and the D-108
// profile switch. They replace the chords L + R + Triangle (the scene), R + Select (sign view), R + Triangle (WALK), L + Triangle
// (animation view), L + Select (2D page), L + R + Square (sound page) and Start (profile). While the scene is up the run waits; each
// view's buttons are in its own text at the bottom of the screen. Close the menu (the cancel button) and the view has the pad.

#include "app/screens/debug_screen_util.h"

#include <cstring>

namespace {

constexpr const char *kNeedsWorld = "Needs the world on screen: start a run first.";
constexpr const char *kNeedsScene = "Turn the test scene on first.";

class DebugViewsScreen : public ui::Screen {
  public:
    explicit DebugViewsScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug::Tools &tools = api_.tools;
        debug::DebugState &state = api_.state;
        debug_menu::WidePage(page_);
        page_.SetTitle("TEST VIEWS");
        page_.SetSubtitle("The run waits while the test scene is on. Close the menu to use a view.");
        gates_.Add(
            page_.AddToggle(
                "Render test scene", [&tools]() { return tools.TestMode(); },
                [&tools](bool on) {
                    if (on) {
                        tools.EnterTestMode();
                    } else {
                        tools.LeaveTestMode();
                    }
                }),
            [&tools, &state]() { return tools.TestMode() || state.inWorld; }, kNeedsWorld,
            "Floors 0..60 and the test row. Off: back to the run.");
        page_.AddChoice(
            "View",
            {"free camera and fly-through", "sign view", "WALK mode", "animation view", "2D layer page", "sound page"},
            [&tools]() { return static_cast<int>(tools.View()); },
            [&tools](int i) { tools.SetView(static_cast<debug::TestView>(i)); });
        gates_.Add(page_.ItemAt(page_.ItemCount() - 1), [&tools]() { return tools.TestMode(); }, kNeedsScene,
                   "Left / right: the next view; close the menu to use it.");
        page_.AddChoice(
            "D-108 profile", {"performance", "battery saver"},
            [&tools]() { return std::strcmp(tools.ProfileName(), "performance") == 0 ? 0 : 1; },
            [&tools](int i) {
                const bool wantSaver = i == 1;
                if (wantSaver != (std::strcmp(tools.ProfileName(), "performance") != 0)) {
                    tools.SwitchProfile();
                }
            });
        gates_.Add(page_.ItemAt(page_.ItemCount() - 1), [&tools]() { return tools.TestMode() && !tools.ProfileBusy(); },
                   "Needs the test scene, and no switch under way.",
                   "Clocks, vsync and MSAA change at once; saved as the Mode.");
        page_.AddButton("Close the menu", [this]() { stack_->Clear(); });
        page_.AddButton("Back", [this]() { stack_->Pop(); });
        page_.UseDefaultPrompts(true);
    }

    void Tick(ui::Context &ctx, const ui::UiEvents &events) override {
        gates_.Refresh();
        Screen::Tick(ctx, events);
    }

  private:
    debug::DebugAccess api_;
    ui::ScreenStack *stack_ = nullptr;
    debug_menu::Gates gates_;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<DebugViewsScreen>(services);
}
const app::ScreenRegistrar kRegister("debug_views", &Make);

} // namespace
