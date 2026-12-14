#pragma once

// The overlays of the debug menu (M6 step 6.3, D-146 item 4a, D-153) and the corner marker: the one place that draws debug
// text of the shipped game besides the run's own lines (game/run_overlay.cpp, "HUD lines") and the test views' text
// (debug/render_test.cpp). With debug mode off nothing here is drawn, nothing is measured for it and nothing is logged.
//
// The simulation thread fills a DebugHud every loop pass (it travels in the host's HudState through the triple buffer, D-116);
// the render thread adds the numbers only it has (DebugRenderNumbers) and calls DrawDebugOverlay inside the overlay hook. The
// blocks stack upwards from the bottom left of the screen, so they never meet the lines at the top left; the marker sits in the
// bottom right corner.
//
//   stats     fps, frame ms (average and worst of the last second), tick ms (the simulation's), draws, triangles, floors
//   counters  LinePick / EntityVisible calls per second and what they cost, collision updates and hits, the audio engine
//   input     the sticks (raw bytes and after the dead zone) and the buttons held
//   perf      CDRAM and RAM free (kernel and vitaGL pools), the D-108 profile, MSAA and vsync; GPU time is not available
//             (vitaGL and the SDK expose no timer for it, so the line says so)

#include "debug/debug_state.h"
#include "engine/render/font.h"
#include "game/run_hud.h"
#include "platform/clock_profile.h"
#include "platform/memory_info.h"

#include <cstddef>
#include <cstdint>

namespace debug {

// Simulation thread -> render thread.
struct DebugHud {
    bool enabled = false;
    DebugOverlays overlays;
    bool testMode = false; // the render test scene is up (it has a line of its own at the bottom)
    bool noclip = false;
    char note[48] = {}; // a short note for about two seconds (the anisotropy toggle, D-172); empty: none
    // the pad of the last tick
    std::uint32_t held = 0; // HeldMask: the ten buttons of TestInput plus L and R (debug_combo.h)
    std::uint8_t rawLX = 128, rawLY = 128, rawRX = 128, rawRY = 128;
    float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
    // the simulation over its last second: ticks per second, the time of one Run::Tick or test tick
    std::uint32_t ticksPerSecond = 0, tickUsAvg = 0, tickUsMax = 0;
    // collision picks and audio: per second (differences of two readings 60 ticks apart) and the levels now
    std::uint32_t picksPerSecond = 0, visibilityPerSecond = 0, pickUsPerSecond = 0, updatesPerSecond = 0, hitsPerSecond = 0;
    game::RunCounters counters;
    int updateWorldEveryNth = 1;
};

// Render thread: the numbers of its last whole second, and the memory when the "perf" overlay asked for it.
struct DebugRenderNumbers {
    bool valid = false;
    double fps = 0, frameMsAvg = 0, frameMsMax = 0;
    double draws = 0, triangles = 0, floorsActive = 0, floorsDrawn = 0;
    int msaa = 1, vsyncInterval = 1;
    platform::ClockProfile profile = platform::ClockProfile::Performance;
    bool memoryValid = false;
    std::size_t vglVram = 0, vglRam = 0, vglPhycont = 0;
    platform::FreeMemory kernel;
};

// Render thread, inside the overlay hook (2D state set up by the caller; it calls painter::Begin2d itself). `font` is the HUD
// font (gfx/courier.ttf.f18). `bottomLines`: lines at the bottom that are taken (the test views' hint line).
void DrawDebugOverlay(const render::Font &font, const DebugHud &hud, const DebugRenderNumbers &numbers, int bottomLines);

// The buttons of a HeldMask as words ("L Down Triangle"), for the input overlay and the log.
void HeldText(std::uint32_t held, char *out, std::size_t size);

} // namespace debug
