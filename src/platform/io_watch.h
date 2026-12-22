#pragma once

// D-187: which file accesses were slow, on which thread. The platform's file users report every access with its start
// time; one over kSlowFileUs is kept, and the simulation thread writes it to platform.log later (no thread that reads
// the card writes about it itself). Plain C++ interface; any thread may report, one thread takes.

#include <cstdint>

namespace platform {

constexpr std::uint32_t kSlowFileUs = 100000; // 100 ms

struct SlowFileAccess {
    char thread[32];
    char path[48];
    const char *operation; // "open", "read", "write"
    std::uint32_t bytes;
    std::uint32_t micros;
    std::uint64_t endUs; // the clock of MonotonicMicros when it returned
};

// Call when the access has returned. `path`'s last 47 characters are kept.
void NoteFileAccess(const char *operation, const char *path, std::uint32_t bytes, std::uint64_t startUs);
// The oldest slow access not taken yet; false if none.
bool TakeSlowFileAccess(SlowFileAccess &out);
// Every access since the start, of every thread: how many, their bytes and their time. Read twice, the difference says what the card
// did in between (the counters wrap; the difference stays right).
struct FileAccessTotals {
    std::uint32_t count = 0, bytes = 0, micros = 0;
};
FileAccessTotals ReadFileAccessTotals();
// The longest access since the last call, and how many slow ones found no place in the list.
std::uint32_t TakeLongestFileAccessUs();
std::uint32_t TakeLostSlowAccesses();

} // namespace platform
