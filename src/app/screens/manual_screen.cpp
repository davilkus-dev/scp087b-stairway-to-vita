// The placeholder Manual screen (M6 step 6.1, D-150): empty, with Back. Step 6.4 opens the system e-manual instead.

#include "app/screens/stub_screen.h"

namespace {

std::unique_ptr<ui::Screen> Make(app::Services &) {
    return std::make_unique<app::StubScreen>("ui.menu.manual");
}
const app::ScreenRegistrar kRegister("manual", &Make);

} // namespace
