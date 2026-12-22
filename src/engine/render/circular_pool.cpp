#include "engine/render/circular_pool.h"

#include "platform/runtime.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

// vitaGL's own variables (third_party/vitaGL/source/shared.h, defined in vgl.c and gxm.c, not static). Not in the public header.
extern "C" {
extern uint8_t *circular_data_pool[];
extern uint8_t *circular_data_pool_ptr[];
extern uint8_t *circular_data_pool_limit[];
extern int vgl_circular_idx;
extern uint32_t circular_data_pool_size;
extern uint8_t gxm_display_buffer_count;
}

namespace render::circular_pool {
namespace {

constexpr std::uint64_t kLineIntervalUs = 60ull * 1000 * 1000;
constexpr unsigned kMaxPhases = 12;
constexpr unsigned kBuckets = 6; // use of a frame's part: < 10 %, < 25 %, < 50 %, < 75 %, < 100 %, over (an overrun)

struct Peak {
    std::uint32_t bytes = 0;
    std::uint64_t frame = 0;
};

struct Phase {
    const char *name = nullptr;
    Peak peak;
    std::uint64_t frames = 0;
    std::uint64_t overruns = 0;
};

platform::Log *log_ = nullptr;
std::atomic<const char *> phase_{"boot"};
Phase phases_[kMaxPhases];
unsigned phaseCount_ = 0;
Peak session_;                  // the highest use of any frame so far (bytes of one frame's part)
const char *sessionPhase_ = "boot";
Peak window_;                   // since the last line
const char *windowPhase_ = "boot";
std::uint64_t windowFrames_ = 0, frames_ = 0;
std::uint64_t buckets_[kBuckets] = {};
std::uint64_t overruns_ = 0;
std::uint32_t maxOverBytes_ = 0; // the most any frame went past the end of its part
std::uint64_t nextLineUs_ = 0;
std::uint64_t lines_ = 0;

std::uint32_t PartBytes() {
    return gxm_display_buffer_count != 0 ? circular_data_pool_size / gxm_display_buffer_count : circular_data_pool_size;
}

unsigned long Kib(std::uint32_t bytes) {
    return static_cast<unsigned long>(bytes / 1024);
}

Phase &PhaseFor(const char *name) {
    for (unsigned i = 0; i < phaseCount_; ++i) {
        if (phases_[i].name == name || std::strcmp(phases_[i].name, name) == 0) {
            return phases_[i];
        }
    }
    if (phaseCount_ < kMaxPhases) {
        phases_[phaseCount_].name = name;
        return phases_[phaseCount_++];
    }
    return phases_[kMaxPhases - 1]; // more phases than the app has states: the last row takes the rest (never reached today: 8 states)
}

unsigned BucketOf(std::uint32_t used, std::uint32_t part) {
    if (used > part) {
        return 5;
    }
    const std::uint64_t pct = static_cast<std::uint64_t>(used) * 100u / (part != 0 ? part : 1u);
    return pct < 10 ? 0 : pct < 25 ? 1 : pct < 50 ? 2 : pct < 75 ? 3 : 4;
}

void WriteLine(const char *what, const Peak &peak, const char *phase) {
    const std::uint32_t part = PartBytes();
    log_->Write("MEM: vitaGL circular pool peak %lu KiB of %lu KiB (frame %llu) [%s; one frame's part of the %lu KiB pool; phase %s; %u%% of the part]\n",
                Kib(peak.bytes), Kib(part), static_cast<unsigned long long>(peak.frame), what, Kib(circular_data_pool_size), phase,
                part != 0 ? static_cast<unsigned>(static_cast<std::uint64_t>(peak.bytes) * 100u / part) : 0u);
}

} // namespace

void Init(platform::Log &log) {
    log_ = &log;
    nextLineUs_ = platform::MonotonicMicros() + kLineIntervalUs;
    log.Write("MEM: vitaGL circular pool: %lu KiB in %u parts of %lu KiB (one per frame in flight), in the RAM pool; a frame that needs more than "
              "its part gets ordinary mapped blocks for the rest (no wrap, no stall); the peak is logged here every minute and at quit\n",
              Kib(circular_data_pool_size), static_cast<unsigned>(gxm_display_buffer_count), Kib(PartBytes()));
    log.Flush();
}

void SetPhase(const char *name) {
    phase_.store(name, std::memory_order_release);
}

void FrameEnd() {
    const int idx = vgl_circular_idx;
    if (idx < 0 || idx >= static_cast<int>(gxm_display_buffer_count) || circular_data_pool_ptr[idx] == nullptr) {
        return; // vitaGL not initialised yet
    }
    const std::uint32_t used = static_cast<std::uint32_t>(circular_data_pool_ptr[idx] - circular_data_pool[idx]);
    const std::uint32_t part = static_cast<std::uint32_t>(circular_data_pool_limit[idx] - circular_data_pool[idx]);
    const char *phase = phase_.load(std::memory_order_acquire);
    ++frames_;
    ++windowFrames_;
    ++buckets_[BucketOf(used, part)];
    Phase &row = PhaseFor(phase);
    ++row.frames;
    if (used > row.peak.bytes) {
        row.peak = {used, frames_};
    }
    if (used > session_.bytes) {
        session_ = {used, frames_};
        sessionPhase_ = row.name;
    }
    if (used > window_.bytes) {
        window_ = {used, frames_};
        windowPhase_ = row.name;
    }
    if (used > part) {
        ++overruns_;
        ++row.overruns;
        if (used - part > maxOverBytes_) {
            maxOverBytes_ = used - part;
        }
    }
}

void Service() {
    if (log_ == nullptr) {
        return;
    }
    const std::uint64_t now = platform::MonotonicMicros();
    if (now < nextLineUs_) {
        return;
    }
    nextLineUs_ = now + kLineIntervalUs;
    ++lines_;
    WriteLine("the last minute", window_, windowPhase_);
    log_->Write("MEM: vitaGL circular pool session: peak %lu KiB (frame %llu, phase %s), %llu frames, %llu overran their part\n", Kib(session_.bytes),
                static_cast<unsigned long long>(session_.frame), sessionPhase_, static_cast<unsigned long long>(frames_),
                static_cast<unsigned long long>(overruns_));
    log_->Flush();
    window_ = Peak{};
    windowFrames_ = 0;
}

void Summary(const char *why) {
    if (log_ == nullptr) {
        return;
    }
    char what[64];
    std::snprintf(what, sizeof what, "FINAL, %s", why);
    WriteLine(what, session_, sessionPhase_);
    const std::uint32_t part = PartBytes();
    log_->Write("MEM: vitaGL circular pool FINAL (%s): %llu frames; use of a frame's %lu KiB part: under 10%% %llu, 10-25%% %llu, 25-50%% %llu, "
                "50-75%% %llu, 75-100%% %llu, overran %llu (the most %lu KiB past the end)\n",
                why, static_cast<unsigned long long>(frames_), Kib(part), static_cast<unsigned long long>(buckets_[0]),
                static_cast<unsigned long long>(buckets_[1]), static_cast<unsigned long long>(buckets_[2]),
                static_cast<unsigned long long>(buckets_[3]), static_cast<unsigned long long>(buckets_[4]),
                static_cast<unsigned long long>(buckets_[5]), Kib(maxOverBytes_));
    for (unsigned i = 0; i < phaseCount_; ++i) {
        log_->Write("MEM: vitaGL circular pool FINAL (%s): phase %s: peak %lu KiB (frame %llu), %llu frames, %llu overran\n", why, phases_[i].name,
                    Kib(phases_[i].peak.bytes), static_cast<unsigned long long>(phases_[i].peak.frame),
                    static_cast<unsigned long long>(phases_[i].frames), static_cast<unsigned long long>(phases_[i].overruns));
    }
    // The rule the owner asked for: the total pool must hold the peak frame times the number of parts, with a margin (D-176).
    const std::uint64_t needed = static_cast<std::uint64_t>(session_.bytes) * gxm_display_buffer_count;
    log_->Write("MEM: vitaGL circular pool FINAL (%s): peak x %u parts = %lu KiB; x1.5 = %lu KiB; pool now %lu KiB\n", why,
                static_cast<unsigned>(gxm_display_buffer_count), static_cast<unsigned long>(needed / 1024),
                static_cast<unsigned long>(needed * 3 / 2 / 1024), Kib(circular_data_pool_size));
    log_->Flush();
}

} // namespace render::circular_pool
