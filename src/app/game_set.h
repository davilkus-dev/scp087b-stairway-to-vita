#pragma once

// The game set: everything that needs game.pak and the language pack, loaded at the FIRST PLAY, not at boot (M6 step 6.6, D-154; plan 14
// "fast menu, full preload on Play"; owner, 2026-12-07: "at boot load ONLY the menu set"). The boot loads menu.pak only (the menu fonts, the
// credits card's emblem) and the app flow shows the main menu; when the player presses Play (after choosing a section) the app flow's Loading
// state asks this class, and the RENDER thread (it owns vitaGL) does the work behind the original's loading screen (scp.jpg, "Creating
// stairwell . . .", a progress bar):
//
//   1. the sounds (menu, game and the language pack) load on a worker thread on core 2, beside
//   2. the graphics (game.pak and the language pack: every texture, mesh with its collider, and font) on the render thread, frames of the
//      loading screen coming from the read pump (platform::SetReadPump) as at boot;
//   3. the host's game part (RenderTest::InitGame: the scene, the run, the overlays) is built.
//
// After that the set STAYS RESIDENT: the next Play only regenerates the map. When the language setting has changed since the set was loaded,
// the next Play replaces the language pictures and sounds IN PLACE (ResourceSet::SwitchLanguage, SoundBank::ReloadPack: every pointer and id
// the game holds stays valid; plan 14's "unload and reload only when the language changes"). The pause screen's Language row is disabled
// (D-152), so a run never sees a swap. No fallback (D-015): a load that fails is logged and the flow goes back to the menu; a swap that fails
// is logged and the game plays with what is loaded.
//
// Threads: Request, Loaded, Finished: the simulation thread (any thread may read the flags); RenderStep: the render thread, at the start of a
// frame (the app layer's poll); it blocks for the time of the load, which is why the loading screen is drawn from inside it.

#include "debug/render_test.h"
#include "engine/audio/audio.h"
#include "engine/render/resource_set.h"
#include "platform/clock_profile.h"
#include "platform/log.h"
#include "platform/system_settings.h"
#include "platform/thread.h"

#include <atomic>
#include <cstdint>

namespace app {

class GameSet {
  public:
    struct Dependencies {
        render::ResourceSet *resources = nullptr; // the GAME set: empty until the first Play
        audio::Engine *audio = nullptr;           // null: SoLoud did not start
        debug::RenderTest *host = nullptr;
        platform::Log *log = nullptr;
        platform::EnterButton enter = platform::EnterButton::Cross;
        platform::ClockProfile profile = platform::ClockProfile::Performance;
        bool (*appPaused)(void *user) = nullptr; // the system has the app paused: the loading screen waits
        void *user = nullptr;
    };

    // Main thread, before the simulation thread ticks the flow.
    void Init(const Dependencies &deps) { deps_ = deps; }

    bool Loaded() const { return loaded_.load(std::memory_order_acquire); }
    bool LoadedRussian() const { return loadedRussian_.load(std::memory_order_acquire); }

    // Simulation thread: loads the game set in `russian` if it is not loaded, or replaces its language if it differs. Returns at once.
    void Request(bool russian);
    bool Pending() const { return pending_.load(std::memory_order_acquire); }
    // True after a request has been carried out (successfully or not); cleared by Request.
    bool Finished() const { return finished_.load(std::memory_order_acquire); }
    bool Succeeded() const { return succeeded_.load(std::memory_order_acquire); }

    // Render thread, at the start of a frame: carries out a pending request.
    void RenderStep();

  private:
    bool Load(bool russian);
    bool SwitchLanguage(bool russian);
    static void PumpThunk(void *self);
    static void GraphicsHook(void *self, float fraction);
    static void SoundHook(void *self, float fraction);
    static void SoundMain(void *self);
    void Pump();
    void PresentLoading();

    Dependencies deps_;
    std::atomic<bool> loaded_{false}, loadedRussian_{false};
    std::atomic<bool> target_{false};
    std::atomic<bool> pending_{false}, finished_{false}, succeeded_{false};

    // the load in progress (render thread, except where marked)
    float graphicsShare_ = 0.5f;
    float graphicsFraction_ = 0.0f;
    std::atomic<float> soundFraction_{0.0f}; // the sound worker
    float progress_ = 0.0f;
    std::uint64_t lastFrameUs_ = 0, maxGapUs_ = 0;
    unsigned frames_ = 0;
    platform::Thread soundThread_;
    std::atomic<bool> soundsDone_{false};
    bool soundsOk_ = false;
    bool russianLoading_ = false;
    bool phycontProvided_ = false;
};

} // namespace app
