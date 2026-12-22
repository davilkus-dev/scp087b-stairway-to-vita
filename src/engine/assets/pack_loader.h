#pragma once

// The loader thread (M7 step 7.4, D-156; owner, 2026-12-07: "put file reading on a separate core, separate from the frames") and its
// worker (D-194).
//
// Two threads on core 1 do a loading phase (the menu set at boot, the game set at Play, the language switch); neither draws, touches
// vitaGL or waits for a frame.
//
//   READER  does every file read of the entries, in the order of the files (ascending data offset inside each pack, packs one after the
//           other), each in requests of at most 1 MiB, the size D-134 measured best (11.8 MB/s). It does nothing else, so the card is not
//           left idle while something is computed.
//   WORKER  (below the reader's priority) takes what was read, in the same order, and does the CPU work that needs no GL: the sounds'
//           set-up (the Direct handler) and the caller's `prepare` step of a Staged entry (a mesh's vertex copies, collision tree and
//           animation box). It runs while the reader waits for the card. One entry is read from the card by the worker's handler alone: a
//           STREAMED sound (D-176), whose header the engine reads on its own handle.
//
// What is read goes two ways:
//
//   Staged  graphics (textures, meshes, fonts): the stored bytes land in a STAGING RING, a buffer of fixed size made once at Start (no
//           per-frame or per-entry heap churn). After the worker is done with an entry the render thread takes it with Poll() and releases
//           the space with Release() once it has made the GPU objects (vitaGL is the render thread's alone, hard rule 8). When the ring is
//           full the reader waits, which is the back-pressure that keeps the peak RAM at the ring's size.
//   Direct  sounds: the reader allocates the entry's final storage and reads into it; the worker hands it to the handler (the bank's
//           per-entry set-up: header checks, the mixer source). Sound work therefore stays off core 0, and off core 2, whose real-time
//           margin belongs to the audio mixer. A STREAMED sound (entry type 6) is the one exception to "reads into it": nothing is read
//           and the handler gets an empty blob; the engine reads that entry itself, a block at a time, while it plays.
//
// The hand-off is one array of slots used in order by three threads: the reader fills a slot and publishes it with a release store of the
// published count; the worker sees it with an acquire load, processes it and stores the prepared count with release; the render thread
// sees that with an acquire load, so a slot is never seen half written. The ring space of a slot is given back by a release store of the
// consumer's byte position, read with acquire by the reader before it writes there again. A Direct slot holds no ring space; Poll passes
// over it.
//
// SUSPEND / RESUME. Before every request and every handler call the threads ask the `paused` hook (the system has the app paused: PS
// button, sleep) and sleep while it says so; a request that is already running finishes. Nothing the render thread owns is touched by
// them, so a paused render thread (no frames while paused) leaves the queue as it is and the reader stops at the full ring at the latest.
//
// ONE implementation (D-015): this replaces the read pump of M6 step 6.6 (platform::SetReadPump), which called back into the frame
// loop from inside the reads. Plain C++ apart from platform::Thread; no Vita header here (layering rule 8).

#include "engine/assets/pack.h"
#include "platform/thread.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace assets {

enum class JobKind : std::uint8_t { Staged, Direct };

// One entry to read. The caller keeps the packs open and the job list alive until Join (the loader reads through the pack's own reader;
// nothing else may read from those packs meanwhile).
struct LoadJob {
    Pack *pack = nullptr;
    std::uint32_t entry = 0;
    std::uint32_t set = 0; // the caller's number for the pack (the pack id of docs/ASSETS.md)
    JobKind kind = JobKind::Staged;
};

// Bit n of a type mask is entry type n (0 raw, 1 texture, 2 pcm, 3 ogg, 4 mesh, 5 font, 6 ogg_stream).
constexpr std::uint32_t TypeBit(std::uint8_t type) {
    return 1u << type;
}
constexpr std::uint32_t kGraphicsTypes = TypeBit(1) | TypeBit(4) | TypeBit(5);
constexpr std::uint8_t kTypeOggStream = 6; // D-176: an Ogg the engine streams from the pack while it plays; the loader reads none of it
constexpr std::uint32_t kSoundTypes = TypeBit(2) | TypeBit(3) | TypeBit(kTypeOggStream);
constexpr unsigned kTypeSlots = 7; // the per-type counters below

// Appends the entries of `pack` whose type is in `stagedTypes` (kind Staged) or `directTypes` (kind Direct), in the order of their data
// in the file. The pack must be open.
void AppendJobs(std::vector<LoadJob> &jobs, Pack &pack, std::uint32_t set, std::uint32_t stagedTypes, std::uint32_t directTypes);

// The hand-over of a Direct entry: `blob` holds the entry's stored bytes (job.pack->At(job.entry)->dataSize of them) and
// is the handler's to keep or free (a streamed entry, kTypeOggStream: `blob` is empty, nothing was read). Returns nullptr, or a short text that says why the load must stop. Called on the worker thread.
using DirectHandler = const char *(*)(void *user, const LoadJob &job, std::unique_ptr<std::uint8_t[]> blob);
// The CPU part of a Staged entry that needs no GL, before the render thread gets it. `jobIndex` is the job's place in the list given to
// Start; `data` stays valid until the render thread releases the entry. What it makes is the caller's to keep (the hand-off to the
// render thread orders its writes before the render thread's reads). Returns nullptr, or why the load must stop. Called on the worker.
using PrepareFn = const char *(*)(void *user, std::uint32_t jobIndex, const LoadJob &job, const std::uint8_t *data, std::uint32_t size);
// The system has the app paused (checked before every request, on the loader thread).
using PausedFn = bool (*)(void *user);

struct LoaderOptions {
    std::size_t stagingBytes = 8u << 20; // the ring; at least twice the largest Staged entry (rounded up to 4 KiB), else Start fails
    int core = 1;
    PausedFn paused = nullptr;
    DirectHandler direct = nullptr; // required when a job is Direct
    void *user = nullptr;           // for `paused` and `direct`
    PrepareFn prepare = nullptr;    // optional
    void *prepareUser = nullptr;
};

struct LoaderStats {
    std::uint32_t entries[kTypeSlots] = {};    // by entry type (a streamed entry counts here and reads nothing)
    std::uint64_t bytes[kTypeSlots] = {};      // stored bytes read
    std::uint64_t readMicros[kTypeSlots] = {}; // time inside the read requests only (no waiting, no handler)
    std::uint64_t stagedBytes = 0;      // all Staged bytes read
    std::uint64_t directBytes = 0;      // all Direct bytes read
    std::uint64_t handlerMicros = 0;    // the worker's time in the Direct handler (the sounds' set-up)
    std::uint64_t prepareMicros = 0;    // the worker's time in the prepare step (meshes)
    std::uint64_t ringWaitMicros = 0;   // the reader waited for ring space or a queue slot (the render thread or the worker was slower)
    std::uint64_t pausedMicros = 0;     // the reader waited for the system's pause
    std::uint64_t readerMicros = 0;     // thread start to the reader's last entry
    std::uint64_t totalMicros = 0;      // thread start to the worker's last entry
    std::size_t ringBytes = 0;          // the ring's size
    std::size_t ringPeakBytes = 0;      // the most of it that was in use at once (padding included)
};

class PackLoader {
  public:
    static constexpr std::uint32_t kQueueSlots = 256;

    PackLoader() = default;
    ~PackLoader();
    PackLoader(const PackLoader &) = delete;
    PackLoader &operator=(const PackLoader &) = delete;

    // Makes the ring and starts the threads. `jobs` must stay valid, unchanged, until Join. False (with Error() set) if a Staged entry
    // cannot fit the ring, the ring cannot be made or the thread does not start; nothing runs then.
    bool Start(const LoaderOptions &options, const std::vector<LoadJob> &jobs);

    // --- render thread -------------------------------------------------------------------------------------------------
    struct Item {
        const LoadJob *job = nullptr;
        const std::uint8_t *data = nullptr; // the stored bytes (job.pack->At(job.entry)->dataSize), valid until Release
        std::uint32_t size = 0;
        std::uint32_t index = 0; // the job's place in the list given to Start
    };
    // The oldest Staged entry the worker is done with that has not been released, or false. Call Release before the next Poll.
    bool Poll(Item &item);
    void Release();
    // The threads have done everything (or stopped) and the render thread has released every item: nothing more will come.
    bool Drained() const;
    // False once the loader stopped on an error (a failed read, a handler that refused, no memory); Error() says what and which entry.
    bool Ok() const { return !failed_.load(std::memory_order_acquire); }
    const char *Error() const { return error_; } // valid after Ok() returned false
    // Asks the loader to stop at the next request (the render thread met a failure of its own).
    void Cancel() { cancel_.store(true, std::memory_order_release); }
    // Stored bytes the loader has read so far, Direct plus Staged (a progress number, read from any thread).
    std::uint64_t BytesRead() const { return bytesRead_.load(std::memory_order_relaxed); }
    std::uint64_t DirectBytesRead() const { return directRead_.load(std::memory_order_relaxed); }

    // Waits for the threads and frees the ring. After it the statistics are final.
    void Join();
    const LoaderStats &Stats() const { return stats_; }

  private:
    static void ThreadMain(void *self);
    static void WorkerMain(void *self);
    void Run();
    void Work();
    bool Gate(std::uint64_t *pausedMicros);
    bool ReadEntry(const LoadJob &job, std::uint8_t *destination);
    bool Reserve(std::uint32_t size, std::uint64_t &offset, std::uint64_t &end);
    void Fail(const LoadJob *job, const char *reason);

    struct Slot {
        std::uint32_t job = 0;
        std::uint32_t size = 0;
        std::uint64_t offset = 0; // into the ring
        std::uint64_t end = 0;    // the reader's monotonic byte position after this slot (the tail the release gives back)
        std::unique_ptr<std::uint8_t[]> blob; // a Direct entry's bytes, from the reader to the worker
    };
    Slot &NextSlot(std::uint32_t job);
    bool WaitForSlot();

    LoaderOptions options_;
    const std::vector<LoadJob> *jobs_ = nullptr;
    platform::Thread thread_, worker_;
    bool started_ = false;

    // the ring: block_ is the allocation, ring_ its 4 KiB-aligned start; head_ is the reader's (monotonic), tail_ the consumer's
    std::unique_ptr<std::uint8_t[]> block_;
    std::uint8_t *ring_ = nullptr;
    std::size_t capacity_ = 0;
    std::uint64_t head_ = 0;
    std::atomic<std::uint64_t> tail_{0};

    Slot slots_[kQueueSlots];
    std::atomic<std::uint32_t> published_{0};
    std::atomic<std::uint32_t> prepared_{0};
    std::atomic<std::uint32_t> released_{0};
    std::uint32_t publishedByLoader_ = 0; // the reader's own count (the atomic is stored from it)
    std::uint64_t startUs_ = 0;

    std::atomic<bool> readDone_{false};  // the reader's last write
    std::atomic<bool> finished_{false}; // the worker's last write; after it Stats() are final
    std::atomic<bool> failing_{false};  // the first thread to fail writes error_
    std::atomic<bool> failed_{false};
    std::atomic<bool> cancel_{false};
    std::atomic<std::uint64_t> bytesRead_{0}, directRead_{0};
    char error_[200] = {};
    LoaderStats stats_;
};

} // namespace assets
