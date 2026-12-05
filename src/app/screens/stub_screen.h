#pragma once

// A placeholder screen: a title, "This screen is not built yet." and a Back button (M6 step 6.1, D-149). The Credits
// and Manual stubs use it; the step that builds the real screen replaces the stub's file.

#include "app/screen_registry.h"

namespace app {

class StubScreen : public ui::Screen {
  public:
    explicit StubScreen(const char *titleKey) : titleKey_(titleKey) {}

    void OnPush(ui::Context &ctx) override {
        ui::ScreenStack *stack = &ctx.stack;
        page_.SetTitle(titleKey_);
        page_.AddLabel("ui.stub.empty");
        page_.AddButton("ui.back", [stack]() { stack->Pop(); });
        page_.UseDefaultPrompts(true);
    }

  private:
    const char *titleKey_;
};

} // namespace app
