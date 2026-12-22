#include "app/return_report.h"

#include "engine/audio/audio.h"
#include "platform/io_watch.h"
#include "platform/log.h"

#include <cinttypes>

namespace app {
namespace {

// Milliseconds from `from` to `to`, -1 if that step did not happen.
long Ms(std::uint64_t from, std::uint64_t to) {
    return to == 0 || to < from ? -1 : static_cast<long>((to - from) / 1000);
}

} // namespace

void ReturnReport::Init(platform::Log &log, audio::Engine *audio) {
    log_ = &log;
    audio_ = audio;
}

void ReturnReport::Paused(std::uint64_t nowUs, const char *reason) {
    Close(nowUs, "cut short by the next pause");
    reason_ = reason;
    pausedUs_ = nowUs;
}

void ReturnReport::Resumed(std::uint64_t nowUs) {
    Close(nowUs, "cut short by the next resume");
    awayUs_ = pausedUs_ != 0 ? nowUs - pausedUs_ : 0; // 0: frozen before it could see the pause (sleep)
    pausedUs_ = 0;
    ++returns_;
    open_ = true;
    resumedUs_ = lastLoopUs_ = nowUs;
    clocksSetUs_ = toldUs_ = tickUs_ = clocksDoneUs_ = 0;
    attempts_ = 0;
    verified_ = false;
    simGapUs_ = 0;
    slowLines_ = slowSeen_ = 0;
    resumeAtUs_.store(static_cast<std::uint32_t>(nowUs), std::memory_order_relaxed);
    resumes_.fetch_add(1, std::memory_order_relaxed);
    renderGapUs_.store(0, std::memory_order_relaxed);
    firstFrameAfterUs_.store(0, std::memory_order_relaxed);
    frameWanted_.store(true, std::memory_order_release);
    if (audio_ != nullptr) {
        audio_->NoteResume();
        const audio::AudioHealth h = audio_->TakeHealth();
        starves_ = h.starves;
        silentMs_ = h.silentMs;
    }
    platform::TakeLongestFileAccessUs();
}

void ReturnReport::ClocksSet(std::uint64_t nowUs) {
    clocksSetUs_ = nowUs;
}
void ReturnReport::AppTold(std::uint64_t nowUs) {
    toldUs_ = nowUs;
}
void ReturnReport::Ticked(std::uint64_t nowUs) {
    if (open_ && tickUs_ == 0) {
        tickUs_ = nowUs;
    }
}
void ReturnReport::ClocksDone(std::uint64_t nowUs, unsigned attempts, bool verified) {
    clocksDoneUs_ = nowUs;
    attempts_ = attempts;
    verified_ = verified;
}

void ReturnReport::Loop(std::uint64_t nowUs, bool running) {
    WriteSlow();
    if (!running) {
        lastLoopUs_ = 0;
        return;
    }
    if (lastLoopUs_ != 0 && nowUs - lastLoopUs_ > simGapUs_) {
        simGapUs_ = static_cast<std::uint32_t>(nowUs - lastLoopUs_);
    }
    lastLoopUs_ = nowUs;
    if (open_) {
        if (nowUs - resumedUs_ >= kWindowUs) {
            Close(nowUs, "5 s after the resume");
        }
    } else if (nowUs >= nextCheckUs_) {
        Check(nowUs);
    }
}

void ReturnReport::Finish(std::uint64_t nowUs) {
    Close(nowUs, "cut short by the quit");
    WriteSlow();
}

void ReturnReport::Frame(std::uint64_t nowUs) {
    // a gap that spans the resume is the time away, not a stall
    const std::uint32_t resumes = resumes_.load(std::memory_order_relaxed);
    if (lastFrameUs_ != 0 && resumes == frameResumes_) {
        const std::uint32_t gap = static_cast<std::uint32_t>(nowUs - lastFrameUs_);
        if (gap > renderGapUs_.load(std::memory_order_relaxed)) {
            renderGapUs_.store(gap, std::memory_order_relaxed);
        }
    }
    lastFrameUs_ = nowUs;
    frameResumes_ = resumes;
    if (frameWanted_.exchange(false, std::memory_order_acq_rel)) {
        firstFrameAfterUs_.store(static_cast<std::uint32_t>(nowUs) - resumeAtUs_.load(std::memory_order_relaxed),
                                 std::memory_order_release);
    }
}

void ReturnReport::Close(std::uint64_t nowUs, const char *why) {
    if (!open_) {
        return;
    }
    open_ = false;
    nextCheckUs_ = nowUs + kWindowUs;
    audio::AudioHealth h;
    if (audio_ != nullptr) {
        h = audio_->TakeHealth();
    }
    const std::uint32_t frame = firstFrameAfterUs_.load(std::memory_order_acquire);
    log_->Write(
        "RETURN %u: time_us=%" PRIu64 " away_ms=%ld reason=%s; ms after the resume was seen: clocks set %ld, app "
        "told %ld, first tick %ld, first frame %ld, clocks read back %ld (attempt %u verified=%s), voices on %ld\n",
        returns_, resumedUs_, awayUs_ != 0 ? static_cast<long>(awayUs_ / 1000) : -1L,
        reason_ != nullptr ? reason_ : "not seen", Ms(resumedUs_, clocksSetUs_), Ms(resumedUs_, toldUs_),
        Ms(resumedUs_, tickUs_), frame != 0 ? static_cast<long>(frame / 1000) : -1L, Ms(resumedUs_, clocksDoneUs_),
        attempts_, verified_ ? "yes" : "no", Ms(resumedUs_, clocksDoneUs_));
    log_->Write("RETURN %u: over %ld ms (%s): longest gaps ms simulation %u, render %u, audio control %u, mixer %u; "
                "longest file access %u ms, slow ones %u; streamed voices ran dry %u times, %u ms of silence\n",
                returns_, Ms(resumedUs_, nowUs), why, simGapUs_ / 1000,
                renderGapUs_.load(std::memory_order_relaxed) / 1000, h.controlGapUs / 1000, h.mixerGapUs / 1000,
                platform::TakeLongestFileAccessUs() / 1000, slowSeen_, h.starves - starves_, h.silentMs - silentMs_);
    log_->Flush();
    reason_ = nullptr;
    starves_ = h.starves;
    silentMs_ = h.silentMs;
    simGapUs_ = 0;
    slowLines_ = slowSeen_ = 0;
    renderGapUs_.store(0, std::memory_order_relaxed);
}

// Outside a return, every 5 s: one line if something stood still.
void ReturnReport::Check(std::uint64_t nowUs) {
    nextCheckUs_ = nowUs + kWindowUs;
    audio::AudioHealth h;
    h.starves = starves_;
    h.silentMs = silentMs_;
    if (audio_ != nullptr) {
        h = audio_->TakeHealth();
    }
    const std::uint32_t render = renderGapUs_.exchange(0, std::memory_order_relaxed);
    if (simGapUs_ >= kStallUs || render >= kStallUs || h.controlGapUs >= kStallUs || h.mixerGapUs >= kStallUs ||
        h.starves != starves_) {
        log_->Write("STALL: time_us=%" PRIu64
                    " in the last 5 s: longest gaps ms simulation %u, render %u, audio control "
                    "%u, mixer %u; streamed voices ran dry %u times, %u ms of silence\n",
                    nowUs, simGapUs_ / 1000, render / 1000, h.controlGapUs / 1000, h.mixerGapUs / 1000,
                    h.starves - starves_, h.silentMs - silentMs_);
        log_->Flush();
    }
    starves_ = h.starves;
    silentMs_ = h.silentMs;
    simGapUs_ = 0;
    slowLines_ = slowSeen_ = 0;
}

void ReturnReport::WriteSlow() {
    platform::SlowFileAccess a;
    while (platform::TakeSlowFileAccess(a)) {
        ++slowSeen_;
        if (slowLines_ < kSlowLines) {
            ++slowLines_;
            log_->Write("SLOW: time_us=%" PRIu64 " file %s took %u ms (%u bytes) on thread %s: %s\n", a.endUs,
                        a.operation, a.micros / 1000, a.bytes, a.thread, a.path);
        }
    }
    slowSeen_ += platform::TakeLostSlowAccesses();
}

} // namespace app
