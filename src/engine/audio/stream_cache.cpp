#include "engine/audio/stream_cache.h"

#include "platform/runtime.h"

#include <algorithm>
#include <cstring>

namespace audio {
namespace {

void RaiseTo(std::atomic<std::uint32_t> &highest, std::uint32_t value) {
    if (value > highest.load(std::memory_order_relaxed)) {
        highest.store(value, std::memory_order_relaxed);
    }
}

} // namespace

// --- StreamEntry -----------------------------------------------------------------------------------------------------

bool StreamEntry::OpenPack(const char *&error) {
    const assets::Status opened = pack_.Open(packPath_, packId_);
    if (opened != assets::Status::Ok) {
        error = assets::StatusText(opened);
        return false;
    }
    index_ = pack_.Find(entryName_);
    const assets::Entry *e = index_ == assets::Pack::kNotFound ? nullptr : pack_.At(index_);
    // a raw entry (tools/assets/port_streams.py) or an ogg_stream entry (music_streams.py)
    if (e == nullptr || e->type != type_) {
        error = e == nullptr ? "the entry is not in the pack" : "the entry is not of the stream type expected";
        pack_.Close();
        return false;
    }
    size_ = e->dataSize;
    return true;
}

bool StreamEntry::Open(const char *packPath, std::uint32_t packId, const char *entryName, std::uint8_t entryType,
                       const char *&error) {
    packPath_ = packPath;
    packId_ = packId;
    entryName_ = entryName;
    type_ = entryType;
    if (!OpenPack(error)) {
        return false;
    }
    headBytes_ = std::min<std::uint32_t>(kStreamHeadBytes, size_);
    head_.reset(new std::uint8_t[headBytes_ != 0 ? headBytes_ : 1]);
    if (headBytes_ == 0 || pack_.ReadPart(index_, 0, head_.get(), headBytes_) != assets::Status::Ok) {
        error = "the first block of the entry could not be read";
        return false;
    }
    return true;
}

bool StreamEntry::ReadCard(std::uint32_t offset, void *destination, std::uint32_t size, StreamCounters &own,
                           StreamCounters *total) {
    const std::uint64_t start = platform::MonotonicMicros();
    bool ok = pack_.ReadPart(index_, offset, destination, size) == assets::Status::Ok;
    if (!ok) {
        const char *error = nullptr;
        own.reopens.fetch_add(1, std::memory_order_relaxed);
        if (total != nullptr) {
            total->reopens.fetch_add(1, std::memory_order_relaxed);
        }
        ok = OpenPack(error) && pack_.ReadPart(index_, offset, destination, size) == assets::Status::Ok;
    }
    const std::uint32_t us = static_cast<std::uint32_t>(platform::MonotonicMicros() - start);
    for (StreamCounters *c : {&own, total}) {
        if (c == nullptr) {
            continue;
        }
        RaiseTo(c->maxReadUs, us);
        if (ok) {
            c->reads.fetch_add(1, std::memory_order_relaxed);
            c->bytes.fetch_add(size, std::memory_order_relaxed);
        } else {
            c->readErrors.fetch_add(1, std::memory_order_relaxed);
        }
    }
    return ok;
}

bool StreamEntry::Is(const char *packPath, const char *entryName) const {
    return std::strcmp(packPath_, packPath) == 0 && std::strcmp(entryName_, entryName) == 0;
}

std::uint64_t StreamEntry::RamBytes() const {
    return sizeof(StreamEntry) + headBytes_ + static_cast<std::uint64_t>(pack_.EntryCount()) * sizeof(assets::Entry);
}

// --- StreamCache -----------------------------------------------------------------------------------------------------

StreamCache::StreamCache(StreamEntry &entry, StreamCounters *total) : entry_(entry), total_(total) {
    for (std::atomic<std::uint32_t> &tag : tag_) {
        tag.store(kNone, std::memory_order_relaxed);
    }
    if (entry_.Size() > entry_.HeadBytes()) {
        ring_.reset(new std::uint8_t[static_cast<std::size_t>(kStreamRingBlocks) * kStreamBlockBytes]);
    }
    need_.store(HeadBlocks(), std::memory_order_relaxed);
}

std::uint32_t StreamCache::HeadBlocks() const {
    static_assert(kStreamHeadBytes % kStreamBlockBytes == 0, "the ring starts where the head ends");
    return (entry_.HeadBytes() + kStreamBlockBytes - 1) / kStreamBlockBytes;
}

std::uint32_t StreamCache::Blocks() const {
    return (entry_.Size() + kStreamBlockBytes - 1) / kStreamBlockBytes;
}

unsigned StreamCache::WantedCount() const {
    return std::min<std::uint32_t>(kStreamRingBlocks, Blocks() - HeadBlocks());
}

std::uint32_t StreamCache::WantedBlock(std::uint32_t need, unsigned k) const {
    const std::uint32_t first = HeadBlocks(), behindHead = Blocks() - first;
    return first + (need - first + k) % behindHead;
}

bool StreamCache::Wanted(std::uint32_t block, std::uint32_t need) const {
    for (unsigned k = 0; k < WantedCount(); ++k) {
        if (WantedBlock(need, k) == block) {
            return true;
        }
    }
    return false;
}

int StreamCache::Find(std::uint32_t block) const {
    for (unsigned s = 0; s < kStreamRingBlocks; ++s) {
        if (tag_[s].load() == block) { // sequentially consistent: ordered against need_ (see Fill)
            return static_cast<int>(s);
        }
    }
    return -1;
}

void StreamCache::Want(std::uint32_t position) {
    if (!ring_) {
        return;
    }
    std::uint32_t block = std::max(position / kStreamBlockBytes, HeadBlocks());
    if (block >= Blocks()) {
        block = HeadBlocks();
    }
    if (need_.load(std::memory_order_relaxed) != block) {
        need_.store(block);
    }
}

std::uint32_t StreamCache::Read(std::uint32_t position, void *destination, std::uint32_t bytes) {
    auto *out = static_cast<std::uint8_t *>(destination);
    const std::uint32_t size = entry_.Size(), head = entry_.HeadBytes();
    std::uint32_t done = 0;
    while (done < bytes && position < size) {
        Want(position);
        std::uint32_t take;
        if (position < head) {
            take = std::min(bytes - done, head - position);
            std::memcpy(out + done, entry_.Head() + position, take);
        } else {
            const std::uint32_t block = position / kStreamBlockBytes;
            const int slot = Find(block);
            if (slot < 0) {
                break;
            }
            const std::uint32_t offset = position % kStreamBlockBytes;
            const std::uint32_t inBlock = std::min(kStreamBlockBytes, size - block * kStreamBlockBytes);
            take = std::min(bytes - done, inBlock - offset);
            std::memcpy(out + done, ring_.get() + static_cast<std::size_t>(slot) * kStreamBlockBytes + offset, take);
        }
        done += take;
        position += take;
    }
    return done;
}

bool StreamCache::Ready(std::uint32_t position, std::uint32_t bytes) {
    Want(position);
    const std::uint32_t size = entry_.Size();
    if (position >= size) {
        return true;
    }
    const std::uint32_t end = size - position > bytes ? position + bytes : size;
    for (std::uint32_t at = std::max(position, entry_.HeadBytes()); at < end;
         at = (at / kStreamBlockBytes + 1) * kStreamBlockBytes) {
        if (Find(at / kStreamBlockBytes) < 0) {
            return false;
        }
    }
    return true;
}

StreamCache::Step StreamCache::Fill() {
    if (!ring_) {
        return Step::Idle;
    }
    const std::uint32_t need = need_.load();
    for (unsigned k = 0; k < WantedCount(); ++k) {
        const std::uint32_t block = WantedBlock(need, k);
        if (Find(block) >= 0) {
            continue;
        }
        unsigned victim = 0;
        for (unsigned s = 0; s < kStreamRingBlocks; ++s) {
            const std::uint32_t held = tag_[s].load(std::memory_order_relaxed);
            if (held == kNone || !Wanted(held, need)) {
                victim = s;
                break;
            }
        }
        // The slot is withdrawn BEFORE the consumer's position is read again. If the consumer has meanwhile gone back
        // to the block this slot holds, either it sees the slot withdrawn, or this thread sees its new position here
        // and puts the block back untouched: the data under a reader is never overwritten.
        const std::uint32_t held = tag_[victim].exchange(kNone);
        if (held != kNone && Wanted(held, need_.load())) {
            tag_[victim].store(held);
            return Step::Filled;
        }
        const std::uint32_t offset = block * kStreamBlockBytes;
        const std::uint32_t size = std::min(kStreamBlockBytes, entry_.Size() - offset);
        if (!entry_.ReadCard(offset, ring_.get() + static_cast<std::size_t>(victim) * kStreamBlockBytes, size,
                             counters_, total_)) {
            return Step::Failed; // the slot stays empty: the consumer plays silence, never what is left in it
        }
        tag_[victim].store(block);
        return Step::Filled;
    }
    return Step::Idle;
}

unsigned StreamCache::ReadyAhead() const {
    if (!ring_) {
        return kStreamRingBlocks;
    }
    const std::uint32_t need = need_.load();
    for (unsigned k = 0; k < WantedCount(); ++k) {
        if (Find(WantedBlock(need, k)) < 0) {
            return k;
        }
    }
    return kStreamRingBlocks;
}

std::uint64_t StreamCache::RamBytes() const {
    return sizeof(StreamCache) + (ring_ ? static_cast<std::uint64_t>(kStreamRingBlocks) * kStreamBlockBytes : 0u);
}

// --- StreamReader ----------------------------------------------------------------------------------------------------

bool StreamReader::Add(StreamCache *cache) {
    unsigned at = count_.load(std::memory_order_relaxed);
    do {
        if (at >= kMaxCaches) {
            return false;
        }
    } while (!count_.compare_exchange_weak(at, at + 1, std::memory_order_acq_rel));
    caches_[at].store(cache, std::memory_order_release);
    return true;
}

void StreamReader::Totals(std::uint32_t &starves, std::uint64_t &silentFrames) const {
    starves = 0;
    silentFrames = 0;
    const unsigned count = count_.load(std::memory_order_acquire);
    for (unsigned i = 0; i < count; ++i) {
        if (const StreamCache *cache = caches_[i].load(std::memory_order_acquire)) {
            starves += cache->starves.load(std::memory_order_relaxed);
            silentFrames += cache->silentTotal.load(std::memory_order_relaxed);
        }
    }
}

bool StreamReader::Pump() {
    const std::uint64_t now = platform::MonotonicMicros();
    StreamCache *best = nullptr;
    unsigned bestRank = 0;
    const unsigned count = count_.load(std::memory_order_acquire);
    for (unsigned i = 0; i < count; ++i) {
        StreamCache *cache = caches_[i].load(std::memory_order_acquire);
        if (cache == nullptr || now < cache->retryAtUs) {
            continue;
        }
        const unsigned ahead = cache->ReadyAhead();
        if (ahead >= kStreamRingBlocks) {
            continue;
        }
        // a playing voice before an idle one, then the one with the least in RAM
        const unsigned rank = (cache->playing.load(std::memory_order_relaxed) ? 0u : kStreamRingBlocks) + ahead;
        if (best == nullptr || rank < bestRank) {
            best = cache;
            bestRank = rank;
        }
    }
    if (best == nullptr) {
        return false;
    }
    const StreamCache::Step step = best->Fill();
    if (step == StreamCache::Step::Failed) {
        best->retryAtUs = platform::MonotonicMicros() + kStreamRetryUs;
    }
    return step != StreamCache::Step::Idle;
}

} // namespace audio
