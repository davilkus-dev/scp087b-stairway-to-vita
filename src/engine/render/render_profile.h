#pragma once

// The rendering side of the two D-108 profiles (M3 step 3.4). The clocks are platform::ClockProfile (M1); this table
// says what the renderer does under each. Plain C++, no GL. Accepted in D-108 (2026-12-02):
//   Performance    60 fps  (vsync interval 1)  4x MSAA scene target
//   Battery saver  30 fps  (vsync interval 2)  no MSAA
// The simulation runs at 60 ticks/s in both (D-010).

#include "platform/clock_profile.h"

namespace render {

struct ProfileSettings {
    int msaaSamples;
    int vsyncInterval;
    // HOOK for M4/M5 (plan section 5), NOT used in M3 step 3.4: at 30 fps the original runs UpdateWorld / RenderWorld
    // only on every second tick (game.bb:986-995, 1283: `framelimit` 30), so collisions resolve every second tick. The
    // world update of M4 reads this number; nothing in the render path or the test scene does.
    int updateWorldEveryNthTick;
};

constexpr ProfileSettings SettingsFor(platform::ClockProfile profile) {
    return profile == platform::ClockProfile::BatterySaver ? ProfileSettings{1, 2, 2} : ProfileSettings{4, 1, 1};
}

} // namespace render
