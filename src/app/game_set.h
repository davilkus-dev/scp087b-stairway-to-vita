#pragma once

// The game set: everything that needs game.pak and the language pack, loaded at the FIRST PLAY, not at boot (M6 step 6.6, D-154; plan 14
// "fast menu, full preload on Play"; owner, 2026-12-07: "at boot load ONLY the menu set"). The boot loads menu.pak only (the menu fonts, the
// credits card's emblem) and the app flow shows the main menu; when the player presses Play (after choosing a section) the app flow's Loading
// state asks this class, and the RENDER thread (it owns vitaGL) works behind the original's loading screen (scp.jpg, "Creating
// stairwell . . .", a progress bar):
//
//   1. the LOADER (assets/pack_loader.h, M7 step 7.4, D-156; two threads on core 1, D-194): its reader reads every entry of menu.pak
//      (sounds), game.pak and the language pack in file order, in 1 MiB requests, and nothing else: no frame, no upload ever waits for
//      it or it for them; its worker does the CPU work that needs no GL on what was read (3 and the meshes' preparation);
//   2. the render thread makes the GPU objects of the graphics (every texture, mesh and font) from what the loader staged, a few
//      milliseconds at a time (ResourceSet::LoadGame), and presents a frame of the loading screen between the slices, at the display's
//      rate (about 60 a second; the longest gap and every gap over 33 ms are logged);
//   3. the sound entries go to the sound bank on the loader's worker (audio::Engine::AddSound), so the sounds' set-up stays off
//      core 0 and off core 2, which belongs to the audio mixer;
//   4. the host's game part (RenderTest::InitGame: the scene, the run, the overlays) is built.
//
// After that the set STAYS RESIDENT: the next Play only regenerates the map. When the language setting has changed since the set was loaded,
// the next Play replaces the language pictures and sounds IN PLACE (ResourceSet::SwitchLanguage, SoundBank::Reload: every pointer and id
// the game holds stays valid; plan 14's "unload and reload only when the language changes"), through the same loader and frames (D-194).
// The pause screen's Language row is disabled (D-152), so a run never sees a swap. No fallback (D-015): a load that fails is logged and the
// flow goes back to the menu; a swap that fails is logged and the game plays with what is loaded.
//
// Threads: Request, Loaded, Finished: the simulation thread (any thread may read the flags); RenderStep: the render thread, at the start of a
// frame (the app layer's poll); it blocks for the time of the load, which is why the loading screen is drawn from inside it.

#include "debug/render_test.h"
#include "engine/assets/pack_loader.h"
#include "engine/audio/audio.h"
#include "engine/render/resource_set.h"
#include "platform/clock_profile.h"
#include "platform/log.h"
#include "platform/system_settings.h"

#include <atomic>
#include <cstdint>
#include <memory>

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
    // False while the intro's pictures and voices have been left out (game/intro_assets.h).
    bool IntroLoaded() const { return introLoaded_.load(std::memory_order_acquire); }

    // Simulation thread: loads the game set in `russian` if it is not loaded, or replaces its language if it differs. Returns at once.
    void Request(bool russian);
    // Simulation thread, before Request: whether the intro's assets are wanted too (the Skip intro setting is off).
    void SetIntroWanted(bool intro) { introWanted_.store(intro, std::memory_order_release); }
    bool Pending() const { return pending_.load(std::memory_order_acquire); }
    // True after a request has been carried out (successfully or not); cleared by Request.
    bool Finished() const { return finished_.load(std::memory_order_acquire); }
    bool Succeeded() const { return succeeded_.load(std::memory_order_acquire); }

    // Render thread, at the start of a frame: carries out a pending request.
    void RenderStep();

  private:
    bool Load(bool russian);
    bool SwitchLanguage(bool russian);
    bool LoadIntro();
    static void FrameThunk(void *self, float fraction);
    static bool PausedThunk(void *self);
    static const char *SoundThunk(void *self, const assets::LoadJob &job, std::unique_ptr<std::uint8_t[]> blob);
    static const char *ReloadSoundThunk(void *self, const assets::LoadJob &job, std::unique_ptr<std::uint8_t[]> blob);
    void ResetFrameCounters();
    void Frame(float fraction);
    void PresentLoading();

    Dependencies deps_;
    std::atomic<bool> loaded_{false}, loadedRussian_{false};
    std::atomic<bool> target_{false}, introWanted_{true};
    std::atomic<bool> introLoaded_{false};
    std::atomic<bool> pending_{false}, finished_{false}, succeeded_{false};

    // the load in progress (render thread, except where marked)
    float progress_ = 0.0f;
    std::uint64_t lastFrameUs_ = 0, maxGapUs_ = 0;
    unsigned frames_ = 0, gapsOver20_ = 0, gapsOver33_ = 0;
    bool soundsOk_ = false; // the loader's worker writes it while the load runs, the render thread reads it after the loader is joined
    bool phycontProvided_ = false; // D-154 item 14: vitaGL's physically contiguous pool is handed over at the start of the first Play
};

} // namespace app
