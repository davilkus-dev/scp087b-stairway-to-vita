#include "memory_monitor.h"

#include "engine/render/circular_pool.h"
#include "engine/render/gpu_memory.h"
#include "engine/render/spill_check.h"
#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <vitaGL.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace render::memory_monitor {
namespace {

constexpr std::uint64_t kSampleIntervalUs = 1000000;      // low-water sampling
constexpr std::uint64_t kPlayLineIntervalUs = 30000000;   // the line every 30 s of play
constexpr std::size_t kVramMargin = 8u * 1024 * 1024;     // vitaGL CDRAM pool: below this free the check reports (D-157 item 4)
constexpr std::size_t kRamMargin = 6u * 1024 * 1024;      // vitaGL RAM pool
constexpr std::uint32_t kKernelUserMargin = 6u * 1024 * 1024; // the system and the C heap need this much user memory free
constexpr unsigned kRequestSlots = 8;
constexpr unsigned kLabelBytes = 64;

enum Pool : unsigned { kVram, kRam, kPhycont, kDialog, kPools };
constexpr vglMemType kPoolType[kPools] = {VGL_MEM_VRAM, VGL_MEM_RAM, VGL_MEM_PHYCONT, VGL_MEM_BUDGET};
constexpr const char *kPoolName[kPools] = {"vitaGL CDRAM pool", "vitaGL RAM pool", "vitaGL phycont pool", "vitaGL dialog pool"};

struct Sample {
    std::size_t total[kPools] = {};
    std::size_t free[kPools] = {};
    platform::FreeMemory kernel;
    platform::HeapUse heap;
};

struct Lows {
    std::size_t free[kPools];
    std::uint32_t kernelUser, kernelCdram, kernelPhycont;
    std::uint32_t heapInUse;
    bool any = false;
};

platform::Log *log_ = nullptr;
Lows overall_;
Lows window_;
unsigned points_ = 0;
std::uint64_t nextSampleUs_ = 0;
std::uint64_t playStartUs_ = 0;
unsigned playLines_ = 0;
bool wasPlaying_ = false;
bool marginReported_[kPools + 1] = {};

struct Request_ {
    char label[kLabelBytes];
};
Request_ requests_[kRequestSlots];
unsigned requestCount_ = 0;
unsigned requestDropped_ = 0;
std::atomic_flag requestLock_ = ATOMIC_FLAG_INIT;

void Lock() {
    while (requestLock_.test_and_set(std::memory_order_acquire)) {
    }
}
void Unlock() {
    requestLock_.clear(std::memory_order_release);
}

unsigned long Kib(std::size_t bytes) {
    return static_cast<unsigned long>(bytes / 1024);
}

Sample Take() {
    Sample s;
    for (unsigned p = 0; p < kPools; ++p) {
        s.total[p] = vglMemTotal(kPoolType[p]);
        s.free[p] = vglMemFree(kPoolType[p]);
    }
    s.kernel = platform::QueryFreeMemory();
    s.heap = platform::QueryHeapUse();
    return s;
}

void Fold(Lows &lows, const Sample &s) {
    if (!lows.any) {
        for (unsigned p = 0; p < kPools; ++p) {
            lows.free[p] = s.free[p];
        }
        lows.kernelUser = s.kernel.user;
        lows.kernelCdram = s.kernel.cdram;
        lows.kernelPhycont = s.kernel.phycont;
        lows.heapInUse = s.heap.inUse;
        lows.any = true;
        return;
    }
    for (unsigned p = 0; p < kPools; ++p) {
        lows.free[p] = std::min(lows.free[p], s.free[p]);
    }
    if (s.kernel.valid) {
        lows.kernelUser = std::min(lows.kernelUser, s.kernel.user);
        lows.kernelCdram = std::min(lows.kernelCdram, s.kernel.cdram);
        lows.kernelPhycont = std::min(lows.kernelPhycont, s.kernel.phycont);
    }
    lows.heapInUse = std::max(lows.heapInUse, s.heap.inUse);
}

// The safety margins (plan 23 "CDRAM spill check"). Each is reported once. The phycont and dialog pools are only landing places of
// vitaGL's fallback chain here (the phycont pool is a few MiB, the dialog pool is empty): any use of them is a spill.
void CheckMargins(const Sample &s) {
    const auto once = [](unsigned index) {
        if (marginReported_[index]) {
            return false;
        }
        marginReported_[index] = true;
        return true;
    };
    if (s.total[kVram] != 0 && s.free[kVram] < kVramMargin && once(kVram)) {
        spill_check::PoolBelowMargin(kPoolName[kVram], s.free[kVram], kVramMargin);
    }
    if (s.total[kRam] != 0 && s.free[kRam] < kRamMargin && once(kRam)) {
        spill_check::PoolBelowMargin(kPoolName[kRam], s.free[kRam], kRamMargin);
    }
    for (unsigned p : {static_cast<unsigned>(kPhycont), static_cast<unsigned>(kDialog)}) {
        if (s.total[p] != 0 && s.free[p] + 64 * 1024 < s.total[p] && once(p)) { // 64 KiB: the allocator's own bookkeeping
            spill_check::PoolBelowMargin(kPoolName[p], s.free[p], s.total[p]);
        }
    }
    if (s.kernel.valid && s.kernel.user < kKernelUserMargin && once(kPools)) {
        spill_check::PoolBelowMargin("the kernel's free user memory", s.kernel.user, kKernelUserMargin);
    }
}

void WriteLine(const char *label, const Sample &s) {
    log_->Write("MEM: %s | vitaGL used/total KiB: vram %lu/%lu ram %lu/%lu phycont %lu/%lu dialog %lu/%lu | kernel free KiB: user %lu cdram %lu "
                "phycont %lu%s | C heap KiB: in use %lu, owned %lu\n",
                label, Kib(s.total[kVram] - std::min(s.total[kVram], s.free[kVram])), Kib(s.total[kVram]),
                Kib(s.total[kRam] - std::min(s.total[kRam], s.free[kRam])), Kib(s.total[kRam]),
                Kib(s.total[kPhycont] - std::min(s.total[kPhycont], s.free[kPhycont])), Kib(s.total[kPhycont]),
                Kib(s.total[kDialog] - std::min(s.total[kDialog], s.free[kDialog])), Kib(s.total[kDialog]), Kib(s.kernel.user), Kib(s.kernel.cdram),
                Kib(s.kernel.phycont), s.kernel.valid ? "" : " (unavailable)", Kib(s.heap.inUse), Kib(s.heap.arena));
}

void WriteLows(const char *prefix, const Lows &l) {
    log_->Write("%s lowest free KiB: vitaGL vram %lu ram %lu phycont %lu dialog %lu | kernel user %lu cdram %lu phycont %lu | C heap in use peak %lu\n",
                prefix, Kib(l.free[kVram]), Kib(l.free[kRam]), Kib(l.free[kPhycont]), Kib(l.free[kDialog]), Kib(l.kernelUser), Kib(l.kernelCdram),
                Kib(l.kernelPhycont), Kib(l.heapInUse));
}

} // namespace

void Init(platform::Log &log) {
    log_ = &log;
    overall_ = Lows{};
    window_ = Lows{};
    points_ = 0;
    nextSampleUs_ = platform::MonotonicMicros() + kSampleIntervalUs;
    spill_check::Init(log);
    circular_pool::Init(log); // D-176: the circular pool's geometry, and its peak per frame from here on
    Point("vitaGL initialised (boot)");
}

void Point(const char *label) {
    if (log_ == nullptr) {
        return;
    }
    const Sample s = Take();
    ++points_;
    Fold(overall_, s);
    Fold(window_, s);
    WriteLine(label, s);
    CheckMargins(s);
    log_->Flush();
}

void Request(const char *label) {
    Lock();
    if (requestCount_ < kRequestSlots) {
        std::strncpy(requests_[requestCount_].label, label, kLabelBytes - 1);
        requests_[requestCount_].label[kLabelBytes - 1] = '\0';
        ++requestCount_;
    } else {
        ++requestDropped_;
    }
    Unlock();
}

void Service(bool playing) {
    if (log_ == nullptr) {
        return;
    }
    Request_ taken[kRequestSlots];
    unsigned takenCount = 0;
    Lock();
    takenCount = requestCount_;
    std::memcpy(taken, requests_, sizeof(Request_) * takenCount);
    requestCount_ = 0;
    Unlock();
    for (unsigned i = 0; i < takenCount; ++i) {
        Point(taken[i].label);
    }

    circular_pool::Service(); // D-176: the line of the last minute
    const std::uint64_t now = platform::MonotonicMicros();
    if (now >= nextSampleUs_) {
        nextSampleUs_ = now + kSampleIntervalUs;
        const Sample s = Take();
        Fold(overall_, s);
        Fold(window_, s);
        CheckMargins(s);
        if (playing) {
            if (!wasPlaying_) {
                playStartUs_ = now;
                playLines_ = 0;
                window_ = Lows{};
                Fold(window_, s);
            } else if (now - playStartUs_ >= kPlayLineIntervalUs * (playLines_ + 1)) {
                ++playLines_;
                char label[kLabelBytes];
                std::snprintf(label, sizeof label, "play +%u s", playLines_ * 30);
                WriteLine(label, s);
                WriteLows("MEM: play window", window_);
                window_ = Lows{};
                Fold(window_, s);
                log_->Flush();
            }
        }
        wasPlaying_ = playing;
    }
}

void Summary(const char *why) {
    if (log_ == nullptr) {
        return;
    }
    const Sample s = Take();
    Fold(overall_, s);
    char prefix[kLabelBytes + 24];
    std::snprintf(prefix, sizeof prefix, "MEM: SUMMARY (%s):", why);
    WriteLows(prefix, overall_);
    log_->Write("MEM: SUMMARY (%s): %u points, %u requests dropped, %u spill checks failed\n", why, points_, requestDropped_,
                spill_check::Count());
    circular_pool::Summary(why); // D-176
    log_->Flush();
}

} // namespace render::memory_monitor
