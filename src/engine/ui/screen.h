#pragma once

// Screens and the screen stack of the menu toolkit (M6 step 6.1, D-150; docs/ARCHITECTURE.md "How to add a screen").
//
// A SCREEN is one menu page with its own logic: a Page (page.h) plus whatever the screen does around it. The SCREEN
// STACK holds the screens that are open (the main menu at the bottom, Settings on top of it, a confirmation dialog on
// top of that), gives the top one the input of each tick (with the repeat of a held direction, input.h) and builds the
// picture of the whole stack into a DrawList. Screens are made by id, from factories that the app registers
// (src/app/screen_registry.h has the self-registration that lets every later step add its screens in its own file).
//
// Push, Pop, Replace and Clear are REQUESTS: a screen's callbacks run inside its own Tick, so the stack applies the
// requests when that Tick has returned (a screen is never destroyed while it runs). A press that changes the stack is
// not seen again by the new top screen: its confirm / cancel edge is gone, and the directions that are held stay silent
// until they are let go.
//
// Plain C++17: no GL, no Vita headers.

#include "engine/ui/page.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ui {

class Screen {
  public:
    virtual ~Screen() = default;
    Screen() = default;
    Screen(const Screen &) = delete;
    Screen &operator=(const Screen &) = delete;

    // The screen was pushed: build the page here (items, title, prompts). Not called again when a screen above it is
    // popped; that is OnResume.
    virtual void OnPush(Context &) {}
    virtual void OnResume(Context &) {}
    // Once per tick, when this screen is the top one. The default hands the events to the page and goes back (OnCancel)
    // when the page asks to. A screen that needs more (a timer, a value that changes by itself) overrides it and still
    // calls Screen::Tick for the page.
    virtual void Tick(Context &ctx, const UiEvents &events);
    // The picture. The default draws the page.
    virtual void Draw(DrawList &out, Context &ctx) { page_.Draw(out, ctx); }
    // The cancel button (or a tap on the Back prompt). The default goes back one screen; the main menu overrides it
    // to do nothing, a dialog treats it as "No".
    virtual void OnCancel(Context &ctx);
    // False for a dialog or an overlay: the screen below it is drawn too. The stack draws from the topmost opaque
    // screen up. True: the screen fills the display (the main menu, the settings).
    virtual bool Opaque() const { return true; }

    Page &page() { return page_; }

  protected:
    Page page_;
};

class ScreenStack {
  public:
    using Factory = std::function<std::unique_ptr<Screen>()>;
    using Logger = std::function<void(const char *line)>;

    // --- registry: id -> factory. False if the id is taken (the first registration stays).
    bool Register(const std::string &id, Factory factory);
    bool Has(const std::string &id) const;

    // --- requests (applied after the running screen's Tick, or by ApplyPending)
    void Push(const std::string &id);
    void Push(std::unique_ptr<Screen> screen, const std::string &id);
    void Pop();
    void Replace(const std::string &id); // Pop, then Push
    void Clear();                        // pops everything

    // --- state
    bool Empty() const { return entries_.empty(); }
    int Depth() const { return static_cast<int>(entries_.size()); }
    const char *TopId() const { return entries_.empty() ? "" : entries_.back().id.c_str(); }
    Screen *Top() { return entries_.empty() ? nullptr : entries_.back().screen.get(); }
    bool HasPending() const { return !pending_.empty(); }
    void SetLogger(Logger logger) { logger_ = std::move(logger); }

    // --- per tick: the pending requests, then the top screen
    void Tick(Context &ctx, const UiInput &input);
    // The pending requests alone (the app opens its first screen with Push + ApplyPending). True if the stack changed.
    bool ApplyPending(Context &ctx);
    // --- per frame: clears nothing; draws the topmost opaque screen and everything above it.
    void Draw(DrawList &out, Context &ctx);

  private:
    struct Op {
        enum Kind { Push, PushScreen, Pop, Clear } kind;
        std::string id;
        std::unique_ptr<Screen> screen;
    };
    struct Entry {
        std::string id;
        std::unique_ptr<Screen> screen;
    };
    void Log(const char *what, const std::string &id) const;
    bool Create(const std::string &id, std::unique_ptr<Screen> screen, Context &ctx);

    struct Registered {
        std::string id;
        Factory factory;
    };
    std::vector<Registered> registry_;
    std::vector<Entry> entries_;
    std::vector<Op> pending_;
    Repeater repeater_;
    bool suppressNext_ = false; // the stack changed since the last tick: the held directions stay silent (input.h)
    Logger logger_;
};

// A yes / no question over whatever is below it (plan 15.4: "Quit to main menu (confirmation dialog)"). The default
// focus is "No" (the safe one) unless `focusYes`; cancel is "No". `title`, `text`, `yes` and `no` are string-table
// keys. The callbacks run right after the dialog's Pop was requested, so a screen that a callback pushes comes after
// it. An EMPTY `no` makes a notice: one button (`yes`), and cancel does the same as `onNo`.
struct ConfirmSpec {
    std::string title; // a key; a text that is no key is drawn as it is
    std::string text;
    std::string yes = "ui.yes";
    std::string no = "ui.no";
    std::function<void()> onYes;
    std::function<void()> onNo;
    bool focusYes = false;
};

class ConfirmScreen : public Screen {
  public:
    explicit ConfirmScreen(ConfirmSpec spec) : spec_(std::move(spec)) {}
    void OnPush(Context &ctx) override;
    void Draw(DrawList &out, Context &ctx) override;
    void OnCancel(Context &ctx) override;
    bool Opaque() const override { return false; }

  private:
    ConfirmSpec spec_;
    ScreenStack *stack_ = nullptr;
};

// Opens a ConfirmScreen on `stack`.
void PushConfirm(ScreenStack &stack, ConfirmSpec spec);

} // namespace ui
