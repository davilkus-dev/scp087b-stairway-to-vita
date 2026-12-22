#pragma once

// Helpers shared by the screens of the debug menu (M6 step 6.3, D-153). The developer menu stays English: its texts are literals,
// which the toolkit draws as they are (a text that is no string-table key is drawn as it is, engine/ui/page.h), so there is nothing
// to translate and nothing for tools/check_strings.py to check; every character is plain ASCII, which the menu font bakes.

#include "app/screen_registry.h"
#include "debug/debug_state.h"

#include <string>
#include <vector>

namespace debug_menu {

// The wide page of the developer menus: more room for a label and a long value than the player's pages have.
inline void WidePage(ui::Page &page) {
    ui::PageLayout &layout = page.layout();
    layout.left = 60;
    layout.width = 840;
}

// The answer to an action (D-186): no action is refused without a word. Done: the menu closes if `closes`. Refused for
// the place (area, floor): a yes / no question; yes starts the run again in the section that allows the action and
// carries `request` out by itself. Refused otherwise: a notice with the reason. The texts of these two dialogs are the
// only string-table keys of the developer menus (ui.debug.*, both languages).
inline void Answer(debug::Tools &tools, ui::ScreenStack &stack, const game::DebugReply &reply,
                   const game::DebugRequest &request, bool closes) {
    if (reply.Ok()) {
        if (closes) {
            stack.Clear();
        }
        return;
    }
    ui::ConfirmSpec spec;
    spec.text = game::DebugRefusalKey(reply.refusal);
    if (reply.retrySection >= 0 && request.action != game::DebugAction::None) {
        static const char *const kAsk[game::kSectionCount] = {"ui.debug.ask.upper", "ui.debug.ask.lower",
                                                              "ui.debug.ask.second"};
        const int section = reply.retrySection;
        spec.title = reply.retryHere ? "ui.debug.ask.restart" : kAsk[section % game::kSectionCount];
        spec.onYes = [&tools, &stack, section, request]() {
            tools.RestartThen(section, request);
            stack.Clear();
        };
    } else {
        spec.title = "ui.debug.no.title";
        spec.yes = "ui.debug.ok";
        spec.no.clear(); // one button
    }
    ui::PushConfirm(stack, std::move(spec));
}

// A button that does something and closes the whole menu, so that the owner sees the result (the run goes on at once);
// a refusal keeps the menu up and says why. `request`: what to do again after a restart, taken when the button is
// pressed (empty: no other section helps).
inline ui::Item &ActionButton(ui::Page &page, ui::ScreenStack *&stack, debug::Tools &tools, const char *label,
                              std::function<game::DebugReply()> action,
                              std::function<game::DebugRequest()> request = {}) {
    return page.AddButton(label, [&stack, &tools, action, request]() {
        const game::DebugRequest asked = request ? request() : game::DebugRequest{};
        Answer(tools, *stack, action(), asked, true);
    });
}

// Items that work only under a condition (a run that is going, the test scene): the item is grey while `ok` is false and its hint
// line says why; while it works the hint is `normal` (what the item does). The screen calls Refresh() each tick before the page's
// own tick.
class Gates {
  public:
    void Add(ui::Item &item, std::function<bool()> ok, const char *why, const char *normal = "") {
        item.enabledIf = ok;
        item.hint = normal;
        list_.push_back(Gate{&item, std::move(ok), why, normal});
    }
    void Refresh() {
        for (Gate &g : list_) {
            g.item->hint = g.ok() ? g.normal : g.why;
        }
    }

  private:
    struct Gate {
        ui::Item *item;
        std::function<bool()> ok;
        const char *why;
        const char *normal;
    };
    std::vector<Gate> list_; // the items live in the page's deque: their addresses stay
};

} // namespace debug_menu
