#include "engine/ui/screen.h"

#include <algorithm>
#include <cstdio>

namespace ui {

namespace {
constexpr int kMaxPendingPasses = 64; // requests that make requests: a screen that pushes itself forever stops here
constexpr Color kDim{0, 0, 0, 175};
constexpr Color kPanel{26, 26, 30, 245};
constexpr Color kPanelEdge{150, 150, 158, 255};
constexpr int kDialogLeft = 250, kDialogWidth = 460;
constexpr int kPanelMargin = 40, kPanelTop = 150;
} // namespace

// --- Screen

void Screen::Tick(Context &ctx, const UiEvents &events) {
    if (page_.Update(ctx, events)) {
        OnCancel(ctx);
    }
}

void Screen::OnCancel(Context &ctx) {
    ctx.stack.Pop();
}

// --- ScreenStack

bool ScreenStack::Register(const std::string &id, Factory factory) {
    if (Has(id)) {
        return false;
    }
    registry_.push_back({id, std::move(factory)});
    return true;
}

bool ScreenStack::Has(const std::string &id) const {
    return std::any_of(registry_.begin(), registry_.end(), [&](const Registered &r) { return r.id == id; });
}

void ScreenStack::Push(const std::string &id) {
    Op op;
    op.kind = Op::Push;
    op.id = id;
    pending_.push_back(std::move(op));
}

void ScreenStack::Push(std::unique_ptr<Screen> screen, const std::string &id) {
    Op op;
    op.kind = Op::PushScreen;
    op.id = id;
    op.screen = std::move(screen);
    pending_.push_back(std::move(op));
}

void ScreenStack::Pop() {
    Op op;
    op.kind = Op::Pop;
    pending_.push_back(std::move(op));
}

void ScreenStack::Replace(const std::string &id) {
    Pop();
    Push(id);
}

void ScreenStack::Clear() {
    Op op;
    op.kind = Op::Clear;
    pending_.push_back(std::move(op));
}

void ScreenStack::Log(const char *what, const std::string &id) const {
    if (logger_) {
        char line[160];
        std::snprintf(line, sizeof line, "UI: %s %s (depth %d)", what, id.c_str(), Depth());
        logger_(line);
    }
}

bool ScreenStack::Create(const std::string &id, std::unique_ptr<Screen> screen, Context &ctx) {
    if (!screen) {
        for (const Registered &r : registry_) {
            if (r.id == id) {
                screen = r.factory();
                break;
            }
        }
    }
    if (!screen) {
        Log("FAIL no screen with the id", id);
        return false;
    }
    Entry entry;
    entry.id = id;
    entry.screen = std::move(screen);
    entries_.push_back(std::move(entry));
    Log("push", id);
    entries_.back().screen->OnPush(ctx);
    return true;
}

bool ScreenStack::ApplyPending(Context &ctx) {
    bool changed = false;
    for (int pass = 0; !pending_.empty() && pass < kMaxPendingPasses; ++pass) {
        std::vector<Op> ops;
        ops.swap(pending_); // requests made while these run are applied in the next pass, in order
        for (Op &op : ops) {
            switch (op.kind) {
            case Op::Push:
                changed |= Create(op.id, nullptr, ctx);
                break;
            case Op::PushScreen:
                changed |= Create(op.id, std::move(op.screen), ctx);
                break;
            case Op::Pop:
                if (!entries_.empty()) {
                    const std::string id = entries_.back().id;
                    entries_.pop_back();
                    Log("pop", id);
                    changed = true;
                    if (!entries_.empty()) {
                        entries_.back().screen->OnResume(ctx);
                    }
                }
                break;
            case Op::Clear:
                if (!entries_.empty()) {
                    entries_.clear();
                    Log("clear", "(all)");
                    changed = true;
                }
                break;
            }
        }
    }
    if (!pending_.empty()) {
        pending_.clear();
        Log("FAIL too many requests in one tick, the rest dropped", "(stack)");
    }
    if (changed) {
        suppressNext_ = true; // the next tick starts with the held directions silenced, wherever the change was made
        if (!entries_.empty()) {
            entries_.back().screen->page().ResetTouch(); // a finger that is still down must not act on the new top
                                                         // screen
        }
    }
    return changed;
}

void ScreenStack::Tick(Context &ctx, const UiInput &input) {
    ApplyPending(ctx);
    if (entries_.empty()) {
        repeater_.Suppress(input.held);
        return;
    }
    if (suppressNext_) {
        suppressNext_ = false;
        repeater_.Suppress(input.held);
    }
    UiEvents events;
    events.steps = repeater_.Step(input.held);
    events.confirm = input.confirm;
    events.cancel = input.cancel;
    events.start = input.start;
    events.touch = input.touch;
    entries_.back().screen->Tick(ctx, events);
    if (ApplyPending(ctx)) {
        repeater_.Suppress(input.held);
        suppressNext_ = false;
    }
}

void ScreenStack::Draw(DrawList &out, Context &ctx) {
    if (entries_.empty()) {
        return;
    }
    std::size_t base = 0;
    for (std::size_t i = entries_.size(); i-- > 0;) {
        if (entries_[i].screen->Opaque()) {
            base = i;
            break;
        }
    }
    for (std::size_t i = base; i < entries_.size(); ++i) {
        entries_[i].screen->Draw(out, ctx);
    }
}

// --- ConfirmScreen

void ConfirmScreen::OnPush(Context &ctx) {
    stack_ = &ctx.stack;
    PageLayout &layout = page_.layout();
    layout.left = kDialogLeft;
    layout.width = kDialogWidth;
    layout.titleY = kPanelTop + 24;
    layout.listTop = 0;
    layout.listBottom = kScreenHeight;
    page_.SetTitle(spec_.title);
    page_.SetSubtitle(spec_.text);
    page_.AddButton(spec_.yes, [this]() {
        const auto action = spec_.onYes;
        stack_->Pop();
        if (action) {
            action();
        }
    });
    if (!spec_.no.empty()) {
        page_.AddButton(spec_.no, [this]() {
            const auto action = spec_.onNo;
            stack_->Pop();
            if (action) {
                action();
            }
        });
    }
    page_.SetFocus(spec_.focusYes || spec_.no.empty() ? 0 : 1);
    page_.UseDefaultPrompts(true);
    page_.Update(ctx, UiEvents{}); // the layout, so that the first frame already has the panel (ContentBottom)
}

void ConfirmScreen::OnCancel(Context &) {
    const auto action = spec_.onNo;
    stack_->Pop();
    if (action) {
        action();
    }
}

void ConfirmScreen::Draw(DrawList &out, Context &ctx) {
    out.Fill(0, 0, kScreenWidth, kScreenHeight, kDim);
    const int bottom = page_.ContentBottom();
    if (bottom > 0) {
        const int left = kDialogLeft - kPanelMargin, width = kDialogWidth + 2 * kPanelMargin;
        const int height = bottom + kPanelMargin / 2 - kPanelTop;
        out.Fill(left - 2, kPanelTop - 2, width + 4, height + 4, kPanelEdge);
        out.Fill(left, kPanelTop, width, height, kPanel);
    }
    page_.Draw(out, ctx);
}

void PushConfirm(ScreenStack &stack, ConfirmSpec spec) {
    stack.Push(std::make_unique<ConfirmScreen>(std::move(spec)), "confirm");
}

} // namespace ui
