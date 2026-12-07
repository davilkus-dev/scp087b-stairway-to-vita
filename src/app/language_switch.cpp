#include "app/language_switch.h"

#include "engine/assets/pack.h"
#include "platform/runtime.h"

#include <cinttypes>

namespace app {

void LanguageSwitch::Request(bool russian) {
    finished_.store(false, std::memory_order_release);
    succeeded_.store(false, std::memory_order_release);
    target_.store(russian, std::memory_order_release);
    pending_.store(true, std::memory_order_release);
}

void LanguageSwitch::RenderStep() {
    if (!pending_.load(std::memory_order_acquire)) {
        return;
    }
    const bool russian = target_.load(std::memory_order_acquire);
    const std::uint64_t startUs = platform::MonotonicMicros();
    bool ok = resources_ != nullptr && log_ != nullptr;
    if (ok) {
        log_->Write("LANGUAGE: switching the game assets from %s to %s (pictures, then sounds)\n",
                    loadedRussian_.load() ? "ru" : "en", russian ? "ru" : "en");
        log_->Flush();
        ok = resources_->SwitchLanguage(russian ? render::Language::Russian : render::Language::English, *log_, nullptr, nullptr);
    }
    if (ok && audio_ != nullptr) {
        assets::Pack pack;
        const assets::Status status = pack.Open(russian ? "app0:assets/ru.pak" : "app0:assets/en.pak", russian ? 3u : 2u);
        if (status != assets::Status::Ok) {
            log_->Write("LANGUAGE: FAIL language pack: %s\n", assets::StatusText(status));
            ok = false;
        } else {
            ok = audio_->ReloadLanguageSounds(pack, *log_, nullptr, nullptr);
        }
    }
    if (ok) {
        loadedRussian_.store(russian, std::memory_order_release);
    }
    if (log_ != nullptr) {
        log_->Write("LANGUAGE: switch to %s %s in %" PRIu64 " ms\n", russian ? "ru" : "en", ok ? "done" : "FAILED (the game plays with what is loaded)",
                    (platform::MonotonicMicros() - startUs) / 1000);
        log_->Flush();
    }
    succeeded_.store(ok, std::memory_order_release);
    finished_.store(true, std::memory_order_release);
    pending_.store(false, std::memory_order_release);
}

} // namespace app
