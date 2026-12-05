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

// A button that does something and closes the whole menu, so that the owner sees the result (the run goes on at once).
inline ui::Item &ActionButton(ui::Page &page, ui::ScreenStack *&stack, const char *label, std::function<void()> action) {
    return page.AddButton(label, [&stack, action]() {
        action();
        stack->Clear();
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
