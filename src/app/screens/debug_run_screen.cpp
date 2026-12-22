// The run's tools of the debug menu (M6 step 6.3, D-146, D-153): the player (noclip, floor jumps, the kill), the run
// (restart, seed, section) and the enemy spawner. They replace the Select chords of M5 steps 5.1 and 5.2. All of them
// need a run that is going; the pages grey them out and say so in the hint line when it is not.
//
// A button that changes the world closes the menu so that the owner sees what it did (the run goes on at once); the
// floor jumps by one or ten stay in the menu, which shows the floor the player is on, so that several can follow each
// other. What cannot be done is said on screen (D-186, debug_menu::Answer), and where another section would do it the
// menu asks.

#include "app/screens/debug_screen_util.h"

#include <cstdio>

namespace {

constexpr const char *kNeedsRun = "Needs a running game: start a run first (not the test scene).";

class DebugPlayerScreen : public ui::Screen {
  public:
    explicit DebugPlayerScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug::Tools &tools = api_.tools;
        const auto live = [&tools]() { return tools.RunLive(); };
        debug_menu::WidePage(page_);
        page_.SetTitle("PLAYER");
        target_ = static_cast<float>(tools.PlayerFloor());
        gates_.Add(page_.AddToggle(
                       "Noclip (free flight)", [&tools]() { return tools.Noclip(); },
                       [this, &tools](bool on) { debug_menu::Answer(tools, *stack_, tools.SetNoclip(on), {}, false); }),
                   live, kNeedsRun, "Stick/D-pad fly along the view; L fast. No collision or death.");
        gates_.Add(page_.AddSlider("Floor to go to", 0.0f, static_cast<float>(tools.FloorCount()), 1.0f, &target_, "%.0f"),
                   live, kNeedsRun, "Floor numbers grow downwards: 0 is the top.");
        gates_.Add(debug_menu::ActionButton(
                       page_, stack_, tools, "Go to that floor",
                       [this, &tools]() { return tools.JumpToFloor(Target()); },
                       [this]() { return game::DebugRequest{game::DebugAction::JumpToFloor, Target()}; }),
                   live, kNeedsRun);
        Step("Up 10 floors (towards floor 0)", -10);
        Step("Up 1 floor", -1);
        Step("Down 1 floor", 1);
        Step("Down 10 floors (deeper)", 10);
        gates_.Add(debug_menu::ActionButton(page_, stack_, tools, "Kill the player",
                                            [&tools]() { return tools.KillPlayer(); }),
                   live, kNeedsRun, "The fall death's line: the camera falls, YOU DIED, restart.");
        page_.AddButton("Back", [this]() { stack_->Pop(); });
        page_.UseDefaultPrompts(true);
    }

    void Tick(ui::Context &ctx, const ui::UiEvents &events) override {
        char subtitle[96];
        std::snprintf(subtitle, sizeof subtitle, "Player floor now: %d", api_.tools.PlayerFloor());
        page_.SetSubtitle(subtitle);
        gates_.Refresh();
        Screen::Tick(ctx, events);
    }

  private:
    // Moves the player by `delta` floors from where it is (floors grow downwards), and stays in the menu.
    void Step(const char *label, int delta) {
        debug::Tools &tools = api_.tools;
        gates_.Add(
            page_.AddButton(label,
                            [this, &tools, delta]() {
                                const int floor = tools.PlayerFloor() + delta;
                                debug_menu::Answer(tools, *stack_, tools.JumpToFloor(floor),
                                                   {game::DebugAction::JumpToFloor, floor}, false);
                                target_ = static_cast<float>(tools.PlayerFloor());
                            }),
            [&tools]() { return tools.RunLive(); }, kNeedsRun);
    }

    int Target() const { return static_cast<int>(target_ + 0.5f); }

    debug::DebugAccess api_;
    ui::ScreenStack *stack_ = nullptr;
    debug_menu::Gates gates_;
    float target_ = 0.0f;
};

class DebugRunScreen : public ui::Screen {
  public:
    explicit DebugRunScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug::Tools &tools = api_.tools;
        debug_menu::WidePage(page_);
        page_.SetTitle("RUN");
        page_.SetSubtitle("Seed and section apply to the next restart and to Play from the main menu.");
        std::vector<std::string> sections;
        for (int i = 0; i < tools.SectionCount(); ++i) {
            sections.push_back(tools.SectionLabel(i));
        }
        page_.AddChoice(
            "Start section", sections, [&tools]() { return tools.Section(); }, [&tools](int i) { tools.SetSection(i); });
        std::vector<std::string> seeds;
        for (int i = 0; i < tools.SeedCount(); ++i) {
            seeds.push_back(tools.SeedName(i));
        }
        page_.AddChoice(
            "Seed", seeds, [&tools]() { return tools.Seed(); }, [&tools](int i) { tools.SetSeed(i); });
        gates_.Add(
            debug_menu::ActionButton(page_, stack_, tools, "Restart the run now",
                                     [&tools]() {
                                         tools.Restart(); // never refused while the run is live (the gate)
                                         return game::DebugReply{};
                                     }),
            [&tools]() { return tools.RunLive(); }, kNeedsRun, "A new map of this section and seed; no intro.");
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

class DebugEnemiesScreen : public ui::Screen {
  public:
    explicit DebugEnemiesScreen(app::Services &services) : api_(services.DebugApi()) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug::Tools &tools = api_.tools;
        const auto live = [&tools]() { return tools.RunLive(); };
        debug_menu::WidePage(page_);
        page_.SetTitle("ENEMIES");
        page_.SetSubtitle("Enemies of the debug spawner kill the player on touch.");
        std::vector<std::string> presets;
        for (int i = 0; i < tools.EnemyPresetCount(); ++i) {
            presets.push_back(tools.EnemyPresetName(i));
        }
        page_.AddChoice(
            "Preset", presets, [&tools]() { return tools.EnemyPreset(); }, [&tools](int i) { tools.SetEnemyPreset(i); });
        gates_.Add(debug_menu::ActionButton(page_, stack_, tools, "Spawn it 2.5 units ahead",
                                            [&tools]() { return tools.SpawnEnemy(); }),
                   live, kNeedsRun, "The last preset removes every enemy instead.");
        gates_.Add(debug_menu::ActionButton(page_, stack_, tools, "Kill the player",
                                            [&tools]() { return tools.KillPlayer(); }),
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

std::unique_ptr<ui::Screen> MakePlayer(app::Services &services) {
    return std::make_unique<DebugPlayerScreen>(services);
}
std::unique_ptr<ui::Screen> MakeRun(app::Services &services) {
    return std::make_unique<DebugRunScreen>(services);
}
std::unique_ptr<ui::Screen> MakeEnemies(app::Services &services) {
    return std::make_unique<DebugEnemiesScreen>(services);
}
const app::ScreenRegistrar kRegisterPlayer("debug_player", &MakePlayer);
const app::ScreenRegistrar kRegisterRun("debug_run", &MakeRun);
const app::ScreenRegistrar kRegisterEnemies("debug_enemies", &MakeEnemies);

} // namespace
