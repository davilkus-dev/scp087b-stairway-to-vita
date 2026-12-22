#include "platform/io_watch.h"

#include "platform/runtime.h"

#include <psp2/kernel/threadmgr.h>

#include <atomic>
#include <cstring>
#include <mutex>

namespace platform {
namespace {

constexpr unsigned kKept = 8;

std::mutex gLock; // held only to copy a record
SlowFileAccess gAccesses[kKept];
unsigned gFirst = 0, gCount = 0;
std::atomic<std::uint32_t> gLongest{0}, gLost{0};
std::atomic<std::uint32_t> gTotalCount{0}, gTotalBytes{0}, gTotalMicros{0};

void CopyTail(char *out, std::size_t capacity, const char *text) {
    const std::size_t length = std::strlen(text);
    std::strncpy(out, text + (length >= capacity ? length - (capacity - 1) : 0), capacity - 1);
    out[capacity - 1] = '\0';
}

} // namespace

void NoteFileAccess(const char *operation, const char *path, std::uint32_t bytes, std::uint64_t startUs) {
    const std::uint64_t now = MonotonicMicros();
    const std::uint32_t micros = static_cast<std::uint32_t>(now - startUs);
    gTotalCount.fetch_add(1, std::memory_order_relaxed);
    gTotalBytes.fetch_add(bytes, std::memory_order_relaxed);
    gTotalMicros.fetch_add(micros, std::memory_order_relaxed);
    if (micros > gLongest.load(std::memory_order_relaxed)) {
        gLongest.store(micros, std::memory_order_relaxed);
    }
    if (micros <= kSlowFileUs) {
        return;
    }
    SlowFileAccess access{};
    access.operation = operation;
    access.bytes = bytes;
    access.micros = micros;
    access.endUs = now;
    CopyTail(access.path, sizeof(access.path), path);
    SceKernelThreadInfo info{};
    info.size = sizeof(info);
    CopyTail(access.thread, sizeof(access.thread),
             sceKernelGetThreadInfo(sceKernelGetThreadId(), &info) >= 0 ? info.name : "?");
    const std::lock_guard<std::mutex> lock(gLock);
    if (gCount == kKept) {
        gLost.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    gAccesses[(gFirst + gCount) % kKept] = access;
    ++gCount;
}

bool TakeSlowFileAccess(SlowFileAccess &out) {
    const std::lock_guard<std::mutex> lock(gLock);
    if (gCount == 0) {
        return false;
    }
    out = gAccesses[gFirst];
    gFirst = (gFirst + 1) % kKept;
    --gCount;
    return true;
}

FileAccessTotals ReadFileAccessTotals() {
    FileAccessTotals totals;
    totals.count = gTotalCount.load(std::memory_order_relaxed);
    totals.bytes = gTotalBytes.load(std::memory_order_relaxed);
    totals.micros = gTotalMicros.load(std::memory_order_relaxed);
    return totals;
}

std::uint32_t TakeLongestFileAccessUs() {
    return gLongest.exchange(0, std::memory_order_relaxed);
}

std::uint32_t TakeLostSlowAccesses() {
    return gLost.exchange(0, std::memory_order_relaxed);
}

} // namespace platform
