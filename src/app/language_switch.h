#pragma once

// The language switch of the game assets (M6 step 6.6, D-154; plan 14 "unload and reload only when the language changes", plan 16;
// TODO "Engine audio follow-ups: Russian"). The boot loads the pack of the language that is set (en.pak or ru.pak: the pictures that
// differ and the voiced sounds, D-106, D-122). When the player changes the Language setting in the main menu, the menus change at once
// (string tables, menu pictures); the game assets change at the NEXT PLAY, behind the loading screen:
//
//   simulation thread   the app flow's Loading state asks (Request) when the setting differs from what is loaded, then waits a few ticks
//   render thread       RenderStep() (called at the start of every frame by the app layer's poll) does the work: the language textures of the
//                       resource set are replaced in place (ResourceSet::SwitchLanguage) and the language sounds of the sound bank are
//                       replaced in place (Engine::ReloadLanguageSounds). It runs on the render thread because it creates GL textures; the
//                       loading screen holds still for about a second meanwhile, only after a language change.
//
// In place means every pointer and id the game holds (scene textures, the overlay's pictures, SoundIds) stays valid. The pause screen's
// Language row is disabled (D-152), so a run never sees a swap. No fallback (D-015): a swap that fails is logged and the game plays with
// what is in memory.

#include "engine/audio/audio.h"
#include "engine/render/resource_set.h"
#include "platform/log.h"

#include <atomic>

namespace app {

class LanguageSwitch {
  public:
    // Main thread, before the simulation thread ticks the flow. `audio` may be null (SoLoud did not start).
    void Init(render::ResourceSet *resources, audio::Engine *audio, bool loadedRussian, platform::Log *log) {
        resources_ = resources;
        audio_ = audio;
        loadedRussian_ = loadedRussian;
        log_ = log;
    }
    bool LoadedRussian() const { return loadedRussian_.load(std::memory_order_acquire); }

    // Simulation thread: asks the render thread to load the other language. Returns at once.
    void Request(bool russian);
    bool Pending() const { return pending_.load(std::memory_order_acquire); }
    // True after a request has been carried out (successfully or not); cleared by Request.
    bool Finished() const { return finished_.load(std::memory_order_acquire); }
    bool Succeeded() const { return succeeded_.load(std::memory_order_acquire); }

    // Render thread, at the start of a frame: carries out a pending request.
    void RenderStep();

  private:
    render::ResourceSet *resources_ = nullptr;
    audio::Engine *audio_ = nullptr;
    platform::Log *log_ = nullptr;
    std::atomic<bool> loadedRussian_{false};
    std::atomic<bool> target_{false};
    std::atomic<bool> pending_{false}, finished_{false}, succeeded_{false};
};

} // namespace app
