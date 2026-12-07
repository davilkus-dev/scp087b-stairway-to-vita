// The DEBUG MENU, its root page and the overlays page (M6 step 6.3, D-146, D-153). Four buttons held together open it
// (debug/debug_combo.h), two held together turn debug mode off. It replaces the Select chords and the always-on debug text of
// M5: every tool of those is an entry here (docs/ARCHITECTURE.md "The debug menu" has the map). The pages after this one are in
// debug_run_screen.cpp, debug_events_screen.cpp and debug_views_screen.cpp.
//
// The menu is a stack of its own (app_flow.cpp) over the run, which waits while it is open, or over the main menu. Cancel (the
// back button) leaves a page; leaving the root closes the menu and the run goes on.

#include "app/screens/debug_screen_util.h"
#include "debug/debug_combo.h"

namespace {

class DebugMenuScreen : public ui::Screen {
  public:
    explicit DebugMenuScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug_menu::WidePage(page_);
        page_.SetTitle("DEBUG MENU");
        page_.SetSubtitle("Select + Start turns debug mode off.");
        page_.AddButton("Overlays", [this]() { stack_->Push("debug_overlays"); });
        page_.AddButton("Player: noclip, floors", [this]() { stack_->Push("debug_player"); });
        page_.AddButton("Run: restart, seed, section", [this]() { stack_->Push("debug_run"); });
        page_.AddButton("Enemies", [this]() { stack_->Push("debug_enemies"); });
        page_.AddButton("Events, endings, intro", [this]() { stack_->Push("debug_events"); });
        page_.AddButton("Test views and D-108 profile", [this]() { stack_->Push("debug_views"); });
        page_.AddButton("Benchmark (temporary, D-155)", [this]() { stack_->Push("debug_bench"); }); // BENCH(D-155)
        page_.AddButton("Close the menu", [this]() { stack_->Clear(); });
        page_.AddButton("Turn debug mode off", [this]() {
            api_.tools.DisableDebug(); // the overlays go off, noclip and the test scene are left
            stack_->Clear();
        });
        page_.UseDefaultPrompts(true);
    }

  private:
    debug::DebugAccess api_;
    ui::ScreenStack *stack_ = nullptr;
};

class DebugOverlaysScreen : public ui::Screen {
  public:
    explicit DebugOverlaysScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug_menu::WidePage(page_);
        page_.SetTitle("OVERLAYS");
        debug::DebugOverlays &o = api_.state.overlays;
        page_.AddToggle("HUD lines (run state, enemies)", &o.hudLines).hint =
            "The run's own debug lines; in the test scene its text.";
        page_.AddToggle("Frame and tick stats", &o.stats).hint = "fps, frame and tick time (average, worst), draws, floors.";
        page_.AddToggle("Pick and audio counters", &o.counters).hint = "LinePick / EntityVisible per second, audio voices.";
        page_.AddToggle("Input values", &o.input).hint = "Raw and dead-zoned sticks, the buttons held.";
        page_.AddToggle("Performance", &o.perf).hint = "CDRAM and RAM free, the profile. GPU time: not available.";
        page_.AddButton("All overlays off", [&o]() { o = debug::DebugOverlays{}; });
        page_.AddButton("Back", [this]() { stack_->Pop(); });
        page_.UseDefaultPrompts(true);
    }

  private:
    debug::DebugAccess api_;
    ui::ScreenStack *stack_ = nullptr;
};

std::unique_ptr<ui::Screen> MakeMenu(app::Services &services) {
    return std::make_unique<DebugMenuScreen>(services);
}
std::unique_ptr<ui::Screen> MakeOverlays(app::Services &services) {
    return std::make_unique<DebugOverlaysScreen>(services);
}
const app::ScreenRegistrar kRegisterMenu("debug_menu", &MakeMenu);
const app::ScreenRegistrar kRegisterOverlays("debug_overlays", &MakeOverlays);

} // namespace
