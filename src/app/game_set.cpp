#include "app/game_set.h"

#include "engine/assets/pack.h"
#include "engine/audio/sound_bank.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/loading_screen.h"
#include "engine/render/memory_monitor.h"
#include "game/bump_maps.h"
#include "game/intro_assets.h"
#include "platform/file_reader.h"
#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <cinttypes>

namespace app {
namespace {

// A frame of the loading screen takes a vertical blank (16.7 ms at 60 Hz). M7 step 7.4's goal: no gap between two frames over about 20 ms;
// every gap over 33 ms (two missed frames) is logged, at most this many lines.
constexpr std::uint64_t kGapGoalUs = 20000;
constexpr std::uint64_t kGapLogUs = 33000;
constexpr unsigned kMaxGapLogs = 16;
constexpr float kLoadShare = 0.97f; // the bar's share of the file reads and uploads; the host's own set-up fills the rest

// The pack ids of docs/ASSETS.md: the sound bank's list position of a sound is its pack's (menu 0, game 1, language 2).
constexpr std::uint32_t kMenuSet = 0, kGameSet = 1;

} // namespace

void GameSet::Request(bool russian) {
    finished_.store(false, std::memory_order_release);
    succeeded_.store(false, std::memory_order_release);
    target_.store(russian, std::memory_order_release);
    pending_.store(true, std::memory_order_release);
}

void GameSet::RenderStep() {
    if (!pending_.load(std::memory_order_acquire)) {
        return;
    }
    const bool russian = target_.load(std::memory_order_acquire);
    bool ok = loaded_.load(std::memory_order_acquire) ? SwitchLanguage(russian) : Load(russian);
    // A Play that wants the intro after it was left out (OB-004): after the language, so the right pack is read.
    if (loaded_.load(std::memory_order_acquire) && introWanted_.load(std::memory_order_acquire) &&
        !introLoaded_.load(std::memory_order_acquire)) {
        ok = LoadIntro() && ok;
    }
    succeeded_.store(ok, std::memory_order_release);
    finished_.store(true, std::memory_order_release);
    pending_.store(false, std::memory_order_release);
}

// --- the frames of the loading screen -------------------------------------------------------------------------------------------

void GameSet::PresentLoading() {
    if (loading_screen::Active()) {
        loading_screen::Present(progress_); // scp.jpg, the label and the bar
    } else {
        boot_renderer::PresentProgress(progress_);
    }
}

bool GameSet::PausedThunk(void *self) { // the loader thread
    auto &set = *static_cast<GameSet *>(self);
    return set.deps_.appPaused != nullptr && set.deps_.appPaused(set.deps_.user);
}

void GameSet::FrameThunk(void *self, float fraction) {
    static_cast<GameSet *>(self)->Frame(fraction);
}

// One frame, from the resource set's loop between two slices of uploads. The loop does no waiting of its own, so the gap between two
// frames is the slice plus the frame (the swap waits for the vertical blank): 16.7 ms when the slice fits in what is left of it.
void GameSet::Frame(float fraction) {
    if (deps_.appPaused != nullptr) {
        bool waited = false;
        while (deps_.appPaused(deps_.user)) { // PS button, sleep: nothing is presented, the load waits (the loader waits with it)
            waited = true;
            platform::SleepMicros(10000);
        }
        if (waited) {
            lastFrameUs_ = 0; // the time the app was paused is not a gap between frames
        }
    }
    progress_ = kLoadShare * fraction;
    PresentLoading();
    const std::uint64_t after = platform::MonotonicMicros();
    if (lastFrameUs_ != 0) {
        const std::uint64_t gap = after - lastFrameUs_;
        maxGapUs_ = gap > maxGapUs_ ? gap : maxGapUs_;
        gapsOver20_ += gap > kGapGoalUs ? 1u : 0u;
        if (gap > kGapLogUs) {
            ++gapsOver33_;
            if (gapsOver33_ <= kMaxGapLogs && deps_.log != nullptr) {
                deps_.log->Write("GAMESET: %" PRIu64 " ms between two loading frames (goal: under 20 ms) at %.0f%%\n", gap / 1000,
                                 static_cast<double>(progress_ * 100.0f));
            }
        }
    }
    lastFrameUs_ = after;
    ++frames_;
}

// The loader's worker: one sound entry, in file order. A sound that fails stops the sounds, not the game (the game plays without them, as
// before M7); the first failure is logged by End on the render thread, the loader's threads never write the log.
const char *GameSet::SoundThunk(void *self, const assets::LoadJob &job, std::unique_ptr<std::uint8_t[]> blob) {
    auto &set = *static_cast<GameSet *>(self);
    if (!set.soundsOk_) {
        return nullptr;
    }
    const unsigned packIndex = job.set == kMenuSet ? 0u : (job.set == kGameSet ? 1u : audio::kLanguagePackIndex);
    if (!set.deps_.audio->AddSound(packIndex, *job.pack, job.entry, std::move(blob))) {
        set.soundsOk_ = false;
    }
    return nullptr;
}

// The same for a language switch: one sound entry of the new language's pack replaces the loaded one. A failure stops the load; the
// bank keeps why, for EndLanguageReload.
const char *GameSet::ReloadSoundThunk(void *self, const assets::LoadJob &job, std::unique_ptr<std::uint8_t[]> blob) {
    auto &set = *static_cast<GameSet *>(self);
    if (!set.deps_.audio->ReloadLanguageSound(*job.pack, job.entry, std::move(blob))) {
        return "a language sound was not replaced (see the AUDIO line)";
    }
    return nullptr;
}

void GameSet::ResetFrameCounters() {
    progress_ = 0.0f;
    lastFrameUs_ = 0;
    maxGapUs_ = 0;
    frames_ = 0;
    gapsOver20_ = gapsOver33_ = 0;
}

// --- the first Play: load the game set ------------------------------------------------------------------------------------------

bool GameSet::Load(bool russian) {
    platform::Log &log = *deps_.log;
    const std::uint64_t startUs = platform::MonotonicMicros();
    log.Write("GAMESET: loading the game set (language %s) at %" PRIu64 " ms after the process was created\n", russian ? "ru" : "en",
              platform::ProcessMicros() / 1000);
    log.Flush();
    ResetFrameCounters();

    PresentLoading(); // the loading screen is up at once
    if (!phycontProvided_) {
        // vitaGL's physically contiguous pool (empty since boot_renderer::Init, so that the intro video's decoder could use that memory) is
        // provided HERE, behind the loading screen, where its cost is hidden (the first Vita test: 423 ms for 26 MiB, about 16 ms per MiB,
        // was a stall in the credits card when it was done at the end of the video).
        // M7 step 7.3 (D-157): a few MiB, not all 26. Nothing may live in this pool (it is the last landing place of vitaGL's fallback
        // chain, the spill check reports any use); 26 MiB cost 423 ms to map and clear.
        constexpr std::size_t kPhycontPoolBytes = 4u * 1024 * 1024;
        const platform::FreeMemory free = platform::QueryFreeMemory();
        const std::size_t available = free.valid ? static_cast<std::size_t>(free.phycont & ~static_cast<std::uint32_t>(1024 * 1024 - 1)) : 0;
        const std::size_t bytes = available < kPhycontPoolBytes ? available : kPhycontPoolBytes;
        const std::uint64_t t0 = platform::MonotonicMicros();
        boot_renderer::ProvidePhycontMemory(bytes);
        phycontProvided_ = true;
        log.Write("GAMESET: vitaGL's physically contiguous pool provided: %u MiB in %" PRIu64 " ms\n", static_cast<unsigned>(bytes >> 20),
                  (platform::MonotonicMicros() - t0) / 1000);
        PresentLoading();
    }
    soundsOk_ = deps_.audio != nullptr;
    if (soundsOk_) {
        deps_.audio->BeginSoundLoad();
    }
    render::LoadHooks hooks;
    hooks.frame = &GameSet::FrameThunk;
    hooks.paused = &GameSet::PausedThunk;
    hooks.direct = deps_.audio != nullptr ? &GameSet::SoundThunk : nullptr;
    // game.bb:730 with the option that was meant, `skipintro` (DEVIATION(D-183, OB-004), game/intro_assets.h)
    const bool intro = introWanted_.load(std::memory_order_acquire);
    hooks.skip = intro ? nullptr : &game::IsIntroEntry;
    hooks.user = this;
    const bool graphics = deps_.resources->LoadGame(russian ? render::Language::Russian : render::Language::English, log, hooks);
    log.Write("GAMESET: files read and graphics made at %" PRIu64 " ms (%" PRIu64 " ms since the request): %u loading frames, longest "
              "gap %" PRIu64 " ms, %u gaps over 20 ms, %u over 33 ms\n",
              platform::ProcessMicros() / 1000, (platform::MonotonicMicros() - startUs) / 1000, frames_, maxGapUs_ / 1000, gapsOver20_,
              gapsOver33_);
    if (!graphics) {
        log.Write("GAMESET: FAIL the graphics did not load (RESOURCES lines above)\n");
        log.Flush();
        return false;
    }
    // Post-port batch 2 (D-173, TODO C6; D-172: GXM has no anisotropic filtering): a small negative texture LOD bias on the 3D textures that have
    // a mip chain (the stairwell's geometry, the floor signs and the models), in both D-108 profiles. The floor signs' texture is included
    // (it has a mip chain since batch 1, D-162; the owner's A/B included it). Left alone, by entry name: the vignette sprite and the flat white
    // texture (nothing to sharpen), the five lightmaps of the ending scene (smooth baked light) and the four glimpse sprites (camera-facing
    // billboards: never a grazing footprint). The glyph atlas of the signs (the Pretext font, a font entry, not a texture entry) is not touched
    // either: its chain is bleed-free only to level 3 and a finer level could pull in the neighbouring glyphs.
    {
        static const char *const kNoLodBias[] = {
            "gfx/fog.jpg.t9",
            "gfx/white.jpg.t9",
            "gfx/endingscene_lightmap0.jpg.t57",
            "gfx/endingscene_lightmap1.jpg.t57",
            "gfx/endingscene_lightmap2.jpg.t57",
            "gfx/endingscene_lightmap3.jpg.t57",
            "gfx/endingscene_lightmap4.jpg.t57",
            "gfx/npc/glimpse1.png.t11",
            "gfx/npc/glimpse2.png.t11",
            "gfx/npc/glimpse3.png.t11",
            "gfx/npc/glimpse4.png.t11",
            "gfx/bump.jpg.nm", // the normal maps (D-183): a finer level would only add shimmer to the relief
            "gfx/brickwallbump.jpg.nm",
        };
        deps_.resources->EnableLodBias(log, kNoLodBias, sizeof kNoLodBias / sizeof kNoLodBias[0]);
    }
    for (const game::BumpMap &bump : game::kBumpMaps) { // OB-002 (D-183): the walls' relief
        if (!deps_.resources->SetNormalMap(log, bump.texture, bump.normalMap, bump.scaleV, bump.offsetV, bump.strength,
                                           bump.tone, bump.shearX, bump.shearZ)) {
            log.Flush();
            return false;
        }
    }
    if (deps_.audio != nullptr) {
        for (const char *name : game::kIntroSoundEntries) {
            if (!intro && soundsOk_) { // their ids exist; nothing of them is read until a Play wants the intro
                soundsOk_ = deps_.audio->AddDeferredSound(audio::kLanguagePackIndex, name);
            }
        }
        const assets::LoaderStats &read = deps_.resources->LoaderStats();
        const bool bankOk = deps_.audio->EndSoundLoad(log, read.readMicros[2] + read.readMicros[3]);
        soundsOk_ = soundsOk_ && bankOk;
    }
    log.Write("GAMESET: sounds %s\n", deps_.audio == nullptr ? "not loaded (no audio engine)" : (soundsOk_ ? "ok" : "FAILED, see the AUDIO line"));
    progress_ = kLoadShare;
    PresentLoading();
    const std::uint64_t hostStartUs = platform::MonotonicMicros();
    const bool host = deps_.host->InitGame(*deps_.resources, log, deps_.profile, deps_.enter);
    log.Write("GAMESET: the host's game part %s in %" PRIu64 " ms\n", host ? "initialised" : "FAILED", (platform::MonotonicMicros() - hostStartUs) / 1000);
    if (!host) {
        log.Flush();
        return false;
    }
    loadedRussian_.store(russian, std::memory_order_release);
    introLoaded_.store(intro, std::memory_order_release);
    loaded_.store(true, std::memory_order_release);
    const platform::FreeMemory free = platform::QueryFreeMemory();
    log.Write("GAMESET: game set resident after %" PRIu64 " ms: %u loading frames, longest gap %" PRIu64
              " ms; free memory now: user %u MiB, cdram %u MiB, phycont %u MiB\n",
              (platform::MonotonicMicros() - startUs) / 1000, frames_, maxGapUs_ / 1000, static_cast<unsigned>(free.user >> 20),
              static_cast<unsigned>(free.cdram >> 20), static_cast<unsigned>(free.phycont >> 20));
    log.Flush();
    render::memory_monitor::Point(russian ? "after the game set loads (ru)" : "after the game set loads (en)"); // M7 step 7.3 (D-157)
    return true;
}

// --- a later Play that wants the intro, when the first one left it out ------------------------------------------------------------

bool GameSet::LoadIntro() {
    platform::Log &log = *deps_.log;
    const bool russian = loadedRussian_.load(std::memory_order_acquire);
    PresentLoading(); // the loading screen covers the short read
    bool ok = deps_.resources->LoadSkipped(log);
    if (ok && deps_.audio != nullptr) {
        assets::Pack pack;
        const assets::Status status = pack.Open(russian ? "app0:assets/ru.pak" : "app0:assets/en.pak", russian ? 3u : 2u);
        if (status != assets::Status::Ok) {
            log.Write("GAMESET: FAIL language pack: %s\n", assets::StatusText(status));
            ok = false;
        } else {
            ok = deps_.audio->LoadDeferredLanguageSounds(pack, log);
        }
    }
    if (ok) {
        introLoaded_.store(true, std::memory_order_release);
    }
    log.Write("GAMESET: the intro's pictures and voices %s\n", ok ? "loaded" : "FAILED (see the lines above)");
    log.Flush();
    return ok;
}

// --- a later Play after a language change: replace the language assets in place ---------------------------------------------------

bool GameSet::SwitchLanguage(bool russian) {
    platform::Log &log = *deps_.log;
    if (russian == loadedRussian_.load(std::memory_order_acquire)) {
        return true;
    }
    const std::uint64_t startUs = platform::MonotonicMicros();
    log.Write("GAMESET: switching the game assets from %s to %s (pictures and sounds)\n",
              loadedRussian_.load() ? "ru" : "en", russian ? "ru" : "en");
    log.Flush();
    ResetFrameCounters();
    PresentLoading(); // the loading screen is up at once
    bool ok = true;
    render::LoadHooks hooks;
    hooks.frame = &GameSet::FrameThunk;
    hooks.paused = &GameSet::PausedThunk;
    hooks.user = this;
    // intro voices that were never loaded are not read now either: LoadDeferred reads them from the new pack when they are needed
    hooks.skip = introLoaded_.load(std::memory_order_acquire) ? nullptr : &game::IsIntroEntry;
    if (deps_.audio != nullptr) { // the names are checked before anything changes
        assets::Pack pack;
        const assets::Status status = pack.Open(russian ? "app0:assets/ru.pak" : "app0:assets/en.pak", russian ? 3u : 2u);
        if (status != assets::Status::Ok) {
            log.Write("GAMESET: FAIL language pack: %s\n", assets::StatusText(status));
            ok = false;
        } else {
            ok = deps_.audio->BeginLanguageReload(pack, log);
        }
        hooks.direct = &GameSet::ReloadSoundThunk;
    }
    if (ok) {
        ok = deps_.resources->SwitchLanguage(russian ? render::Language::Russian : render::Language::English, log, hooks);
        if (deps_.audio != nullptr) {
            const assets::LoaderStats &read = deps_.resources->LoaderStats();
            const bool soundsOk = deps_.audio->EndLanguageReload(log, ok ? read.readMicros[2] + read.readMicros[3] : 0);
            ok = ok && soundsOk;
        }
    }
    if (ok) {
        loadedRussian_.store(russian, std::memory_order_release);
    }
    log.Write("GAMESET: switch to %s %s in %" PRIu64 " ms: %u loading frames, longest gap %" PRIu64 " ms, %u gaps over 20 ms, %u over "
              "33 ms\n",
              russian ? "ru" : "en", ok ? "done" : "FAILED (the game plays with what is loaded)",
              (platform::MonotonicMicros() - startUs) / 1000, frames_, maxGapUs_ / 1000, gapsOver20_, gapsOver33_);
    log.Flush();
    render::memory_monitor::Point(russian ? "after the language switch (to ru)" : "after the language switch (to en)"); // M7 step 7.3 (D-157)
    return ok;
}

} // namespace app
