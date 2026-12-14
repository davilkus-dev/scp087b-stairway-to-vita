// The test views page of the debug menu (M6 step 6.3, D-146, D-153): the render TEST scene of M3 and M4 with its views, and the D-108
// profile switch. They replace the chords L + R + Triangle (the scene), R + Select (sign view), R + Triangle (WALK), L + Triangle
// (animation view), L + Select (2D page) and L + R + Square (sound page); the profile is the Settings' Mode row's value (D-152). While the scene is up the run waits; each
// view's buttons are in its own text at the bottom of the screen. Close the menu (the cancel button) and the view has the pad.

#include "app/screens/debug_screen_util.h"
#include "core/save_data.h"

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
            "Floors 0..60 and the test row; built on first use (about a second). Off: back to the run.");
        page_.AddChoice(
            "View",
            {"free camera and fly-through", "sign view", "WALK mode", "animation view", "2D layer page", "sound page"},
            [&tools]() { return static_cast<int>(tools.View()); },
            [&tools](int i) { tools.SetView(static_cast<debug::TestView>(i)); });
        gates_.Add(page_.ItemAt(page_.ItemCount() - 1), [&tools]() { return tools.TestMode(); }, kNeedsScene,
                   "Left / right: the next view; close the menu to use it.");
        // The D-108 profile IS the Mode setting of Settings (step 6.5, D-152): this row edits the same saved value, and the app flow
        // applies it at once, as it does for Settings. Works anywhere.
        page_.AddChoice(
                "D-108 profile (Settings Mode)", {"performance", "battery saver"},
                []() { return static_cast<int>(core::Save().Settings().powerMode); },
                [](int i) {
                    core::SaveSettings settings = core::Save().Settings();
                    settings.powerMode = static_cast<std::uint8_t>(i);
                    core::Save().SetSettings(settings);
                    core::Save().Commit(); // written only if it changed, off the simulation thread
                })
            .hint = "Clocks, vsync and MSAA change at once; saved as the Mode.";
        // D-173 (owner request 2026-12-14): the texture LOD bias of the 3D textures that carry it (1/8 mip level per step). The same choice is
        // cycled by Select + Square (debug/debug_combo.h) while the world is on screen. Debug only: not saved, a launch starts at the default.
        page_.AddChoice(
                "Texture LOD bias", {"0 (none)", "-0.25", "-0.5 (release)", "-0.75"},
                [&tools]() { return tools.LodBiasMode(); }, [&tools](int i) { tools.SetLodBiasMode(i); })
            .hint = "Debug only, not saved. Select + Square cycles it in the world.";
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
