#include "spill_check.h"

#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <vitaGL.h>

#include <cinttypes>
#include <cstdio>

namespace render::spill_check {
namespace {

platform::Log *log_ = nullptr;
unsigned count_ = 0;
// Tolerances of CheckLoad. The CDRAM pool may lose MORE than the estimate (allocator rounding, textures' alignment) but never less: less
// means something went to another place. The RAM and phycont pools hold vitaGL's own tables; a load does not grow them beyond this.
constexpr std::uint64_t kCdramUnderTolerance = 1024 * 1024;
constexpr std::uint64_t kOtherPoolGrowthTolerance = 1024 * 1024;

[[noreturn]] void Stop() {
    if (log_ != nullptr) {
        log_->Write("SPILL: FATAL: a debug build stops here (Debug build type: a spill out of CDRAM is a bug to fix, plan 11). Release "
                    "builds only log it.\n");
        log_->Sync(); // the log may be a deferred one (D-187): in the file before the process ends
    }
    platform::ExitApp();
}

void Report(const char *text, const char *what) {
    ++count_;
    if (log_ != nullptr) {
        log_->Write("SPILL: %s: %s\n", what, text);
        log_->Flush();
    }
    if (Fatal()) {
        Stop();
    }
}

} // namespace

void Init(platform::Log &log) {
    log_ = &log;
    count_ = 0;
    log.Write("SPILL: the check is on (%s)\n",
              Fatal() ? "debug build: a spill out of CDRAM is fatal" : "release build: a spill out of CDRAM is logged, not fatal");
    log.Flush();
}

bool Fatal() {
#ifdef NDEBUG
    return false;
#else
    return true;
#endif
}

void CheckBoundTexture(const char *what) {
    const platform::MemoryKind kind = platform::KindOfAddress(vglGetTexDataPointer(GL_TEXTURE_2D));
    if (kind == platform::MemoryKind::Cdram || kind == platform::MemoryKind::Unknown) {
        // Unknown: the query failed (never seen); not counted as a spill, logged once so that it is not silent.
        static bool unknownLogged = false;
        if (kind == platform::MemoryKind::Unknown && !unknownLogged && log_ != nullptr) {
            unknownLogged = true;
            log_->Write("SPILL: note: the kernel could not tell the memory kind of a texture's data (%s); the check cannot see it\n", what);
        }
        return;
    }
    char text[96];
    std::snprintf(text, sizeof text, "texture data is in %s, not in CDRAM (the CDRAM pool could not serve it)", platform::MemoryKindName(kind));
    Report(text, what);
}

void CheckLoad(const char *what, std::uint64_t expectedGpuBytes, const MemorySnapshot &before, const MemorySnapshot &after) {
    const auto lost = [](std::size_t was, std::size_t is) -> std::uint64_t { return was > is ? was - is : 0; };
    const std::uint64_t cdram = lost(before.vglVram, after.vglVram);
    const std::uint64_t ram = lost(before.vglRam, after.vglRam);
    const std::uint64_t phycont = lost(before.vglPhycont, after.vglPhycont);
    const std::uint64_t dialog = lost(before.vglBudget, after.vglBudget);
    char text[200];
    if (ram + phycont + dialog > kOtherPoolGrowthTolerance) {
        std::snprintf(text, sizeof text, "a load grew vitaGL's RAM pool by %" PRIu64 " KiB, phycont by %" PRIu64 " KiB, dialog pool by %" PRIu64
                                         " KiB (CDRAM pool %" PRIu64 " KiB): objects were placed outside CDRAM",
                      ram >> 10, phycont >> 10, dialog >> 10, cdram >> 10);
        Report(text, what);
    }
    if (cdram + kCdramUnderTolerance < expectedGpuBytes) {
        std::snprintf(text, sizeof text, "the CDRAM pool lost %" PRIu64 " KiB but the load made about %" PRIu64
                                         " KiB: part of it is not in CDRAM",
                      cdram >> 10, expectedGpuBytes >> 10);
        Report(text, what);
    }
}

void PoolBelowMargin(const char *pool, std::size_t freeBytes, std::size_t marginBytes) {
    char text[120];
    std::snprintf(text, sizeof text, "%s has %lu KiB free, below its safety margin of %lu KiB", pool, static_cast<unsigned long>(freeBytes >> 10),
                  static_cast<unsigned long>(marginBytes >> 10));
    Report(text, "pool margin");
}

unsigned Count() {
    return count_;
}

} // namespace render::spill_check
