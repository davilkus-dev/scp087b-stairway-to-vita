// The events page of the debug menu (M6 step 6.3, D-146, D-153): the 38 small floor events of step 5.3, the set pieces, the two
// endings, the milestones and the intro of step 5.4. It replaces the Select + L / R chords of those steps. A force puts the
// event on the floor below the player, with the room the original gives it, and takes the player there (game/events/event_debug.h,
// game/debug_events.h); the menu closes so that the event runs.

#include "app/screens/debug_screen_util.h"

namespace {

constexpr const char *kNeedsRun = "Needs a running game: start a run first (not the test scene).";

class DebugEventsScreen : public ui::Screen {
  public:
    explicit DebugEventsScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug::Tools &tools = api_.tools;
        const auto live = [&tools]() { return tools.RunLive(); };
        debug_menu::WidePage(page_);
        page_.SetTitle("EVENTS");
        page_.SetSubtitle("A force puts the event on the floor below the player and goes there.");
        std::vector<std::string> events;
        for (int i = 0; i < tools.EventCount(); ++i) {
            events.push_back(tools.EventName(i));
        }
        page_.AddChoice(
            "Small event", events, [&tools]() { return tools.Event(); }, [&tools](int i) { tools.SetEvent(i); });
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Force that event", [&tools]() { tools.ForceEvent(); }), live,
                   kNeedsRun, "FloorActions, FloorTimer and the room as CreateMap makes them.");
        std::vector<std::string> pieces;
        for (int i = 0; i < tools.SetPieceCount(); ++i) {
            pieces.push_back(tools.SetPieceName(i));
        }
        page_.AddChoice(
            "Set piece", pieces, [&tools]() { return tools.SetPiece(); }, [&tools](int i) { tools.SetSetPiece(i); });
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Force that set piece", [&tools]() { tools.ForceSetPiece(); }), live,
                   kNeedsRun, "Refused (see boot.log) where CreateMap could not put it.");
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Jump to ending 1 (floor 127)", [&tools]() { tools.JumpToEnding(1); }),
                   live, kNeedsRun);
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Jump to ending 2 (floor 163)", [&tools]() { tools.JumpToEnding(2); }),
                   live, kNeedsRun);
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Next milestone of the running event", [&tools]() { tools.AdvanceEvent(); }),
                   live, kNeedsRun, "Steps through an ending's or a set piece's chain.");
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Play the done screen and the intro", [&tools]() { tools.PlayIntro(); }),
                   live, kNeedsRun);
        page_.AddToggle(
            "Pictures in Russian", [&tools]() { return tools.PicturesRussian(); }, [&tools](bool r) { tools.SetPicturesRussian(r); })
            .hint = "The intro's and credits' pictures; the voice stays English.";
        gates_.Add(debug_menu::ActionButton(page_, stack_, "Skip the intro or ending that runs", [&tools]() { tools.SkipSequence(); }),
                   live, kNeedsRun);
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
    return std::make_unique<DebugEventsScreen>(services);
}
const app::ScreenRegistrar kRegister("debug_events", &Make);

} // namespace
