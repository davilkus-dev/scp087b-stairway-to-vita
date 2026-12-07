#include "app/game_set.h"

#include "engine/assets/pack.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/loading_screen.h"
#include "platform/file_reader.h"
#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <cinttypes>

namespace app {
namespace {

constexpr std::uint64_t kMinFrameGapUs = 30000; // a frame costs a vsync wait: about 30 a second at most while loading
constexpr std::uint64_t kGapLogUs = 100000;
constexpr std::uint8_t kEntryTexture = 1, kEntryPcm = 2, kEntryOgg = 3, kEntryMesh = 4, kEntryFont = 5;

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
    const bool ok = loaded_.load(std::memory_order_acquire) ? SwitchLanguage(russian) : Load(russian);
    succeeded_.store(ok, std::memory_order_release);
    finished_.store(true, std::memory_order_release);
    pending_.store(false, std::memory_order_release);
}

// --- the frames of the loading screen -------------------------------------------------------------------------------------------

void GameSet::PumpThunk(void *self) {
    static_cast<GameSet *>(self)->Pump();
}

void GameSet::PresentLoading() {
    if (loading_screen::Active()) {
        loading_screen::Present(progress_); // scp.jpg, the label and the bar
    } else {
        boot_renderer::PresentProgress(progress_);
    }
}

void GameSet::Pump() {
    if (deps_.appPaused != nullptr) {
        bool waited = false;
        while (deps_.appPaused(deps_.user)) { // PS button, sleep: nothing is presented, the load waits
            waited = true;
            platform::SleepMicros(10000);
        }
        if (waited) {
            lastFrameUs_ = 0;
        }
    }
    const std::uint64_t now = platform::MonotonicMicros();
    if (lastFrameUs_ != 0 && now - lastFrameUs_ < kMinFrameGapUs) {
        return;
    }
    const float f = graphicsShare_ * graphicsFraction_ + (1.0f - graphicsShare_) * soundFraction_.load(std::memory_order_relaxed);
    progress_ = 0.97f * f;
    PresentLoading();
    const std::uint64_t after = platform::MonotonicMicros();
    if (lastFrameUs_ != 0) {
        const std::uint64_t gap = after - lastFrameUs_;
        if (gap > maxGapUs_) {
            maxGapUs_ = gap;
        }
        if (gap > kGapLogUs && deps_.log != nullptr) {
            deps_.log->Write("GAMESET: %" PRIu64 " ms between two loading frames (target: under 100 ms)\n", gap / 1000);
        }
    }
    lastFrameUs_ = after;
    ++frames_;
}

void GameSet::GraphicsHook(void *self, float fraction) {
    auto &set = *static_cast<GameSet *>(self);
    set.graphicsFraction_ = fraction;
    set.Pump();
}

void GameSet::SoundHook(void *self, float fraction) { // the sound worker: a number only, it must never touch vitaGL
    static_cast<GameSet *>(self)->soundFraction_.store(fraction, std::memory_order_relaxed);
}

void GameSet::SoundMain(void *self) {
    auto &set = *static_cast<GameSet *>(self);
    assets::Pack packs[3];
    const char *const files[3] = {"app0:assets/menu.pak", "app0:assets/game.pak",
                                  set.russianLoading_ ? "app0:assets/ru.pak" : "app0:assets/en.pak"};
    const std::uint32_t ids[3] = {0, 1, set.russianLoading_ ? 3u : 2u};
    assets::Pack *list[3] = {&packs[0], &packs[1], &packs[2]};
    bool opened = true;
    for (unsigned i = 0; i < 3 && opened; ++i) {
        const assets::Status status = packs[i].Open(files[i], ids[i]);
        if (status != assets::Status::Ok) {
            set.deps_.log->Write("AUDIO: FAIL %s: %s\n", files[i], assets::StatusText(status));
            set.deps_.log->Flush();
            opened = false;
        }
    }
    if (opened) {
        set.soundsOk_ = set.deps_.audio->LoadSounds(list, 3, *set.deps_.log, &GameSet::SoundHook, &set);
    }
    set.soundsDone_.store(true, std::memory_order_release);
}

// --- the first Play: load the game set ------------------------------------------------------------------------------------------

bool GameSet::Load(bool russian) {
    platform::Log &log = *deps_.log;
    const std::uint64_t startUs = platform::MonotonicMicros();
    log.Write("GAMESET: loading the game set (language %s) at %" PRIu64 " ms after the process was created\n", russian ? "ru" : "en",
              platform::ProcessMicros() / 1000);
    log.Flush();
    russianLoading_ = russian;
    graphicsFraction_ = 0.0f;
    soundFraction_.store(0.0f);
    progress_ = 0.0f;
    lastFrameUs_ = 0;
    maxGapUs_ = 0;
    frames_ = 0;

    // The bar is a real fraction: bytes of graphics against bytes of sounds, from the pack tables.
    std::uint64_t graphicsBytes = 0, soundBytes = 0;
    {
        const char *const files[3] = {"app0:assets/menu.pak", "app0:assets/game.pak", russian ? "app0:assets/ru.pak" : "app0:assets/en.pak"};
        const std::uint32_t ids[3] = {0, 1, russian ? 3u : 2u};
        for (unsigned i = 0; i < 3; ++i) {
            assets::Pack pack;
            if (pack.Open(files[i], ids[i]) != assets::Status::Ok) {
                log.Write("GAMESET: FAIL %s does not open\n", files[i]);
                log.Flush();
                return false;
            }
            for (std::uint32_t e = 0; e < pack.EntryCount(); ++e) {
                const std::uint8_t type = pack.At(e)->type;
                if (i > 0 && (type == kEntryTexture || type == kEntryMesh || type == kEntryFont)) {
                    graphicsBytes += pack.At(e)->dataSize;
                } else if (type == kEntryPcm || type == kEntryOgg) {
                    soundBytes += pack.At(e)->dataSize;
                }
            }
        }
    }
    const std::uint64_t total = graphicsBytes + soundBytes;
    graphicsShare_ = total != 0 ? static_cast<float>(graphicsBytes) / static_cast<float>(total) : 0.5f;

    platform::SetReadPump(&GameSet::PumpThunk, this);
    PresentLoading(); // the loading screen is up at once
    if (!phycontProvided_) {
        // vitaGL's physically contiguous pool (empty since boot_renderer::Init, so that the intro video's decoder could use that memory) is
        // provided HERE, behind the loading screen, where its cost is hidden (the first Vita test: 423 ms for 26 MiB, about 16 ms per MiB,
        // was a stall in the credits card when it was done at the end of the video).
        const platform::FreeMemory free = platform::QueryFreeMemory();
        const std::size_t bytes = free.valid ? static_cast<std::size_t>(free.phycont & ~static_cast<std::uint32_t>(1024 * 1024 - 1)) : 0;
        const std::uint64_t t0 = platform::MonotonicMicros();
        boot_renderer::ProvidePhycontMemory(bytes);
        phycontProvided_ = true;
        log.Write("GAMESET: vitaGL's physically contiguous pool provided: %u MiB in %" PRIu64 " ms\n", static_cast<unsigned>(bytes >> 20),
                  (platform::MonotonicMicros() - t0) / 1000);
        PresentLoading();
    }
    soundsDone_.store(false);
    soundsOk_ = false;
    bool soundsStarted = false;
    if (deps_.audio != nullptr) {
        soundsStarted = soundThread_.Start("game_sounds", 2, &GameSet::SoundMain, this);
        if (!soundsStarted) {
            log.Write("AUDIO: FAIL the sound loading thread did not start\n");
        }
    }
    const bool graphics = deps_.resources->LoadGame(russian ? render::Language::Russian : render::Language::English, log,
                                                    &GameSet::GraphicsHook, this);
    log.Write("GAMESET: graphics loaded at %" PRIu64 " ms (%" PRIu64 " ms since the request)\n", platform::ProcessMicros() / 1000,
              (platform::MonotonicMicros() - startUs) / 1000);
    if (soundsStarted) { // frames go on while the sounds finish
        while (!soundsDone_.load(std::memory_order_acquire)) {
            Pump();
            platform::SleepMicros(2000);
        }
        soundThread_.Join();
    }
    log.Write("GAMESET: sounds loaded at %" PRIu64 " ms (%s)\n", platform::ProcessMicros() / 1000,
              soundsStarted ? (soundsOk_ ? "ok" : "FAILED, see the AUDIO lines") : "not loaded");
    if (!graphics) {
        platform::SetReadPump(nullptr, nullptr);
        log.Write("GAMESET: FAIL the graphics did not load (RESOURCES lines above)\n");
        log.Flush();
        return false;
    }
    progress_ = 0.97f;
    PresentLoading();
    const std::uint64_t hostStartUs = platform::MonotonicMicros();
    const bool host = deps_.host->InitGame(*deps_.resources, log, deps_.profile, deps_.enter);
    platform::SetReadPump(nullptr, nullptr);
    log.Write("GAMESET: the host's game part %s in %" PRIu64 " ms\n", host ? "initialised" : "FAILED", (platform::MonotonicMicros() - hostStartUs) / 1000);
    if (!host) {
        log.Flush();
        return false;
    }
    loadedRussian_.store(russian, std::memory_order_release);
    loaded_.store(true, std::memory_order_release);
    const platform::FreeMemory free = platform::QueryFreeMemory();
    log.Write("GAMESET: game set resident after %" PRIu64 " ms: %u loading frames, longest gap %" PRIu64
              " ms; free memory now: user %u MiB, cdram %u MiB, phycont %u MiB\n",
              (platform::MonotonicMicros() - startUs) / 1000, frames_, maxGapUs_ / 1000, static_cast<unsigned>(free.user >> 20),
              static_cast<unsigned>(free.cdram >> 20), static_cast<unsigned>(free.phycont >> 20));
    log.Flush();
    return true;
}

// --- a later Play after a language change: replace the language assets in place ---------------------------------------------------

bool GameSet::SwitchLanguage(bool russian) {
    platform::Log &log = *deps_.log;
    if (russian == loadedRussian_.load(std::memory_order_acquire)) {
        return true;
    }
    const std::uint64_t startUs = platform::MonotonicMicros();
    log.Write("GAMESET: switching the game assets from %s to %s (pictures, then sounds)\n",
              loadedRussian_.load() ? "ru" : "en", russian ? "ru" : "en");
    log.Flush();
    bool ok = deps_.resources->SwitchLanguage(russian ? render::Language::Russian : render::Language::English, log, nullptr, nullptr);
    if (ok && deps_.audio != nullptr) {
        assets::Pack pack;
        const assets::Status status = pack.Open(russian ? "app0:assets/ru.pak" : "app0:assets/en.pak", russian ? 3u : 2u);
        if (status != assets::Status::Ok) {
            log.Write("GAMESET: FAIL language pack: %s\n", assets::StatusText(status));
            ok = false;
        } else {
            ok = deps_.audio->ReloadLanguageSounds(pack, log, nullptr, nullptr);
        }
    }
    if (ok) {
        loadedRussian_.store(russian, std::memory_order_release);
    }
    log.Write("GAMESET: switch to %s %s in %" PRIu64 " ms\n", russian ? "ru" : "en",
              ok ? "done" : "FAILED (the game plays with what is loaded)", (platform::MonotonicMicros() - startUs) / 1000);
    log.Flush();
    return ok;
}

} // namespace app
