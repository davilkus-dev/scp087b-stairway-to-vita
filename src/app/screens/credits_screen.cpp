// The placeholder Credits screen (M6 step 6.1, D-149): empty, with Back. Step 6.4 builds the real one (credits and
// licences).

#include "app/screens/stub_screen.h"

namespace {

std::unique_ptr<ui::Screen> Make(app::Services &) {
    return std::make_unique<app::StubScreen>("ui.menu.credits");
}
const app::ScreenRegistrar kRegister("credits", &Make);

} // namespace
