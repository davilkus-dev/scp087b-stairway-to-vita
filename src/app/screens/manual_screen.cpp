// The Manual screen (M6 step 6.4, D-151; plan 15.1, D-112). The manual of the game is the system e-manual that the
// LiveArea opens (sce_sys/manual, built by tools/make_manual.py). No documented call opens it from inside an app: the
// headers and samples of the repository (reference/vita/vita-headers, reference/vita/samples) have none, and
// sceAppMgrLaunchAppByUri is documented only for launching apps by their Title ID. So, with no guessing, this screen
// tells the player where it is. Nothing is called; see D-151 item 5.

#include "app/screen_registry.h"

namespace {

class ManualScreen : public ui::Screen {
  public:
    explicit ManualScreen(app::Services &) {}

    void OnPush(ui::Context &ctx) override {
        ui::ScreenStack *stack = &ctx.stack;
        ui::PageLayout &layout = page_.layout();
        layout.left = 100; // the paragraph wraps at the width of the column
        layout.width = 760;
        page_.SetTitle("ui.menu.manual");
        page_.SetSubtitle("ui.manual.text");
        page_.AddButton("ui.back", [stack]() { stack->Pop(); });
        page_.UseDefaultPrompts(true);
    }
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<ManualScreen>(services);
}
const app::ScreenRegistrar kRegister("manual", &Make);

} // namespace
