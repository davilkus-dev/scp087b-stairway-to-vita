#pragma once

// DEBUG ONLY (M3 step 3.3): lines the simulation thread wants in boot.log. platform::Log belongs to the main
// thread, so the simulation thread pushes formatted lines into this single-producer single-consumer ring and the
// render thread writes them out each frame. Fixed size, never blocks; when full a line is dropped and counted.

#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdio>

namespace debug {

class LogQueue {
  public:
    static constexpr unsigned kSlots = 64;
    static constexpr std::size_t kLineBytes = 192; // the WALK line of step 4.1b is up to about 160 characters

    // Producer (simulation thread).
    void Push(const char *format, ...) __attribute__((format(printf, 2, 3))) {
        const unsigned head = head_.load(std::memory_order_relaxed);
        if (head - tail_.load(std::memory_order_acquire) >= kSlots) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        va_list args;
        va_start(args, format);
        std::vsnprintf(lines_[head % kSlots], kLineBytes, format, args);
        va_end(args);
        head_.store(head + 1, std::memory_order_release);
    }

    // Consumer (render thread). Copies the oldest line into `out` (kLineBytes bytes); false if there is none.
    bool Pop(char *out) {
        const unsigned tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) {
            return false;
        }
        std::snprintf(out, kLineBytes, "%s", lines_[tail % kSlots]);
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    unsigned Dropped() const { return dropped_.load(std::memory_order_relaxed); }

  private:
    char lines_[kSlots][kLineBytes] = {};
    std::atomic<unsigned> head_{0};
    std::atomic<unsigned> tail_{0};
    std::atomic<unsigned> dropped_{0};
};

} // namespace debug
