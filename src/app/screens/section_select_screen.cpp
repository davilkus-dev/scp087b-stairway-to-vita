// The section selector (M6 step 6.4, D-151; plan 15.2, D-119): what the launcher's Area and Sector buttons of
// game.bb:96-190 become. Three sections; one that was not reached yet shows as "???" and cannot be started, unless
// Settings > Unlock all sections is on (P-06). The cursor starts on the section of the last run when that one is
// available. Starting one is Services::RequestPlay(section): menu -> loading -> intro (upper sector) -> run. While a run is
// saved (D-197) it asks first: the new run takes the saved one's place (game::Run::StartRun removes it).
//
// What "reached" means is the original's own progress: the transition to the lower sector (game.bb:3646-3647, the
// launcher's `sector$ = "Lower"`) and the end of the first area (game.bb:4040-4041, `area$ = "The Second"`); step 6.2
// keeps both flags in core::Save().Progress() and the run sets them (game/progress.cpp).

#include "app/screen_registry.h"
#include "core/run_save.h"
#include "core/save_data.h"

#include <string>

namespace {

struct Entry {
    game::Section section;
    const char *label;
    const char *hint;
    const char *lockedHint; // nullptr: always available
};

constexpr Entry kEntries[game::kSectionCount] = {
    {game::Section::Upper, "ui.section.upper", "ui.section.upper.hint", nullptr},
    {game::Section::Lower, "ui.section.lower", "ui.section.lower.hint", "ui.section.lower.locked"},
    {game::Section::Second, "ui.section.second", "ui.section.second.hint", "ui.section.second.locked"},
};

bool Available(game::Section section) {
    if (core::Save().Settings().unlockAllSections != 0) {
        return true;
    }
    const core::SaveProgress &progress = core::Save().Progress();
    switch (section) {
    case game::Section::Upper:
        return true;
    case game::Section::Lower:
        return progress.reachedLowerSector != 0;
    case game::Section::Second:
        return progress.reachedSecondArea != 0;
    }
    return false;
}

class SectionSelectScreen : public ui::Screen {
  public:
    explicit SectionSelectScreen(app::Services &services) : services_(services) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        ui::PageLayout &layout = page_.layout();
        layout.left = 180;
        layout.width = 600;
        layout.titleY = 60;
        layout.listTop = 190;
        page_.SetTitle("ui.section.title");
        page_.UseDefaultPrompts(true);
        // the cursor starts on the section of the last run (step 6.2's lastSection), when that one can be started
        const unsigned last = core::Save().Progress().lastSection;
        const bool usable = last < game::kSectionCount && Available(kEntries[last].section);
        Build(ctx, usable ? static_cast<int>(last) : 0);
    }

    // Back from Settings (not reachable from here today) or any change of the progress: build the rows again, keeping
    // the cursor.
    void OnResume(ui::Context &ctx) override { Build(ctx, page_.Focus()); }

  private:
    void Start(game::Section section) {
        if (!core::RunSave().HasRun()) {
            services_.RequestPlay(section);
            return;
        }
        ui::ConfirmSpec spec; // the focus is on No
        spec.title = "ui.newgame.title";
        spec.text = "ui.newgame.text";
        spec.onYes = [this, section]() { services_.RequestPlay(section); };
        ui::PushConfirm(*stack_, std::move(spec));
    }

    void Build(ui::Context &ctx, int focus) {
        page_.Clear();
        for (const Entry &entry : kEntries) {
            const bool available = Available(entry.section);
            const game::Section section = entry.section;
            ui::Item &item = page_.AddButton(available ? entry.label : "ui.section.locked", [this, section]() {
                if (Available(section)) {
                    Start(section);
                }
            });
            item.hint = available || entry.lockedHint == nullptr ? entry.hint : entry.lockedHint;
            item.enabled = available; // a locked row stays focusable, so that its hint can say how to unlock it
        }
        // Endings seen: a single quiet line under the title, only once the player has seen one (plan 15.5: ENDING and
        // ENDING_2). Built here, in the language of the moment: the language cannot change while this page is open.
        const std::uint32_t endings = core::Save().Progress().endingsSeen;
        if (endings != 0) {
            const int count = static_cast<int>((endings & 1u) + ((endings >> 1) & 1u));
            subtitle_ = std::string(ctx.Text("ui.section.endings")) + " " + std::to_string(count) + " / 2";
            page_.SetSubtitle(subtitle_);
        } else {
            page_.SetSubtitle("");
        }
        page_.SetFocus(focus >= 0 && focus < page_.ItemCount() ? focus : 0);
    }

    app::Services &services_;
    ui::ScreenStack *stack_ = nullptr;
    std::string subtitle_;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<SectionSelectScreen>(services);
}
const app::ScreenRegistrar kRegister("section_select", &Make);

} // namespace
