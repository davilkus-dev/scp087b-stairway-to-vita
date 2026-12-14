#include "engine/ui/page.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ui {
namespace {

constexpr Color kWhite{255, 255, 255, 255};
constexpr Color kNormal{205, 205, 205, 255};
constexpr Color kDisabled{100, 100, 100, 255};
constexpr Color kHintColor{150, 150, 150, 255};
constexpr Color kBar{56, 56, 64, 255};
constexpr Color kAccent{230, 230, 230, 255};
constexpr Color kTrack{70, 70, 76, 255};
constexpr Color kFill{210, 210, 210, 255};

constexpr int kRowPadding = 20; // the text's inset in a row
constexpr int kTrackWidth = 200, kTrackHeight = 8;
constexpr int kValueReserve = 76;     // room for the number right of a slider's track
constexpr int kTrackTouchMargin = 14; // a finger need not hit the 8 pixel track exactly
constexpr int kArrowZone = 40;        // tap zone of a scroll arrow
constexpr int kPromptGap = 40, kPromptPadX = 12, kPromptPadY = 6;

// A small filled triangle made of rectangles: pointing up or down, `size` pixels wide at its base.
void DrawArrow(DrawList &out, int centreX, int y, bool up, int size, Color color) {
    const int rows = size / 2;
    for (int i = 0; i < rows; ++i) {
        const int width = up ? 2 + i * 2 : 2 + (rows - 1 - i) * 2;
        out.Fill(centreX - width / 2, y + i, width, 1, color);
    }
}

} // namespace

// --- content

void Page::Clear() {
    items_.clear();
    focus_ = -1;
    scroll_ = 0;
    touchItem_ = touchPrompt_ = -1;
    touchArrow_ = 0;
    dragging_ = false;
}

Item &Page::AddLabel(std::string label) {
    Item &item = items_.emplace_back();
    item.kind = ItemKind::Label;
    item.label = std::move(label);
    return item;
}

Item &Page::AddButton(std::string label, std::function<void()> onActivate) {
    Item &item = items_.emplace_back();
    item.kind = ItemKind::Button;
    item.label = std::move(label);
    item.onActivate = std::move(onActivate);
    if (focus_ < 0) {
        focus_ = static_cast<int>(items_.size()) - 1;
    }
    return item;
}

Item &Page::AddToggle(std::string label, std::function<bool()> get, std::function<void(bool)> set) {
    Item &item = items_.emplace_back();
    item.kind = ItemKind::Toggle;
    item.label = std::move(label);
    item.getBool = std::move(get);
    item.setBool = std::move(set);
    if (focus_ < 0) {
        focus_ = static_cast<int>(items_.size()) - 1;
    }
    return item;
}

Item &Page::AddToggle(std::string label, bool *value) {
    return AddToggle(std::move(label), [value]() { return *value; }, [value](bool v) { *value = v; });
}

Item &Page::AddSlider(std::string label, float min, float max, float step, std::function<float()> get,
                      std::function<void(float)> set, const char *format) {
    Item &item = items_.emplace_back();
    item.kind = ItemKind::Slider;
    item.label = std::move(label);
    item.min = min;
    item.max = max;
    item.step = step > 0.0f ? step : 1.0f;
    item.format = format;
    item.getFloat = std::move(get);
    item.setFloat = std::move(set);
    if (focus_ < 0) {
        focus_ = static_cast<int>(items_.size()) - 1;
    }
    return item;
}

Item &Page::AddSlider(std::string label, float min, float max, float step, float *value, const char *format) {
    return AddSlider(
        std::move(label), min, max, step, [value]() { return *value; }, [value](float v) { *value = v; }, format);
}

Item &Page::AddChoice(std::string label, std::vector<std::string> options, std::function<int()> get,
                      std::function<void(int)> set) {
    Item &item = items_.emplace_back();
    item.kind = ItemKind::Choice;
    item.label = std::move(label);
    item.options = std::move(options);
    item.getIndex = std::move(get);
    item.setIndex = std::move(set);
    if (focus_ < 0) {
        focus_ = static_cast<int>(items_.size()) - 1;
    }
    return item;
}

void Page::UseDefaultPrompts(bool withBack) {
    prompts_.clear();
    prompts_.push_back({"ui.prompt.navigate", PromptAction::None});
    prompts_.push_back({"ui.prompt.select", PromptAction::Confirm});
    if (withBack) {
        prompts_.push_back({"ui.prompt.back", PromptAction::Cancel});
    }
}

void Page::SetFocus(int index) {
    if (index >= 0 && index < ItemCount() && items_[static_cast<std::size_t>(index)].Focusable()) {
        focus_ = index;
        EnsureFocusVisible();
    }
}

// --- values

float Page::Snap(const Item &item, float value) const {
    const float steps = std::round((value - item.min) / item.step);
    const float snapped = item.min + steps * item.step;
    return std::min(item.max, std::max(item.min, snapped));
}

void Page::Adjust(Item &item, int direction) {
    if (!item.enabled) {
        return;
    }
    switch (item.kind) {
    case ItemKind::Slider: {
        if (!item.getFloat || !item.setFloat) {
            return;
        }
        const float now = item.getFloat();
        const float next = Snap(item, now + static_cast<float>(direction) * item.step);
        if (next != now) {
            item.setFloat(next);
            const auto changed = item.onChange;
            if (changed) {
                changed();
            }
        }
        break;
    }
    case ItemKind::Toggle: {
        if (!item.getBool || !item.setBool) {
            return;
        }
        const bool want = direction > 0;
        if (item.getBool() != want) {
            item.setBool(want);
            const auto changed = item.onChange;
            if (changed) {
                changed();
            }
        }
        break;
    }
    case ItemKind::Choice: {
        const int count = static_cast<int>(item.options.size());
        if (count == 0 || !item.getIndex || !item.setIndex) {
            return;
        }
        const int next = ((item.getIndex() + direction) % count + count) % count;
        item.setIndex(next);
        const auto changed = item.onChange;
        if (changed) {
            changed();
        }
        break;
    }
    default:
        break;
    }
}

void Page::Activate(Item &item) {
    if (!item.enabled) {
        return;
    }
    switch (item.kind) {
    case ItemKind::Button: {
        const auto action = item.onActivate; // a copy: the action may rebuild this page
        if (action) {
            action();
        }
        break;
    }
    case ItemKind::Toggle: {
        if (item.getBool && item.setBool) {
            item.setBool(!item.getBool());
            const auto changed = item.onChange;
            if (changed) {
                changed();
            }
        }
        break;
    }
    case ItemKind::Choice:
        Adjust(item, +1);
        break;
    default: // a label does nothing, a slider changes with Left / Right or the finger
        break;
    }
}

void Page::SetSliderFromX(Item &item, int index, int x) {
    const Rect track = SliderTrack(index);
    if (track.w <= 0 || !item.enabled || !item.getFloat || !item.setFloat) {
        return;
    }
    const float t = std::min(1.0f, std::max(0.0f, static_cast<float>(x - track.x) / static_cast<float>(track.w)));
    const float value = Snap(item, item.min + t * (item.max - item.min));
    if (value != item.getFloat()) {
        item.setFloat(value);
        const auto changed = item.onChange;
        if (changed) {
            changed();
        }
    }
}

// --- focus and scrolling

void Page::EnsureFocusVisible() {
    if (focus_ < 0) {
        scroll_ = 0;
        return;
    }
    if (focus_ < scroll_) {
        scroll_ = focus_;
    } else if (focus_ >= scroll_ + visible_) {
        scroll_ = focus_ - visible_ + 1;
    }
    scroll_ = std::max(0, std::min(scroll_, std::max(0, ItemCount() - visible_)));
}

// After the list was scrolled by hand: if the focus left the visible rows, move it to the nearest focusable row in view
// (never onto a label).
void Page::KeepFocusInView() {
    if (focus_ < 0 || (focus_ >= scroll_ && focus_ < scroll_ + visible_)) {
        return;
    }
    const int first = scroll_, last = std::min(ItemCount(), scroll_ + visible_) - 1;
    const bool above = focus_ < scroll_;
    for (int i = above ? first : last; above ? i <= last : i >= first; i += above ? 1 : -1) {
        if (items_[static_cast<std::size_t>(i)].Focusable()) {
            focus_ = i;
            return;
        }
    }
}

void Page::MoveFocus(int direction) {
    const int count = ItemCount();
    if (count == 0) {
        return;
    }
    int i = focus_ < 0 ? (direction > 0 ? -1 : 0) : focus_;
    for (int k = 0; k < count; ++k) {
        i = (i + direction + count) % count;
        if (items_[static_cast<std::size_t>(i)].Focusable()) {
            focus_ = i;
            break;
        }
    }
    EnsureFocusVisible();
}

// --- layout

Rect Page::RowRect(int index) const {
    if (index < scroll_ || index >= scroll_ + visible_ || index >= ItemCount()) {
        return {};
    }
    return {layout_.left, listTop_ + (index - scroll_) * layout_.rowPitch, layout_.width, layout_.rowHeight};
}

Rect Page::SliderTrack(int index) const {
    const Rect row = RowRect(index);
    if (row.w == 0) {
        return {};
    }
    const int x = row.x + row.w - kRowPadding - kValueReserve - 12 - kTrackWidth;
    return {x, row.y + (row.h - kTrackHeight) / 2, kTrackWidth, kTrackHeight};
}

Rect Page::PromptRect(int index) const {
    if (index < 0 || index >= static_cast<int>(promptRects_.size())) {
        return {};
    }
    return promptRects_[static_cast<std::size_t>(index)];
}

void Page::Layout(const Context &ctx) {
    const FontSet &fonts = ctx.fonts;
    const int largeHeight = fonts.Height(FontId::Large);
    const int smallHeight = fonts.Height(FontId::Small);
    int y = layout_.titleY;
    if (!title_.empty()) {
        y += largeHeight + 10;
    }
    wrapped_ = WrappedText{};
    if (!subtitle_.empty()) {
        Wrap(fonts, FontId::Small, ctx.Text(subtitle_.c_str()), layout_.width, wrapped_);
        subtitleY_ = y;
        y += wrapped_.count * (smallHeight + 4) + 8;
    }
    listTop_ = std::max(layout_.listTop, y);
    visible_ = std::max(1, (layout_.listBottom - listTop_) / layout_.rowPitch);
    const int count = ItemCount();
    scroll_ = std::max(0, std::min(scroll_, std::max(0, count - visible_)));
    contentBottom_ = listTop_ + std::min(count - scroll_, visible_) * layout_.rowPitch;

    // the prompt row, centred
    promptRects_.clear();
    promptX_.clear();
    int total = 0;
    for (const Prompt &p : prompts_) {
        total += fonts.Width(FontId::Small, ctx.Text(p.text.c_str()));
    }
    total += prompts_.empty() ? 0 : kPromptGap * (static_cast<int>(prompts_.size()) - 1);
    int x = (kScreenWidth - total) / 2;
    for (const Prompt &p : prompts_) {
        const int width = fonts.Width(FontId::Small, ctx.Text(p.text.c_str()));
        promptX_.push_back(x);
        promptRects_.push_back(
            {x - kPromptPadX, layout_.promptY - kPromptPadY, width + 2 * kPromptPadX, smallHeight + 2 * kPromptPadY});
        x += width + kPromptGap;
    }
}

// --- hit tests

int Page::HitItem(int x, int y) const {
    for (int i = scroll_; i < std::min(ItemCount(), scroll_ + visible_); ++i) {
        if (RowRect(i).Contains(x, y)) {
            return i;
        }
    }
    return -1;
}

int Page::HitPrompt(int x, int y) const {
    for (std::size_t i = 0; i < promptRects_.size(); ++i) {
        if (promptRects_[i].Contains(x, y)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int Page::HitArrow(int x, int y) const {
    const int right = layout_.left + layout_.width;
    if (scroll_ > 0 && Rect{right, listTop_, kArrowZone, kArrowZone}.Contains(x, y)) {
        return -1;
    }
    if (scroll_ + visible_ < ItemCount() &&
        Rect{right, listTop_ + visible_ * layout_.rowPitch - kArrowZone, kArrowZone, kArrowZone}.Contains(x, y)) {
        return +1;
    }
    return 0;
}

// --- one tick

bool Page::Update(const Context &ctx, const UiEvents &ev) {
    for (Item &item : items_) {
        if (item.enabledIf) {
            item.enabled = item.enabledIf();
        }
    }
    if (!ctx.fonts.Ready()) {
        return ev.cancel;
    }
    Layout(ctx);
    if (focus_ < 0 || focus_ >= ItemCount() || !items_[static_cast<std::size_t>(focus_)].Focusable()) {
        focus_ = -1;
        MoveFocus(+1);
    }
    EnsureFocusVisible();
    bool cancel = ev.cancel;
    bool acted = false; // an item was activated this tick: the cancel button is ignored (see page.h)

    // buttons: left / right change the focused value, up / down move the focus, confirm activates
    if (focus_ >= 0) {
        Item &focused = items_[static_cast<std::size_t>(focus_)];
        if ((ev.steps & kLeft) != 0) {
            Adjust(focused, -1);
        }
        if ((ev.steps & kRight) != 0) {
            Adjust(focused, +1);
        }
    }
    if ((ev.steps & kUp) != 0) {
        MoveFocus(-1);
    }
    if ((ev.steps & kDown) != 0) {
        MoveFocus(+1);
    }
    if (ev.confirm && onConfirm_) {
        const auto confirm = onConfirm_; // a copy: it may pop the screen that owns this page
        confirm();
        return false;
    }
    if (ev.confirm && focus_ >= 0) {
        Activate(items_[static_cast<std::size_t>(focus_)]);
        return false; // the action may have rebuilt the page or popped the screen: one action per tick
    }

    // touch (D-113): optional; the same actions as the buttons
    const Touch &touch = ev.touch;
    if (touch.pressed) {
        touchItem_ = HitItem(touch.x, touch.y);
        touchPrompt_ = HitPrompt(touch.x, touch.y);
        touchArrow_ = HitArrow(touch.x, touch.y);
        dragging_ = false;
        if (touchItem_ >= 0 && items_[static_cast<std::size_t>(touchItem_)].Focusable()) {
            focus_ = touchItem_;
            Item &hit = items_[static_cast<std::size_t>(touchItem_)];
            const Rect track = SliderTrack(touchItem_);
            if (hit.kind == ItemKind::Slider && hit.enabled && touch.x >= track.x - kTrackTouchMargin &&
                touch.x < track.x + track.w + kTrackTouchMargin) {
                dragging_ = true;
            }
        } else {
            touchItem_ = -1;
        }
    }
    if (dragging_ && touch.down && touchItem_ >= 0) {
        SetSliderFromX(items_[static_cast<std::size_t>(touchItem_)], touchItem_, touch.x);
    }
    if (touch.released) {
        const bool sameItem = touchItem_ >= 0 && HitItem(touch.x, touch.y) == touchItem_;
        const int item = touchItem_, prompt = touchPrompt_, arrow = touchArrow_;
        const bool wasDragging = dragging_;
        ResetTouch(); // before the action: it may change the screen
        if (item >= 0 && sameItem && !wasDragging) {
            Activate(items_[static_cast<std::size_t>(item)]);
            acted = true;
        } else if (prompt >= 0 && HitPrompt(touch.x, touch.y) == prompt) {
            const PromptAction action = prompts_[static_cast<std::size_t>(prompt)].action;
            if (action == PromptAction::Cancel) {
                cancel = true;
            } else if (action == PromptAction::Confirm && onConfirm_) {
                const auto confirm = onConfirm_;
                confirm();
                acted = true;
            } else if (action == PromptAction::Confirm && focus_ >= 0) {
                Activate(items_[static_cast<std::size_t>(focus_)]);
                acted = true;
            }
        } else if (arrow != 0 && HitArrow(touch.x, touch.y) == arrow) {
            scroll_ = std::max(0, std::min(scroll_ + arrow, std::max(0, ItemCount() - visible_)));
            KeepFocusInView();
        }
    }
    return cancel && !acted;
}

// --- one frame

void Page::DrawRow(DrawList &out, const Context &ctx, int index, const Rect &row, bool focused) const {
    const Item &item = items_[static_cast<std::size_t>(index)];
    const FontSet &fonts = ctx.fonts;
    const bool dim = !item.enabled;
    const Color textColor = dim ? kDisabled : (focused ? kWhite : kNormal);
    if (focused) {
        out.Fill(row.x, row.y, row.w, row.h, kBar);
        out.Fill(row.x, row.y, 4, row.h, dim ? kDisabled : kAccent);
    }
    const FontId font = item.kind == ItemKind::Label ? FontId::Small : FontId::Large;
    const char *label = ctx.Text(item.label.c_str());
    const int labelWidth = fonts.Width(font, label);
    const int labelX = layout_.centeredRows ? row.x + (row.w - labelWidth) / 2 : row.x + kRowPadding;
    const int labelY = row.y + (row.h - fonts.Height(font)) / 2;
    out.Text(font, labelX, labelY, label, item.kind == ItemKind::Label ? kHintColor : textColor);

    const int right = row.x + row.w - kRowPadding;
    switch (item.kind) {
    case ItemKind::Toggle: {
        const bool on = item.getBool && item.getBool();
        const char *value = ctx.Text(on ? "ui.on" : "ui.off");
        out.Text(FontId::Large, right - fonts.Width(FontId::Large, value),
                 row.y + (row.h - fonts.Height(FontId::Large)) / 2, value,
                 dim ? kDisabled : (on ? kWhite : kHintColor));
        break;
    }
    case ItemKind::Choice: {
        if (item.options.empty() || !item.getIndex) {
            break;
        }
        const int count = static_cast<int>(item.options.size());
        const int selected = std::max(0, std::min(item.getIndex(), count - 1));
        char text[96];
        std::snprintf(text, sizeof text, "< %s >", ctx.Text(item.options[static_cast<std::size_t>(selected)].c_str()));
        out.Text(FontId::Large, right - fonts.Width(FontId::Large, text),
                 row.y + (row.h - fonts.Height(FontId::Large)) / 2, text, textColor);
        break;
    }
    case ItemKind::Slider: {
        const float value = item.getFloat ? item.getFloat() : item.min;
        char text[32];
        std::snprintf(text, sizeof text, item.format, static_cast<double>(value));
        out.Text(FontId::Small, right - fonts.Width(FontId::Small, text),
                 row.y + (row.h - fonts.Height(FontId::Small)) / 2, text, textColor);
        const Rect track = SliderTrack(index);
        const float span = item.max - item.min;
        const float t = span > 0.0f ? std::min(1.0f, std::max(0.0f, (value - item.min) / span)) : 0.0f;
        out.Fill(track.x, track.y, track.w, track.h, kTrack);
        out.Fill(track.x, track.y, static_cast<int>(static_cast<float>(track.w) * t), track.h, dim ? kDisabled : kFill);
        break;
    }
    default:
        break;
    }
}

void Page::Draw(DrawList &out, const Context &ctx) {
    const FontSet &fonts = ctx.fonts;
    if (!fonts.Ready()) {
        return;
    }
    Layout(ctx);
    if (!title_.empty()) {
        const char *title = ctx.Text(title_.c_str());
        out.Text(FontId::Large, (kScreenWidth - fonts.Width(FontId::Large, title)) / 2, layout_.titleY, title, kWhite);
    }
    for (int i = 0; i < wrapped_.count; ++i) {
        const char *line = wrapped_.line[i];
        out.Text(FontId::Small, (kScreenWidth - fonts.Width(FontId::Small, line)) / 2,
                 subtitleY_ + i * (fonts.Height(FontId::Small) + 4), line, kHintColor);
    }
    const int count = ItemCount();
    for (int i = scroll_; i < std::min(count, scroll_ + visible_); ++i) {
        DrawRow(out, ctx, i, RowRect(i), i == focus_);
    }
    const int arrowX = layout_.left + layout_.width + kArrowZone / 2;
    if (scroll_ > 0) {
        DrawArrow(out, arrowX, listTop_ + 8, true, 16, kAccent);
    }
    if (scroll_ + visible_ < count) {
        DrawArrow(out, arrowX, listTop_ + visible_ * layout_.rowPitch - 24, false, 16, kAccent);
    }
    if (focus_ >= 0 && !items_[static_cast<std::size_t>(focus_)].hint.empty()) {
        const char *hint = ctx.Text(items_[static_cast<std::size_t>(focus_)].hint.c_str());
        out.Text(FontId::Small, (kScreenWidth - fonts.Width(FontId::Small, hint)) / 2, layout_.hintY, hint, kHintColor);
    }
    for (std::size_t i = 0; i < prompts_.size(); ++i) {
        out.Text(FontId::Small, promptX_[i], layout_.promptY, ctx.Text(prompts_[i].text.c_str()), kNormal);
    }
}

} // namespace ui
