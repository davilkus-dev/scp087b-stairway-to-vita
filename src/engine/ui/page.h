#pragma once

// One page of a menu: a title, a list of items and the button-prompt row (M6 step 6.1, D-150; plan 20 "all prompts show
// Vita button icons"). Every later screen (the debug menu, the main menu, the settings, the pause menu, the language
// page) is a Page with its items filled in, plus whatever logic it wants around them (screen.h).
//
// ITEMS (ItemKind): a Label (text only, not focusable), a Button (does something when confirmed or tapped), a Toggle
// (on / off), a Slider (a number between min and max in steps) and a Choice (one of several options). Labels and
// options are string-table keys (strings/en.txt and ru.txt, so a language change shows at once); a text that is not a
// key is drawn as it is, which the developer pages use. A value is never stored by the page: a toggle, slider or choice
// is given a GETTER and a SETTER, so the single copy of a setting stays where it lives (step 6.2's settings, the game's
// own variable) and every widget reads it again each tick. `enabledIf` (evaluated every tick) greys an item out: a
// disabled item stays focusable, so its `hint` line can say why, but does nothing when confirmed, adjusted or tapped.
//
// INPUT (UiEvents, input.h): Up / Down move the focus (wrapping, over focusable items only), Left / Right change the
// focused slider, choice or toggle, confirm activates the focused item, cancel asks the page to go back. Touch (D-113,
// D-148 item 4; optional, never the only way): a tap on an item focuses it and activates it when the finger comes up on
// the same item; a finger on a slider's track sets the value and follows the finger; a tap on a prompt does what the
// button would (a tap on "Back" goes back); the small arrows in the right margin scroll a list that is longer than the
// screen. Nothing here depends on the touch screen existing.
//
// LAYOUT (PageLayout): all of it in 960 x 544 pixels with the two menu fonts; a page whose items do not fit scrolls
// with the focus. The layout is computed from the items and the fonts each tick and each frame; a page allocates
// nothing while it runs once it has been built (std::function callbacks are made when the page is built).

#include "core/string_table.h"
#include "engine/ui/draw_list.h"
#include "engine/ui/font_set.h"
#include "engine/ui/input.h"

#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace ui {

class ScreenStack;

// What a screen may use while it runs. Made fresh by the app every tick and every frame.
struct Context {
    ScreenStack &stack;
    const core::StringTable &strings; // the active language
    const FontSet &fonts;
    // The text of a string-table key; a text that is not a key is shown as it is.
    const char *Text(const char *keyOrText) const {
        const char *text = strings.Get(keyOrText);
        return text != nullptr ? text : keyOrText;
    }
};

enum class ItemKind : std::uint8_t { Label, Button, Toggle, Slider, Choice };

struct Item {
    ItemKind kind = ItemKind::Button;
    std::string label;                // string-table key (or a literal text)
    std::string hint;                 // key of the line under the list while this item is focused; empty: none
    bool enabled = true;              // false: drawn grey, focusable, but inert
    std::function<bool()> enabledIf;  // when set, `enabled` takes its value every tick
    std::function<void()> onActivate; // Button: confirmed or tapped
    std::function<void()> onChange;   // Toggle, Slider, Choice: called after the value was set
    // Toggle
    std::function<bool()> getBool;
    std::function<void(bool)> setBool;
    // Slider
    float min = 0.0f, max = 100.0f, step = 1.0f;
    const char *format = "%.0f"; // printf format of the value text (one float); a literal of the caller
    std::function<float()> getFloat;
    std::function<void(float)> setFloat;
    // Choice
    std::vector<std::string> options; // string-table keys (or literal texts)
    std::function<int()> getIndex;
    std::function<void(int)> setIndex;

    bool Focusable() const { return kind != ItemKind::Label; }
};

enum class PromptAction : std::uint8_t { None, Confirm, Cancel };
struct Prompt {
    std::string text; // string-table key, e.g. "ui.prompt.select" ("{enter} Select")
    PromptAction action = PromptAction::None;
};

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool Contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct PageLayout {
    int left = 120, width = 720; // the column of the rows
    int titleY = 28;             // top of the title (centred on the screen)
    int listTop = 96, listBottom = 452;
    int rowPitch = 38, rowHeight = 34;
    bool centeredRows = false; // true: labels centred in their row (the main menu) instead of at the left
    int hintY = 462;           // top of the hint line (centred)
    int promptY = 502;         // top of the prompt row (centred)
};

class Page {
  public:
    // --- content (build once; Clear() to start again)
    void SetTitle(std::string key) { title_ = std::move(key); }
    void SetSubtitle(std::string key) { subtitle_ = std::move(key); }
    void Clear();
    Item &AddLabel(std::string label);
    Item &AddButton(std::string label, std::function<void()> onActivate);
    Item &AddToggle(std::string label, std::function<bool()> get, std::function<void(bool)> set);
    Item &AddToggle(std::string label, bool *value);
    Item &AddSlider(std::string label, float min, float max, float step, std::function<float()> get,
                    std::function<void(float)> set, const char *format = "%.0f");
    Item &AddSlider(std::string label, float min, float max, float step, float *value, const char *format = "%.0f");
    Item &AddChoice(std::string label, std::vector<std::string> options, std::function<int()> get,
                    std::function<void(int)> set);
    // The prompt row at the bottom. The default is navigate, select and (if `withBack`) back.
    void SetPrompts(std::vector<Prompt> prompts) { prompts_ = std::move(prompts); }
    void UseDefaultPrompts(bool withBack);
    // A page whose confirm button does one thing for the whole page, not for the focused item (the calibration screen: the
    // enter button confirms the slider's value). While set, the enter button and a tap on a prompt whose action is Confirm
    // call it instead of activating the focused item (D-170). The handler may pop the screen: the stack applies that after
    // the tick.
    void SetConfirmHandler(std::function<void()> handler) { onConfirm_ = std::move(handler); }
    PageLayout &layout() { return layout_; }
    const PageLayout &layout() const { return layout_; }

    // --- state
    int ItemCount() const { return static_cast<int>(items_.size()); }
    Item &ItemAt(int index) { return items_[static_cast<std::size_t>(index)]; }
    const Item &ItemAt(int index) const { return items_[static_cast<std::size_t>(index)]; }
    int Focus() const { return focus_; }
    void SetFocus(int index); // ignored for a label or an index out of range
    int Scroll() const { return scroll_; }

    // --- per tick: handles the events. True if the page asks to go back (the cancel button, or a tap on the Back
    // prompt). The cancel button is ignored in a tick in which an item was activated (confirm or a tap): one tick, one
    // action, so that a Back button and the cancel button pressed together do not go back twice.
    bool Update(const Context &ctx, const UiEvents &events);
    // Forgets a finger that went down on an earlier page or before a screen change (the stack calls it whenever the top
    // screen changes), so that a release that comes later activates nothing.
    void ResetTouch() {
        touchItem_ = touchPrompt_ = -1;
        touchArrow_ = 0;
        dragging_ = false;
    }
    // --- per frame (or per tick): the picture.
    void Draw(DrawList &out, const Context &ctx);

    // Where things are after the last Update or Draw (the layout of the current items), for panels and for tests.
    int ContentBottom() const { return contentBottom_; }
    int ListTop() const { return listTop_; }
    int VisibleRows() const { return visible_; }
    Rect RowRect(int index) const; // empty if the row is scrolled out
    Rect SliderTrack(int index) const;
    int PromptCount() const { return static_cast<int>(prompts_.size()); }
    Rect PromptRect(int index) const;

  private:
    void Layout(const Context &ctx);
    void EnsureFocusVisible();
    void KeepFocusInView();
    void MoveFocus(int direction);
    void Adjust(Item &item, int direction);
    void Activate(Item &item);
    void SetSliderFromX(Item &item, int index, int x);
    void DrawRow(DrawList &out, const Context &ctx, int index, const Rect &row, bool focused) const;
    int HitItem(int x, int y) const;
    int HitPrompt(int x, int y) const;
    int HitArrow(int x, int y) const; // -1 up, +1 down, 0 none
    float Snap(const Item &item, float value) const;

    std::function<void()> onConfirm_;
    std::string title_, subtitle_;
    std::deque<Item> items_; // a deque: Add* hands out references that stay valid
    std::vector<Prompt> prompts_;
    PageLayout layout_;
    int focus_ = -1;
    int scroll_ = 0;

    // layout of the current tick
    WrappedText wrapped_;
    int subtitleY_ = 0, listTop_ = 0, visible_ = 1, contentBottom_ = 0;
    std::vector<Rect> promptRects_;
    std::vector<int> promptX_;

    // touch
    int touchItem_ = -1, touchPrompt_ = -1, touchArrow_ = 0;
    bool dragging_ = false;
};

} // namespace ui
