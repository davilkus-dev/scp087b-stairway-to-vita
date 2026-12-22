#include "engine/assets/pack_loader.h"

#include "platform/file_reader.h"
#include "platform/runtime.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace assets {
namespace {

constexpr std::size_t kAlign = 4096;
constexpr std::uint32_t kPausePollUs = 10000;
constexpr std::uint32_t kWaitPollUs = 1000;

std::size_t RoundUp(std::size_t bytes) {
    return (bytes + kAlign - 1) / kAlign * kAlign;
}

unsigned TypeSlot(std::uint8_t type) {
    return type < kTypeSlots ? type : 0;
}

// engine/assets has no <cstdio> (the module does no stdio, tests/test_loader_port.py): error texts are put together by hand.
class TextBuilder {
  public:
    TextBuilder(char *buffer, std::size_t capacity) : buffer_(buffer), capacity_(capacity) { buffer_[0] = '\0'; }
    TextBuilder &Add(const char *text, std::size_t count) {
        for (std::size_t i = 0; i < count && length_ + 1 < capacity_; ++i) {
            buffer_[length_++] = text[i];
        }
        buffer_[length_] = '\0';
        return *this;
    }
    TextBuilder &Add(const char *text) { return Add(text, std::strlen(text)); }
    TextBuilder &Add(unsigned number) {
        char digits[12];
        unsigned n = 0;
        do {
            digits[n++] = static_cast<char>('0' + number % 10);
            number /= 10;
        } while (number != 0);
        while (n != 0) {
            Add(&digits[--n], 1);
        }
        return *this;
    }

  private:
    char *buffer_;
    std::size_t capacity_;
    std::size_t length_ = 0;
};

} // namespace

void AppendJobs(std::vector<LoadJob> &jobs, Pack &pack, std::uint32_t set, std::uint32_t stagedTypes, std::uint32_t directTypes) {
    const std::size_t first = jobs.size();
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        const std::uint8_t type = pack.At(i)->type;
        const std::uint32_t bit = type < 32 ? TypeBit(type) : 0u;
        if ((bit & (stagedTypes | directTypes)) == 0) {
            continue;
        }
        LoadJob job;
        job.pack = &pack;
        job.entry = i;
        job.set = set;
        job.kind = (bit & stagedTypes) != 0 ? JobKind::Staged : JobKind::Direct;
        jobs.push_back(job);
    }
    // The order of the data in the file, so that the loader's reads are one sequential pass (the table is sorted by name; the writer
    // normally lays the data out in the same order, then nothing moves).
    std::stable_sort(jobs.begin() + static_cast<std::ptrdiff_t>(first), jobs.end(), [](const LoadJob &a, const LoadJob &b) {
        return a.pack->At(a.entry)->dataOffset < b.pack->At(b.entry)->dataOffset;
    });
}

PackLoader::~PackLoader() {
    Cancel();
    Join();
}

bool PackLoader::Start(const LoaderOptions &options, const std::vector<LoadJob> &jobs) {
    options_ = options;
    jobs_ = &jobs;
    stats_ = LoaderStats{};
    head_ = 0;
    tail_.store(0);
    published_.store(0);
    prepared_.store(0);
    released_.store(0);
    publishedByLoader_ = 0;
    readDone_.store(false);
    finished_.store(false);
    failing_.store(false);
    failed_.store(false);
    cancel_.store(false);
    bytesRead_.store(0);
    directRead_.store(0);
    error_[0] = '\0';

    std::size_t largest = 0;
    bool anyDirect = false;
    for (const LoadJob &job : jobs) {
        const std::size_t size = job.pack->At(job.entry)->dataSize;
        if (job.kind == JobKind::Staged) {
            largest = std::max(largest, RoundUp(size == 0 ? 1 : size));
        } else {
            anyDirect = true;
        }
    }
    if (anyDirect && options_.direct == nullptr) {
        TextBuilder(error_, sizeof(error_)).Add("a Direct entry and no handler");
        failed_.store(true);
        return false;
    }
    capacity_ = std::max<std::size_t>(options_.stagingBytes / kAlign * kAlign, kAlign);
    // Twice the largest entry: an entry that does not fit before the ring's end is placed at its start, and the padding it leaves must never
    // make an EMPTY ring too small for it (the padding is less than the entry, so twice the entry always fits).
    if (2 * largest > capacity_) {
        TextBuilder(error_, sizeof(error_)).Add("the staging ring is smaller than twice the largest entry (").Add(static_cast<unsigned>(largest >> 10)).Add(" KiB)");
        failed_.store(true);
        return false;
    }
    block_.reset(new (std::nothrow) std::uint8_t[capacity_ + kAlign]);
    if (!block_) {
        TextBuilder(error_, sizeof(error_)).Add("no memory for the staging ring of ").Add(static_cast<unsigned>(capacity_ >> 10)).Add(" KiB");
        failed_.store(true);
        return false;
    }
    const std::uintptr_t raw = reinterpret_cast<std::uintptr_t>(block_.get());
    ring_ = reinterpret_cast<std::uint8_t *>((raw + kAlign - 1) / kAlign * kAlign);
    stats_.ringBytes = capacity_;

    startUs_ = platform::MonotonicMicros();
    // The worker first: it only waits until the reader publishes.
    if (!worker_.StartBackground("pack_worker", options_.core, &PackLoader::WorkerMain, this) ||
        !thread_.Start("pack_loader", options_.core, &PackLoader::ThreadMain, this)) {
        TextBuilder(error_, sizeof(error_)).Add("a loader thread did not start");
        failed_.store(true);
        cancel_.store(true);
        readDone_.store(true);
        worker_.Join();
        block_.reset();
        ring_ = nullptr;
        return false;
    }
    started_ = true;
    return true;
}

void PackLoader::Join() {
    if (started_) {
        thread_.Join();
        worker_.Join();
        started_ = false;
    }
    for (Slot &slot : slots_) {
        slot.blob.reset(); // a cancelled load: entries nobody took
    }
    block_.reset();
    ring_ = nullptr;
}

void PackLoader::ThreadMain(void *self) {
    static_cast<PackLoader *>(self)->Run();
}

void PackLoader::WorkerMain(void *self) {
    static_cast<PackLoader *>(self)->Work();
}

// --- the render thread's side ----------------------------------------------------------------------------------------------------

bool PackLoader::Poll(Item &item) {
    for (;;) {
        const std::uint32_t released = released_.load(std::memory_order_relaxed); // only this thread writes it
        if (released == prepared_.load(std::memory_order_acquire)) {
            return false;
        }
        const Slot &slot = slots_[released % kQueueSlots];
        const LoadJob &job = (*jobs_)[slot.job];
        if (job.kind == JobKind::Direct) { // the worker had it; no ring space of its own
            Release();
            continue;
        }
        item.job = &job;
        item.data = ring_ + slot.offset;
        item.size = slot.size;
        item.index = slot.job;
        return true;
    }
}

void PackLoader::Release() {
    const std::uint32_t released = released_.load(std::memory_order_relaxed);
    tail_.store(slots_[released % kQueueSlots].end, std::memory_order_release);
    released_.store(released + 1, std::memory_order_release);
}

bool PackLoader::Drained() const {
    return finished_.load(std::memory_order_acquire) &&
           released_.load(std::memory_order_acquire) == published_.load(std::memory_order_acquire);
}

// --- the loader's two threads ---------------------------------------------------------------------------------------------------

void PackLoader::Fail(const LoadJob *job, const char *reason) {
    if (failing_.exchange(true, std::memory_order_acq_rel)) {
        return; // the other thread failed first
    }
    if (job != nullptr) {
        const Name name = job->pack->PathOf(*job->pack->At(job->entry));
        TextBuilder(error_, sizeof(error_)).Add(name.data, name.length).Add(" (pack ").Add(job->set).Add("): ").Add(reason);
    } else {
        TextBuilder(error_, sizeof(error_)).Add(reason);
    }
    failed_.store(true, std::memory_order_release);
    cancel_.store(true, std::memory_order_release);
}

// True to go on; false when the load was cancelled. Waits while the system has the app paused.
bool PackLoader::Gate(std::uint64_t *pausedMicros) {
    if (cancel_.load(std::memory_order_acquire)) {
        return false;
    }
    if (options_.paused != nullptr && options_.paused(options_.user)) {
        const std::uint64_t from = platform::MonotonicMicros();
        while (options_.paused(options_.user)) {
            if (cancel_.load(std::memory_order_acquire)) {
                return false;
            }
            platform::SleepMicros(kPausePollUs);
        }
        if (pausedMicros != nullptr) {
            *pausedMicros += platform::MonotonicMicros() - from;
        }
    }
    return true;
}

// Reads the entry's stored bytes into `destination`, one request of at most 1 MiB at a time (the size of D-134), asking the pause
// state before each. The time of the requests alone is added to the entry type's read time.
bool PackLoader::ReadEntry(const LoadJob &job, std::uint8_t *destination) {
    const Entry &entry = *job.pack->At(job.entry);
    const unsigned slot = TypeSlot(entry.type);
    std::uint32_t done = 0;
    while (done < entry.dataSize) {
        if (!Gate(&stats_.pausedMicros)) {
            return false;
        }
        const std::uint32_t chunk = static_cast<std::uint32_t>(
            std::min<std::size_t>(entry.dataSize - done, platform::FileReader::kRequestBytes));
        const std::uint64_t from = platform::MonotonicMicros();
        const Status status = job.pack->ReadPart(job.entry, done, destination + done, chunk);
        stats_.readMicros[slot] += platform::MonotonicMicros() - from;
        if (status != Status::Ok) {
            Fail(&job, StatusText(status));
            return false;
        }
        done += chunk;
        bytesRead_.fetch_add(chunk, std::memory_order_relaxed);
    }
    stats_.bytes[slot] += entry.dataSize;
    ++stats_.entries[slot];
    return true;
}

// Waits until the ring has room for `size` bytes in one piece and the queue has a free slot. offset: where the bytes go; end: the
// monotonic position after them (padding to the ring's end included when the piece would wrap).
bool PackLoader::Reserve(std::uint32_t size, std::uint64_t &offset, std::uint64_t &end) {
    const std::size_t rounded = RoundUp(size == 0 ? 1 : size);
    bool waited = false;
    std::uint64_t from = 0;
    for (;;) {
        if (cancel_.load(std::memory_order_acquire)) {
            return false;
        }
        const std::uint64_t tail = tail_.load(std::memory_order_acquire);
        const std::uint64_t position = head_ % capacity_;
        const std::uint64_t pad = position + rounded > capacity_ ? capacity_ - position : 0;
        const std::uint64_t need = pad + rounded;
        const std::uint64_t used = head_ - tail;
        const std::uint32_t queued = publishedByLoader_ - released_.load(std::memory_order_acquire);
        // a slot is free again when the render thread released it, which it does only after the worker was done with it
        if (capacity_ - used >= need && queued < kQueueSlots) {
            offset = pad != 0 ? 0 : position;
            end = head_ + need;
            stats_.ringPeakBytes = std::max<std::size_t>(stats_.ringPeakBytes, static_cast<std::size_t>(end - tail));
            if (waited) {
                stats_.ringWaitMicros += platform::MonotonicMicros() - from;
            }
            return true;
        }
        if (!waited) {
            waited = true;
            from = platform::MonotonicMicros();
        }
        platform::SleepMicros(kWaitPollUs);
    }
}

// Waits for a free queue slot (a Direct entry needs no ring space). False when the load was cancelled.
bool PackLoader::WaitForSlot() {
    bool waited = false;
    std::uint64_t from = 0;
    while (publishedByLoader_ - released_.load(std::memory_order_acquire) >= kQueueSlots) {
        if (cancel_.load(std::memory_order_acquire)) {
            return false;
        }
        if (!waited) {
            waited = true;
            from = platform::MonotonicMicros();
        }
        platform::SleepMicros(kWaitPollUs);
    }
    if (waited) {
        stats_.ringWaitMicros += platform::MonotonicMicros() - from;
    }
    return true;
}

// The slot the reader publishes next, emptied of what its last use left but with the reader's position (no ring space taken yet).
PackLoader::Slot &PackLoader::NextSlot(std::uint32_t job) {
    Slot &slot = slots_[publishedByLoader_ % kQueueSlots];
    slot.job = job;
    slot.size = 0;
    slot.offset = 0;
    slot.end = head_;
    slot.blob.reset();
    return slot;
}

void PackLoader::Run() {
    const std::vector<LoadJob> &jobs = *jobs_;
    for (std::uint32_t index = 0; index < jobs.size(); ++index) {
        const LoadJob &job = jobs[index];
        const Entry &entry = *job.pack->At(job.entry);
        if (job.kind == JobKind::Staged) {
            std::uint64_t offset = 0, end = 0;
            if (!Reserve(entry.dataSize, offset, end) || !ReadEntry(job, ring_ + offset)) {
                break;
            }
            Slot &slot = NextSlot(index);
            slot.size = entry.dataSize;
            slot.offset = offset;
            slot.end = end;
            head_ = end;
            stats_.stagedBytes += entry.dataSize;
        } else {
            std::unique_ptr<std::uint8_t[]> blob;
            if (entry.type == kTypeOggStream) {
                // D-176: a streamed sound is not read here; the handler makes its mixer source (the engine opens the entry on its
                // own handle).
                ++stats_.entries[TypeSlot(entry.type)];
            } else {
                blob.reset(new (std::nothrow) std::uint8_t[entry.dataSize == 0 ? 1 : entry.dataSize]);
                if (!blob) {
                    Fail(&job, "out of memory");
                    break;
                }
                if (!ReadEntry(job, blob.get())) {
                    break;
                }
                stats_.directBytes += entry.dataSize;
                directRead_.fetch_add(entry.dataSize, std::memory_order_relaxed);
            }
            if (!WaitForSlot()) {
                break;
            }
            NextSlot(index).blob = std::move(blob);
        }
        ++publishedByLoader_;
        published_.store(publishedByLoader_, std::memory_order_release); // the slot and the bytes are complete
    }
    stats_.readerMicros = platform::MonotonicMicros() - startUs_;
    readDone_.store(true, std::memory_order_release);
}

void PackLoader::Work() {
    const std::vector<LoadJob> &jobs = *jobs_;
    std::uint32_t done = 0;
    for (;;) {
        if (cancel_.load(std::memory_order_acquire)) {
            break;
        }
        if (done == published_.load(std::memory_order_acquire)) {
            // readDone_ is read BEFORE the count is read again: nothing published before it can be missed.
            if (readDone_.load(std::memory_order_acquire) && done == published_.load(std::memory_order_acquire)) {
                break;
            }
            platform::SleepMicros(kWaitPollUs);
            continue;
        }
        Slot &slot = slots_[done % kQueueSlots];
        const LoadJob &job = jobs[slot.job];
        const bool direct = job.kind == JobKind::Direct;
        if (direct || options_.prepare != nullptr) {
            if (!Gate(nullptr)) {
                break;
            }
            const std::uint64_t from = platform::MonotonicMicros();
            const char *refused = direct ? options_.direct(options_.user, job, std::move(slot.blob))
                                         : options_.prepare(options_.prepareUser, slot.job, job, ring_ + slot.offset, slot.size);
            (direct ? stats_.handlerMicros : stats_.prepareMicros) += platform::MonotonicMicros() - from;
            if (refused != nullptr) {
                Fail(&job, refused);
                break;
            }
        }
        ++done;
        prepared_.store(done, std::memory_order_release); // what the handler and the prepare step wrote is complete
    }
    stats_.totalMicros = platform::MonotonicMicros() - startUs_;
    // The reader may still be writing its statistics after a cancel: finished_ waits for it.
    while (!readDone_.load(std::memory_order_acquire)) {
        platform::SleepMicros(kWaitPollUs);
    }
    finished_.store(true, std::memory_order_release); // the last write: Stats() are final from here
}

} // namespace assets
