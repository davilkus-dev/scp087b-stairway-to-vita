#include "app/boot_sequence.h"

#include "engine/assets/string_file.h"
#include "engine/render/boot_renderer.h"
#include "engine/render/boot_screens.h"
#include "engine/render/loading_screen.h"
#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <cinttypes>
#include <cstdio>

namespace app {
namespace {

constexpr const char *kVideoPath = "app0:assets/video/davilkus_intro.mp4";
// The encode contract (tools/video/encode_intro.sh): AAC-LC 48 kHz stereo. A block of another format is not played (one line says so).
constexpr unsigned kVideoAudioRate = 48000, kVideoAudioChannels = 2;
constexpr unsigned kAudioTargetFrames = 6144; // the feeder pulls from the player while the ring holds fewer (about 130 ms)

// splash 1 (microseconds)
constexpr std::uint64_t kVideoFadeInUs = 250000;
constexpr std::uint64_t kVideoFadeOutUs = 400000;
constexpr std::uint64_t kVideoStartTimeoutUs = 3000000; // no first frame by then: the video is given up
constexpr std::uint64_t kVideoMaxUs = 8500000;           // the clip is 6.0 s; a player that never reports its end is given up here
// splash 2: about 2 s in all
constexpr std::uint64_t kCardFadeInUs = 500000;
constexpr std::uint64_t kCardHoldUs = 1000000;
constexpr std::uint64_t kCardFadeOutUs = 500000;
constexpr std::uint64_t kCardSkipFadeUs = 250000;

constexpr std::uint64_t kMaxStepUs = 100000;     // a step is never credited with more than this (a long stall is not "time played")
constexpr std::uint64_t kGapLogUs = 50000;       // a gap between frames above this is logged (three missed vertical blanks)
constexpr unsigned kMaxGapLogs = 24;
constexpr std::uint64_t kMemoryEveryUs = 250000;
constexpr std::uint32_t kMiB = 1024 * 1024;

float Clamp01(float x) {
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

} // namespace

BootSequence::BootSequence(platform::Log &log, audio::Engine *audio, const BootHooks &hooks)
    : log_(log), audio_(audio), hooks_(hooks) {}

BootSequence::~BootSequence() {
    ReleaseVideo();
}

const char *BootSequence::PhaseName() const {
    switch (phase_) {
    case Phase::Video:
        return "video";
    case Phase::Card:
        return "card";
    case Phase::Loading:
        return "loading screen";
    case Phase::Done:
        return "done";
    }
    return "?";
}

bool BootSequence::Start(bool russian) {
    russian_ = russian;
    startedUs_ = platform::ProcessMicros();
    lastStepUs_ = platform::MonotonicMicros();
    lastPresentUs_ = 0;
    static const char *const kFiles[2] = {"app0:assets/strings/en.txt", "app0:assets/strings/ru.txt"};
    stringsReady_ = true;
    for (int i = 0; i < 2; ++i) {
        if (!assets::LoadStringTable(kFiles[i], strings_[i], log_) || strings_[i].Get("ui.boot.credit.1") == nullptr) {
            log_.Write("BOOT: the credits card's texts are missing from %s: splash 2 is skipped\n", kFiles[i]);
            stringsReady_ = false;
        }
    }

    // --- splash 1: the texture ring first (GL), then the player (it starts decoding at once), the sound's stream and the feeder
    if (boot_screens::VideoInit(log_) && player_.Open(kVideoPath, log_)) {
        videoOpen_ = true;
        if (audio_ != nullptr) {
            audioStreamOn_ = audio_->VideoAudioStart(kVideoAudioRate, kVideoAudioChannels, log_);
        } else {
            log_.Write("BOOT: no audio engine: the video plays without sound\n");
        }
        feederStop_.store(false);
        if (!feeder_.Start("boot_video_audio", 1, &BootSequence::FeederEntry, this)) {
            log_.Write("BOOT: the video's audio feeder thread did not start: the video plays without sound\n");
            if (audioStreamOn_) {
                audio_->VideoAudioStop(log_);
                audioStreamOn_ = false;
            }
        }
        phase_ = Phase::Video;
        log_.Write("BOOT: splash 1 (video) started at %" PRIu64 " ms\n", startedUs_ / 1000);
    } else {
        log_.Write("BOOT: the intro video could not be started: splash 1 is skipped\n");
        boot_screens::VideoShutdown();
        phase_ = Phase::Card;
    }
    log_.Flush();
    started_ = true;
    return true;
}

void BootSequence::SetProgress(float fraction) {
    progress_ = Clamp01(fraction);
}

void BootSequence::LoadingDone() {
    loadingDone_ = true;
    progress_ = 1.0f;
    log_.Write("BOOT: loading done at %" PRIu64 " ms after the process started (phase now: %s)\n",
               platform::ProcessMicros() / 1000, PhaseName());
    log_.Flush();
}

void BootSequence::Frame() {
    Step();
}

void BootSequence::Finish() {
    if (!loadingDone_) {
        LoadingDone(); // a caller that forgot: the loading screen would wait for ever
    }
    while (phase_ != Phase::Done) {
        Step();
    }
    ReleaseVideo();
    LogSummary();
}

// --- the audio feeder -----------------------------------------------------------------------------------------------------------

void BootSequence::FeederEntry(void *self) {
    static_cast<BootSequence *>(self)->FeederMain();
}

// The audio feeder PACES the player. sceAvPlayer runs its clock on the audio that is taken from it (the first Vita test, 2026-12-07: the feeder
// took the whole 6 s of audio in under 2 s, the ring dropped the excess and the whole clip, pictures included, ran 3-5 times too fast). So the
// next block is pulled only while the ring holds less than kAudioTargetFrames (about 130 ms), the mixer's real consumption lets it drain, and
// what the ring cannot take yet is kept and offered again: nothing is ever dropped. With no audio output (no SoLoud) a block is "played" in
// real time by waiting its duration, so the clip still runs at its own speed.
void BootSequence::FeederMain() {
    platform::AudioBlock block;
    unsigned offset = 0;
    bool have = false;
    while (!feederStop_.load(std::memory_order_acquire)) {
        if (!have) {
            if (audioStreamOn_ && audio_->VideoAudioQueued() >= kAudioTargetFrames) {
                platform::SleepMicros(3000);
                continue;
            }
            if (!player_.PollAudio(block)) {
                platform::SleepMicros(3000);
                continue;
            }
            audioBlocks_.fetch_add(1, std::memory_order_relaxed);
            if (block.rate != kVideoAudioRate || block.channels != kVideoAudioChannels) {
                audioFormatErrors_.fetch_add(1, std::memory_order_relaxed);
                continue; // not the format of the encode contract: dropped, counted, logged by the main thread
            }
            audioFramesPulled_.fetch_add(block.frames, std::memory_order_relaxed);
            have = true;
            offset = 0;
            if (!audioStreamOn_) { // no sound output: play the block in real time
                platform::SleepMicros(static_cast<std::uint32_t>(static_cast<std::uint64_t>(block.frames) * 1000000u / block.rate));
                have = false;
                continue;
            }
        }
        const unsigned taken = audio_->VideoAudioPush(block.samples + static_cast<std::size_t>(offset) * block.channels, block.frames - offset);
        offset += taken;
        if (offset >= block.frames) {
            have = false;
        } else {
            audioStalls_.fetch_add(1, std::memory_order_relaxed); // the ring is full: wait for the mixer
            platform::SleepMicros(3000);
        }
    }
}

// --- one step ---------------------------------------------------------------------------------------------------------------------

void BootSequence::HandlePause() {
    if (hooks_.appPaused == nullptr || !hooks_.appPaused(hooks_.user)) {
        return;
    }
    log_.Write("BOOT: the system paused the app during %s: waiting\n", PhaseName());
    log_.Flush();
    if (videoOpen_) {
        player_.Pause();
        if (audioStreamOn_) {
            audio_->VideoAudioPause(true);
        }
    }
    while (hooks_.appPaused(hooks_.user)) {
        if (hooks_.quitRequested != nullptr && hooks_.quitRequested(hooks_.user) && hooks_.quit != nullptr) {
            hooks_.quit(hooks_.user);
        }
        platform::SleepMicros(10000);
    }
    if (videoOpen_) {
        player_.Resume();
        if (audioStreamOn_) {
            audio_->VideoAudioPause(false);
        }
    }
    lastStepUs_ = platform::MonotonicMicros(); // the paused time is not played time
    lastPresentUs_ = 0;                          // and not a gap between frames
    log_.Write("BOOT: resumed during %s\n", PhaseName());
    log_.Flush();
}

// THE VIDEO'S PRESENTER (D-154 item 15). The first follow-up took up to 3 frames per step and drew only the newest: the log counted 143 "frames
// shown" while the screen showed every third one (the owner saw 5-10 fps instead of 24). Now ONE frame is taken per step (the player may hand
// frames out early, it is not known to be clock-gated) and HELD until its decoder timestamp is due on our own clock (the time since the first
// frame); it is then drawn and stays on screen until the next one is due. Behind schedule it catches up one frame per step (60 a second), it
// never skips. Everything is measured: distinct frames drawn, the interval between consecutive new frames on screen, the decoder timestamps.
void BootSequence::PollVideo() {
    if (!pendingValid_) {
        platform::VideoFrame frame;
        if (!player_.PollVideo(frame)) {
            return;
        }
        pending_ = frame;
        pendingValid_ = true;
        ++videoPolled_;
        if (!videoFirstFrame_) {
            videoFirstFrame_ = true;
            videoUs_ = 0;
            firstTimestampMs_ = frame.timeMs;
            const platform::VideoPlayer::MemoryStats mem = player_.Memory();
            log_.Write("BOOT: video first frame %ux%u (decoder timestamp %" PRIu64 " ms) at %" PRIu64 " ms after the process started (%" PRIu64
                       " ms after the video was opened); player memory: %u frame blocks (%u MiB, last request %u bytes aligned %u), "
                       "%u heap blocks, %u failures\n",
                       static_cast<unsigned>(frame.width), static_cast<unsigned>(frame.height), frame.timeMs, platform::ProcessMicros() / 1000,
                       phaseUs_ / 1000, static_cast<unsigned>(mem.frameAllocs), static_cast<unsigned>(mem.frameBytes / kMiB),
                       static_cast<unsigned>(mem.lastFrameSize), static_cast<unsigned>(mem.lastFrameAlignment),
                       static_cast<unsigned>(mem.heapAllocs), static_cast<unsigned>(mem.frameAllocFailures));
            log_.Flush();
        }
    }
    const std::uint64_t clockMs = videoUs_ / 1000;
    const std::uint64_t dueMs = pending_.timeMs >= firstTimestampMs_ ? pending_.timeMs - firstTimestampMs_ : 0;
    if (dueMs > clockMs) {
        return; // not due yet: held, the previous frame stays
    }
    if (!boot_screens::VideoSetFrame(pending_.data, pending_.width, pending_.height)) {
        pendingValid_ = false;
        return;
    }
    pendingValid_ = false;
    const std::uint64_t now = platform::MonotonicMicros();
    const std::uint64_t interval = lastShownUs_ != 0 ? now - lastShownUs_ : 0;
    const std::uint64_t stampDelta = videoFrames_ != 0 && pending_.timeMs >= lastTimestampMs_ ? pending_.timeMs - lastTimestampMs_ : 0;
    const std::uint64_t late = clockMs - dueMs;
    if (videoFrames_ != 0) {
        intervalSumUs_ += interval;
        stampSumMs_ += stampDelta;
        if (interval > intervalMaxUs_) {
            intervalMaxUs_ = interval;
        }
        if (stampDelta > stampMaxMs_) {
            stampMaxMs_ = stampDelta;
        }
    }
    if (late > lateMaxMs_) {
        lateMaxMs_ = late;
    }
    if (videoShownLogged_ < 12) {
        ++videoShownLogged_;
        log_.Write("BOOT: video frame %u drawn: decoder timestamp %" PRIu64 " ms (+%" PRIu64 "), clock %" PRIu64 " ms, late %" PRIu64
                   " ms, %" PRIu64 " ms since the last new frame, player time %" PRIu64 " ms\n",
                   videoFrames_ + 1, pending_.timeMs, stampDelta, clockMs, late, interval / 1000, player_.CurrentTimeMs());
    }
    ++videoFrames_;
    lastTimestampMs_ = pending_.timeMs;
    lastShownUs_ = now;
}

void BootSequence::EnterPhase(Phase next, const char *why) {
    log_.Write("BOOT: %s ended (%s) after %" PRIu64 " ms; now %s, at %" PRIu64 " ms after the process started\n", PhaseName(), why,
               phaseUs_ / 1000,
               next == Phase::Card ? "card" : (next == Phase::Loading ? "loading screen" : "done"),
               platform::ProcessMicros() / 1000);
    log_.Flush();
    if (phase_ == Phase::Loading) {
        loadingScreenUs_ = phaseUs_;
    }
    phase_ = next;
    phaseUs_ = 0;
    if (next == Phase::Card && !stringsReady_) { // no texts: no card
        EnterPhase(loadingDone_ ? Phase::Done : Phase::Loading, "no texts");
    }
}

void BootSequence::SampleMemory(std::uint64_t now) {
    if (memoryValid_ && now < nextMemoryUs_) {
        return;
    }
    nextMemoryUs_ = now + kMemoryEveryUs;
    const platform::FreeMemory free = platform::QueryFreeMemory();
    if (!free.valid) {
        return;
    }
    memoryValid_ = true;
    if (free.user < minUser_) {
        minUser_ = free.user;
    }
    if (free.cdram < minCdram_) {
        minCdram_ = free.cdram;
    }
    if (free.phycont < minPhycont_) {
        minPhycont_ = free.phycont;
    }
}

void BootSequence::Step() {
    if (!started_ || phase_ == Phase::Done) {
        return;
    }
    if (hooks_.quitRequested != nullptr && hooks_.quitRequested(hooks_.user) && hooks_.quit != nullptr) {
        hooks_.quit(hooks_.user);
    }
    // The enter button is an edge: ask every step, even when no frame is drawn, so that a press is never lost.
    if (hooks_.enterPressed != nullptr && hooks_.enterPressed(hooks_.user)) {
        skip_ = true;
    }
    const std::uint64_t enteredUs = platform::MonotonicMicros();
    std::uint64_t videoPollUs = 0;
    HandlePause();
    std::uint64_t now = platform::MonotonicMicros();
    std::uint64_t dt = now - lastStepUs_;
    if (dt > kMaxStepUs) {
        dt = kMaxStepUs;
    }
    lastStepUs_ = now;
    phaseUs_ += dt;
    SampleMemory(now);

    // --- advance the timeline
    switch (phase_) {
    case Phase::Video: {
        if (!videoOpen_) {
            EnterPhase(Phase::Card, "not open");
            break;
        }
        const std::uint64_t pollFrom = platform::MonotonicMicros();
        PollVideo();
        videoPollUs = platform::MonotonicMicros() - pollFrom;
        if (videoFirstFrame_) {
            videoUs_ += dt;
            if (!videoEnding_ && !player_.Active() && !pendingValid_) {
                videoEnding_ = true;
                endingUs_ = 0;
                const unsigned gaps = videoFrames_ > 1 ? videoFrames_ - 1 : 1;
                log_.Write("BOOT: the video finished after %" PRIu64 " ms of playing: %u distinct frames drawn of 144 (%u polled), %u frames presented "
                           "(%u a second), interval between new frames on screen avg %" PRIu64 " ms max %" PRIu64 " ms (target 41.7), decoder timestamps "
                           "avg +%" PRIu64 " ms max +%" PRIu64 " ms, latest a frame was drawn after its due time %" PRIu64 " ms\n",
                           videoUs_ / 1000, videoFrames_, videoPolled_, videoPresents_,
                           videoUs_ != 0 ? static_cast<unsigned>(static_cast<std::uint64_t>(videoPresents_) * 1000000u / videoUs_) : 0u,
                           intervalSumUs_ / gaps / 1000, intervalMaxUs_ / 1000, stampSumMs_ / gaps, stampMaxMs_, lateMaxMs_);
            } else if (videoEnding_) {
                endingUs_ += dt;
            }
        }
        const char *over = nullptr;
        if (skip_) {
            over = "skipped with the enter button";
        } else if (videoEnding_ && endingUs_ >= kVideoFadeOutUs) {
            over = "played to the end";
        } else if (!videoFirstFrame_ && phaseUs_ > kVideoStartTimeoutUs) {
            over = "no first frame: given up";
        } else if (phaseUs_ > kVideoMaxUs) {
            over = "no end reported: given up";
        }
        if (over != nullptr) {
            ReleaseVideo();
            EnterPhase(Phase::Card, over);
            skip_ = false; // a press that skipped the video does not also skip the card
        }
        break;
    }
    case Phase::Card: {
        if (skip_ && !cardSkipping_) {
            cardSkipping_ = true;
            cardSkipUs_ = 0;
        }
        if (cardSkipping_) {
            cardSkipUs_ += dt;
        }
        const std::uint64_t total = kCardFadeInUs + kCardHoldUs + kCardFadeOutUs;
        if (phaseUs_ >= total || (cardSkipping_ && cardSkipUs_ >= kCardSkipFadeUs)) {
            EnterPhase(loadingDone_ ? Phase::Done : Phase::Loading, cardSkipping_ ? "skipped with the enter button" : "played to the end");
        }
        break;
    }
    case Phase::Loading:
        if (loadingDone_) {
            EnterPhase(Phase::Done, "loading finished");
        }
        break;
    case Phase::Done:
        break;
    }
    skip_ = false;
    if (phase_ == Phase::Done) {
        return;
    }

    const std::uint64_t presentFrom = platform::MonotonicMicros();
    PresentCurrent();
    now = platform::MonotonicMicros();
    if (lastPresentUs_ != 0) {
        const std::uint64_t gap = now - lastPresentUs_;
        if (gap > maxGapUs_) {
            maxGapUs_ = gap;
        }
        if (gap > kGapLogUs && gapLogs_ < kMaxGapLogs) {
            ++gapLogs_;
            // where the time went: outside this class (the caller's work, named by Note), the video player's frame, the draw and swap
            const std::uint64_t outsideUs = stepEndUs_ != 0 && enteredUs > stepEndUs_ ? enteredUs - stepEndUs_ : 0;
            log_.Write("BOOT: %" PRIu64 " ms between two frames during %s (target: under 100 ms): %" PRIu64 " ms outside the sequence "
                       "(%s), video frame %" PRIu64 " ms, draw and swap %" PRIu64 " ms\n",
                       gap / 1000, PhaseName(), outsideUs / 1000, note_, videoPollUs / 1000, (now - presentFrom) / 1000);
        }
    }
    lastPresentUs_ = now;
    stepEndUs_ = now;
    ++framesPresented_;
}

void BootSequence::PresentCurrent() {
    switch (phase_) {
    case Phase::Video: {
        if (!boot_screens::VideoHasFrame()) {
            boot_screens::PresentLogo(); // until the decoder's first frame: the first frame's own picture stays
            break;
        }
        float alpha = Clamp01(static_cast<float>(videoUs_) / static_cast<float>(kVideoFadeInUs));
        if (videoEnding_) {
            const float out = 1.0f - Clamp01(static_cast<float>(endingUs_) / static_cast<float>(kVideoFadeOutUs));
            alpha = alpha < out ? alpha : out;
        }
        boot_screens::PresentVideo(alpha);
        ++videoPresents_;
        break;
    }
    case Phase::Card: {
        const core::StringTable &table = strings_[russian_ ? 1 : 0];
        const std::uint64_t total = kCardFadeInUs + kCardHoldUs + kCardFadeOutUs;
        float alpha;
        if (phaseUs_ < kCardFadeInUs) {
            alpha = static_cast<float>(phaseUs_) / static_cast<float>(kCardFadeInUs);
        } else if (phaseUs_ < kCardFadeInUs + kCardHoldUs) {
            alpha = 1.0f;
        } else {
            alpha = static_cast<float>(total - (phaseUs_ < total ? phaseUs_ : total)) / static_cast<float>(kCardFadeOutUs);
        }
        if (cardSkipping_) {
            const float out = 1.0f - Clamp01(static_cast<float>(cardSkipUs_) / static_cast<float>(kCardSkipFadeUs));
            alpha = alpha < out ? alpha : out;
        }
        boot_screens::PresentCard(table.Get("ui.boot.credit.1"), table.Get("ui.boot.credit.2"), table.Get("ui.boot.credit.3"),
                                  alpha);
        break;
    }
    case Phase::Loading:
        if (loading_screen::Active()) {
            loading_screen::Present(progress_); // scp.jpg, the label and the bar
        } else {
            boot_renderer::PresentProgress(progress_);
        }
        break;
    case Phase::Done:
        break;
    }
}

// --- the video's end ----------------------------------------------------------------------------------------------------------------

void BootSequence::ReleaseVideo() {
    if (!videoOpen_) {
        return;
    }
    // Black first: closing the player takes a moment, and a video that was skipped must not leave its bright last frame on the screen meanwhile.
    boot_screens::PresentBlack();
    const platform::FreeMemory before = platform::QueryFreeMemory();
    boot_screens::VideoShutdown(); // glFinish, then the textures: no GPU job reads a decoder frame any more
    feederStop_.store(true, std::memory_order_release);
    feeder_.Join();
    if (audioStreamOn_) {
        audio_->VideoAudioStop(log_);
        audioStreamOn_ = false;
    }
    player_.Close();
    videoOpen_ = false;
    const platform::FreeMemory after = platform::QueryFreeMemory();
    log_.Write("BOOT: video released: %u frames shown (the file has 144), audio: %u blocks, %u frames pulled, %u times the ring was full, "
               "%u wrong-format blocks; free phycont %u MiB -> %u MiB (vitaGL gets its phycont pool at the first Play, game_set.cpp)\n",
               videoFrames_, audioBlocks_.load(), audioFramesPulled_.load(), audioStalls_.load(), audioFormatErrors_.load(),
               static_cast<unsigned>(before.phycont / kMiB), static_cast<unsigned>(after.phycont / kMiB));
    log_.Flush();
    lastStepUs_ = platform::MonotonicMicros(); // the time spent here is not played time of the next splash
    lastPresentUs_ = 0;
}

void BootSequence::LogSummary() {
    log_.Write("BOOT: sequence over at %" PRIu64 " ms after the process started: %u frames presented, longest gap between two frames "
               "%u ms, the loading screen was up for %" PRIu64 " ms\n",
               platform::ProcessMicros() / 1000, framesPresented_, LongestGapMs(), loadingScreenUs_ / 1000);
    if (memoryValid_) {
        log_.Write("BOOT: lowest free memory seen while booting (sampled every 250 ms and at the pumps): user %u MiB, cdram %u MiB, "
                   "phycont %u MiB\n",
                   static_cast<unsigned>(minUser_ / kMiB), static_cast<unsigned>(minCdram_ / kMiB),
                   static_cast<unsigned>(minPhycont_ / kMiB));
    }
    log_.Flush();
}

} // namespace app
