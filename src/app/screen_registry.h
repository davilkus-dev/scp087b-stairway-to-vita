#pragma once

// How a step adds its own screens in its own files (M6 step 6.1, D-150; docs/ARCHITECTURE.md "How to add a screen").
//
// In the screen's .cpp, next to its class:
//
//     namespace {
//     std::unique_ptr<ui::Screen> Make(app::Services &services) { return std::make_unique<MyScreen>(services); }
//     const app::ScreenRegistrar kRegister("my_screen", &Make);
//     }
//
// and list the file in CMakeLists.txt (GAME_SOURCES). That is all: AppFlow::Init registers every screen that was
// registered here with the screen stack, and any screen opens another with `ctx.stack.Push("my_screen")`. Two files
// that register the same id stop the app at boot with a line that names the id (the first one would otherwise win by
// link order); a test (tests/test_ui_screens.py) finds duplicates at build time. The root of the menu is the screen
// with the id kMainMenuScreen: AppFlow opens it whenever the app enters the main menu.

#include "app/services.h"
#include "engine/ui/screen.h"

#include <memory>
#include <vector>

namespace app {

constexpr const char *kMainMenuScreen = "main_menu";

using ScreenFactory = std::unique_ptr<ui::Screen> (*)(Services &services);

struct RegisteredScreen {
    const char *id;
    ScreenFactory factory;
};

// Registers at static initialisation (the list is built on first use, so the order of the translation units does not
// matter).
class ScreenRegistrar {
  public:
    ScreenRegistrar(const char *id, ScreenFactory factory);
};

const std::vector<RegisteredScreen> &RegisteredScreens();

} // namespace app
