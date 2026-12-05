#include "app/screen_registry.h"

namespace app {
namespace {

std::vector<RegisteredScreen> &Registry() {
    static std::vector<RegisteredScreen> registry; // built on first use: safe against the order of static initialisers
    return registry;
}

} // namespace

ScreenRegistrar::ScreenRegistrar(const char *id, ScreenFactory factory) {
    Registry().push_back({id, factory});
}

const std::vector<RegisteredScreen> &RegisteredScreens() {
    return Registry();
}

} // namespace app
