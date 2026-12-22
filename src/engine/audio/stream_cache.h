#pragma once

// The read-ahead of the streamed sounds (D-187 Proposed; the streams of D-159 and D-176). The decoder on SoLoud's mixer
// thread reads RAM only; one reader thread of the mixer (mixer_soloud.cpp) does every card access. Plain C++: no
// SoLoud, no Vita headers, so that tests/test_stream_cache.py runs this very file on a host.
//
// What is in RAM for one stream:
//   * the HEAD of the entry (kStreamHeadBytes), read once at the load and never changed, shared by every voice of the
//     sound: a voice starts, and a looping voice rewinds, without the card;
//   * per voice, a RING of kStreamRingBlocks blocks that the reader keeps filled with what comes after the decoder's
//     position, continuing behind the head again when the file ends (so a loop has its data too).
//
// Threads. Each cache has one consumer at a time (the control thread while it makes a voice, then the mixer thread) and
// one producer (the reader thread). Neither ever waits for the other: the slots are published by atomic block numbers.

#include "engine/assets/pack.h"

#include <atomic>
#include <cstdint>
#include <memory>

namespace audio {

// About 7 s at 150 kbit/s, the richest track of the game: a voice whose ring is still empty (a further voice of a sound)
// outlasts 5 s without the card on the head alone.
constexpr std::uint32_t kStreamHeadBytes = 128 * 1024;
constexpr std::uint32_t kStreamBlockBytes = 32 * 1024;
// 160 KiB per voice: at least 128 KiB ahead. Less the decode reserve that is over 5 s without the card at 150 kbit/s.
constexpr unsigned kStreamRingBlocks = 5;
// The decoder runs only while this much is in RAM ahead of it (one buffer of 512 samples takes a few KiB at most);
// after running dry it waits for the larger amount, so that it does not start and stop with every block.
constexpr std::uint32_t kStreamDecodeReserve = 16 * 1024;
constexpr std::uint32_t kStreamResumeReserve = 48 * 1024;
constexpr std::uint32_t kStreamLastReserve = 4 * 1024; // enough for the one buffer that fades out
constexpr std::uint32_t kStreamRetryUs = 250000;       // after a read that failed even on a reopened pack

// What the streams' card accesses cost, added up by whoever reads. Any thread may look.
struct StreamCounters {
    std::atomic<std::uint32_t> reads{0}, readErrors{0}, reopens{0}, maxReadUs{0};
    std::atomic<std::uint64_t> bytes{0};
};

// One pack entry kept open for streaming, shared by the voices of its sound.
class StreamEntry {
  public:
    StreamEntry() = default;
    StreamEntry(const StreamEntry &) = delete;
    StreamEntry &operator=(const StreamEntry &) = delete;

    // Opens the pack on a handle of its own, finds the entry of the expected type and reads its head. The strings must
    // outlive the object. False with `error` set.
    bool Open(const char *packPath, std::uint32_t packId, const char *entryName, std::uint8_t entryType,
              const char *&error);

    // THE card access: `size` bytes at `offset` of the entry; a failed read reopens the pack once (a handle can go bad
    // across the system's sleep) and tries again. One thread at a time: the loading thread until the first cache of the
    // entry is handed to the reader, the reader thread afterwards.
    bool ReadCard(std::uint32_t offset, void *destination, std::uint32_t size, StreamCounters &own,
                  StreamCounters *total);

    bool Is(const char *packPath, const char *entryName) const;
    std::uint32_t Size() const { return size_; }
    const std::uint8_t *Head() const { return head_.get(); }
    std::uint32_t HeadBytes() const { return headBytes_; }
    std::uint64_t RamBytes() const; // the head, the object and the pack's table of contents (its strings not counted)

  private:
    bool OpenPack(const char *&error);

    assets::Pack pack_;
    const char *packPath_ = nullptr;
    const char *entryName_ = nullptr;
    std::uint32_t packId_ = 0;
    std::uint32_t index_ = assets::Pack::kNotFound;
    std::uint32_t size_ = 0;
    std::uint32_t headBytes_ = 0;
    std::uint8_t type_ = 0;
    std::unique_ptr<std::uint8_t[]> head_;
};

// One voice's view of an entry.
class StreamCache {
  public:
    StreamCache(StreamEntry &entry, StreamCounters *total);
    StreamCache(const StreamCache &) = delete;
    StreamCache &operator=(const StreamCache &) = delete;

    // --- the consumer (never touches the card, never waits) ----------------------------------------------------------
    // Copies what is in RAM from `position`; returns fewer than `bytes` at the end of the entry or where the reader has
    // not been yet.
    std::uint32_t Read(std::uint32_t position, void *destination, std::uint32_t bytes);
    // True if every byte of [position, position + bytes), cut at the end of the entry, is in RAM. Tells the reader
    // where the consumer is.
    bool Ready(std::uint32_t position, std::uint32_t bytes);
    // Where the consumer will read next: a voice has ended and the next one starts at 0.
    void Want(std::uint32_t position);

    // --- the producer (the reader thread) ----------------------------------------------------------------------------
    enum class Step { Idle, Filled, Failed };
    // Reads at most one missing block.
    Step Fill();
    // How many of the blocks it wants are in RAM without a gap, from the consumer's position; kStreamRingBlocks if
    // nothing is missing. The reader serves the lowest first.
    unsigned ReadyAhead() const;

    std::atomic<bool> playing{false};           // a voice is using this cache (it is served before the idle ones)
    std::atomic<std::uint32_t> starves{0};      // times a voice of this cache ran out of data
    std::atomic<std::uint32_t> silentFrames{0}; // silence played instead, of the CURRENT voice (source frames)
    std::atomic<std::uint32_t> silentTotal{0};  // ... of every voice of this cache
    std::atomic<bool> starving{false};          // the current voice is silent for want of data
    std::uint64_t retryAtUs = 0;                // the reader's: not before this time (after a failed read)
    StreamEntry &entry() const { return entry_; }
    StreamCounters &counters() { return counters_; }
    std::uint64_t RamBytes() const;

  private:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFu;

    std::uint32_t HeadBlocks() const;
    std::uint32_t Blocks() const;
    std::uint32_t WantedBlock(std::uint32_t need, unsigned k) const; // the k-th block the consumer will use from `need`
    unsigned WantedCount() const;
    bool Wanted(std::uint32_t block, std::uint32_t need) const;
    int Find(std::uint32_t block) const; // the slot that holds it, or -1

    StreamEntry &entry_;
    StreamCounters *total_;
    StreamCounters counters_;
    std::unique_ptr<std::uint8_t[]> ring_; // null if the head holds the whole entry
    std::atomic<std::uint32_t> need_{0};   // the block the consumer is in (never before the head's end)
    std::atomic<std::uint32_t> tag_[kStreamRingBlocks];
};

// The reader's list: every cache, served one block at a time, the most urgent first.
class StreamReader {
  public:
    static constexpr unsigned kMaxCaches = 64; // ten game streams of four voices each and the two music voices fit

    // Any thread. The cache must stay alive until the reader thread has ended. False if the list is full.
    bool Add(StreamCache *cache);
    // Reader thread: reads one block for the most urgent cache. False if there is nothing to do now.
    bool Pump();
    // Any thread: the run-dry times and the silent source frames of every cache together.
    void Totals(std::uint32_t &starves, std::uint64_t &silentFrames) const;

  private:
    std::atomic<unsigned> count_{0};
    std::atomic<StreamCache *> caches_[kMaxCaches] = {};
};

} // namespace audio
