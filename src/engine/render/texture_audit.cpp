#include "texture_audit.h"

#include "engine/assets/texture_entry.h"
#include "platform/memory_info.h"
#include "platform/runtime.h"

#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace render::texture_audit {
namespace {

constexpr std::uint32_t kChunk = 256;    // the resolution of a damage report, in bytes
constexpr unsigned kMaxDamageLines = 40; // per check
constexpr unsigned kMaxOverlapLines = 20;
constexpr std::uint64_t kPlayCheckMicros = 60u * 1000000u;

struct Level {
    std::uint32_t offset = 0;     // in the texture's GPU block (vitaGL's gpu_get_compressed_mip_offset)
    std::uint32_t bytes = 0;      // the level's size, the same in the pack and in GPU memory (powers of two)
    std::uint32_t chunkFirst = 0; // into chunks_
    std::uint32_t chunkCount = 0;
    std::uint64_t setHash = 0; // order-free hash of the level's blocks (does not depend on the layout model)
    std::uint16_t width = 0, height = 0;
};

struct Rec {
    std::string name;
    GLuint id = 0;
    const std::uint8_t *gpu = nullptr;
    std::uint32_t gpuBytes = 0; // the whole mip chain
    std::uint8_t levels = 0;
    std::uint8_t blockBytes = 8; // 8 (DXT1) or 16 (DXT5)
    bool audited = false;
    const char *skip = nullptr; // why not audited
    Level level[assets::kMaxMipLevels];
};

struct Range {
    std::string name;
    const std::uint8_t *address = nullptr;
    std::size_t bytes = 0;
    bool estimate = false;
};

platform::Log *log_ = nullptr;
std::vector<Rec> recs_;
std::vector<std::uint32_t> chunks_; // CRC-32 per kChunk bytes of every audited level, in GPU layout
std::vector<Range> ranges_;
std::vector<std::uint8_t> scratch_;
std::atomic<const char *> pending_{nullptr};
std::uint64_t playMicros_ = 0;
std::uint64_t lastServiceUs_ = 0;
bool wasPlaying_ = false;
bool playCheckDone_ = false;
unsigned checks_ = 0;
bool targetsLogged_ = false;

// "Insert" a 0 bit after each of the 16 low bits of x (vitaGL's texture_swizzler.cpp).
std::uint32_t Part1By1(std::uint32_t x) {
    x &= 0x0000ffff;
    x = (x ^ (x << 8)) & 0x00ff00ff;
    x = (x ^ (x << 4)) & 0x0f0f0f0f;
    x = (x ^ (x << 2)) & 0x33333333;
    x = (x ^ (x << 1)) & 0x55555555;
    return x;
}

bool IsPowerOfTwo(std::uint32_t v) {
    return v != 0 && (v & (v - 1)) == 0;
}

std::uint32_t NearestPo2(std::uint32_t v) {
    std::uint32_t r = 1;
    while (r < v) {
        r <<= 1;
    }
    return r;
}

// One 8 or 16 byte DXT block -> 64 bits; the level's set hash is the sum over its blocks.
std::uint64_t BlockHash(const std::uint8_t *p, unsigned n) {
    std::uint64_t h = 0x9E3779B97F4A7C15ull;
    for (unsigned i = 0; i < n; i += 8) {
        std::uint64_t v;
        std::memcpy(&v, p + i, 8);
        h ^= v;
        h *= 0xFF51AFD7ED558CCDull;
        h ^= h >> 32;
    }
    return h;
}

bool AllZero(const std::uint8_t *p, std::uint32_t n) {
    for (std::uint32_t i = 0; i < n; ++i) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

const std::uint8_t *DataPointerOf(GLuint id) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, id);
    return static_cast<const std::uint8_t *>(vglGetTexDataPointer(GL_TEXTURE_2D));
}

struct Span {
    const std::uint8_t *begin;
    const std::uint8_t *end;
    const std::string *name;
};

std::vector<Span> AllSpans() {
    std::vector<Span> spans;
    spans.reserve(recs_.size() + ranges_.size());
    for (const Rec &r : recs_) {
        if (r.gpu != nullptr) {
            spans.push_back({r.gpu, r.gpu + r.gpuBytes, &r.name});
        }
    }
    for (const Range &r : ranges_) {
        if (r.address != nullptr) {
            spans.push_back({r.address, r.address + r.bytes, &r.name});
        }
    }
    std::sort(spans.begin(), spans.end(), [](const Span &a, const Span &b) { return a.begin < b.begin; });
    return spans;
}

// Which spans are next to the one that starts at `begin`: "before NAME (gap N) after NAME (gap N)".
void Neighbours(const std::vector<Span> &spans, const std::uint8_t *begin, char *out, std::size_t outSize) {
    out[0] = 0;
    std::size_t at = spans.size();
    for (std::size_t i = 0; i < spans.size(); ++i) {
        if (spans[i].begin == begin) {
            at = i;
            break;
        }
    }
    if (at == spans.size()) {
        return;
    }
    int n = 0;
    if (at > 0) {
        n += std::snprintf(out + n, outSize - n, "before=%s(gap %ld)", spans[at - 1].name->c_str(),
                           static_cast<long>(begin - spans[at - 1].end));
    }
    if (at + 1 < spans.size() && n >= 0 && static_cast<std::size_t>(n) < outSize) {
        std::snprintf(out + n, outSize - n, "%safter=%s(gap %ld)", n > 0 ? " " : "", spans[at + 1].name->c_str(),
                      static_cast<long>(spans[at + 1].begin - spans[at].end));
    }
}

struct ChunkRef {
    std::uint32_t crc;
    std::uint16_t rec;
    std::uint8_t level;
    std::uint32_t chunk;
};

} // namespace

void Init(platform::Log &log) {
    log_ = &log;
    Reset();
    ranges_.clear();
    checks_ = 0;
    targetsLogged_ = false;
    playMicros_ = 0;
    lastServiceUs_ = 0;
    wasPlaying_ = false;
    playCheckDone_ = false;
    log.Write("TEXAUDIT: the texture audit is on (post-port bug A2, D-175): checks after the game set loads, after 60 "
              "s of play and at the main menu\n");
    log.Flush();
}

void Reset() {
    recs_.clear();
    chunks_.clear();
}

void Record(const char *name, GLuint id, const assets::Entry &entry, const std::uint8_t *data, std::size_t size) {
    if (log_ == nullptr || id == 0) {
        return;
    }
    assets::TextureInfo info;
    if (assets::ParseTexture(entry, data, size, info) != assets::ParseStatus::Ok) {
        return;
    }
    for (std::size_t i = 0; i < recs_.size(); ++i) { // a replaced texture (language switch): its old record goes
        if (recs_[i].name == name) {
            recs_.erase(recs_.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    Rec rec;
    rec.name = name;
    rec.id = id;
    rec.levels = info.mipCount;
    rec.gpu = DataPointerOf(id);
    const std::uint32_t bb = assets::BlockBytes(info.format);
    rec.blockBytes = static_cast<std::uint8_t>(bb);
    const std::uint32_t aw = NearestPo2(info.width), ah = NearestPo2(info.height);
    std::uint32_t offset = 0;
    for (unsigned l = 0; l < info.mipCount; ++l) {
        const std::uint32_t w = std::max<std::uint32_t>(1, aw >> l), h = std::max<std::uint32_t>(1, ah >> l);
        rec.level[l].offset = offset;
        rec.level[l].bytes = assets::LevelBytes(info.format, w, h);
        rec.level[l].width = static_cast<std::uint16_t>(w);
        rec.level[l].height = static_cast<std::uint16_t>(h);
        offset += rec.level[l].bytes;
    }
    rec.gpuBytes = offset;
    if (rec.gpu == nullptr) {
        rec.skip = "no GPU data pointer";
    } else if (!IsPowerOfTwo(info.width) || !IsPowerOfTwo(info.height)) {
        rec.skip = "sides are not powers of two (vitaGL's CPU swizzle path)";
    } else {
        rec.audited = true;
        for (unsigned l = 0; l < info.mipCount && rec.audited; ++l) {
            const assets::TextureLevel &pl = info.levels[l];
            if (pl.size != rec.level[l].bytes || pl.width != rec.level[l].width || pl.height != rec.level[l].height) {
                rec.skip = "a stored level differs in size from the GPU level";
                rec.audited = false;
            }
        }
    }
    if (rec.audited) {
        for (unsigned l = 0; l < info.mipCount; ++l) {
            Level &lv = rec.level[l];
            const std::uint32_t bw = (lv.width + 3) / 4, bh = (lv.height + 3) / 4;
            const std::uint32_t tile = std::min(bw, bh); // vitaGL: tileSize = the smaller side in blocks
            const std::uint8_t *src = data + info.levels[l].offset;
            scratch_.assign(lv.bytes, 0);
            std::uint64_t set = 0;
            for (std::uint32_t by = 0; by < bh; ++by) {
                for (std::uint32_t bx = 0; bx < bw; ++bx) {
                    // GXM swizzle: x bits on the odd, y bits on the even positions inside a tile x tile square; the
                    // squares follow along the longer side (texture_swizzler.cpp: xTwiddle / yTwiddle masks).
                    const std::uint32_t dst =
                        ((Part1By1(bx % tile) << 1) | Part1By1(by % tile)) + (bx / tile + by / tile) * tile * tile;
                    const std::uint8_t *block = src + (static_cast<std::size_t>(by) * bw + bx) * bb;
                    std::memcpy(scratch_.data() + static_cast<std::size_t>(dst) * bb, block, bb);
                    set += BlockHash(block, bb);
                }
            }
            lv.setHash = set;
            lv.chunkFirst = static_cast<std::uint32_t>(chunks_.size());
            lv.chunkCount = (lv.bytes + kChunk - 1) / kChunk;
            for (std::uint32_t c = 0; c < lv.chunkCount; ++c) {
                const std::uint32_t off = c * kChunk;
                chunks_.push_back(assets::Crc32(scratch_.data() + off, std::min(kChunk, lv.bytes - off)));
            }
        }
    }
    recs_.push_back(std::move(rec));
}

void NoteRange(const char *name, const void *address, std::size_t bytes) {
    if (address == nullptr) {
        return;
    }
    for (Range &r : ranges_) {
        if (r.name == name) {
            r.address = static_cast<const std::uint8_t *>(address);
            r.bytes = bytes;
            return;
        }
    }
    Range r;
    r.name = name;
    r.address = static_cast<const std::uint8_t *>(address);
    r.bytes = bytes;
    ranges_.push_back(std::move(r));
}

void NoteTarget(const char *name, GLuint texture, std::size_t bytes) {
    if (texture == 0) {
        return;
    }
    NoteRange(name, DataPointerOf(texture), bytes);
    ranges_.back().estimate = true;
}

void Request(const char *when) {
    pending_.store(when, std::memory_order_release);
}

void Service(bool playing) {
    if (log_ == nullptr) {
        return;
    }
    if (const char *when = pending_.exchange(nullptr, std::memory_order_acq_rel)) {
        Check(when);
    }
    const std::uint64_t now = platform::MonotonicMicros();
    if (playing) {
        if (!wasPlaying_) { // a new Play
            playMicros_ = 0;
            playCheckDone_ = false;
        } else {
            playMicros_ += std::min<std::uint64_t>(now - lastServiceUs_, 100000); // a pause or a stall is not play time
        }
        if (!playCheckDone_ && playMicros_ >= kPlayCheckMicros) {
            playCheckDone_ = true;
            Check("60 s of play");
        }
    }
    wasPlaying_ = playing;
    lastServiceUs_ = platform::MonotonicMicros();
}

void Check(const char *when) {
    if (log_ == nullptr) {
        return;
    }
    platform::Log &log = *log_;
    const std::uint64_t startUs = platform::MonotonicMicros();
    ++checks_;
    unsigned audited = 0, skipped = 0, damagedLevels = 0, damagedTextures = 0, levelsRead = 0, moved = 0,
             setMismatchOnly = 0;
    std::uint64_t bytesRead = 0;
    std::vector<ChunkRef> owners; // built when the first damage is found
    bool ownersBuilt = false;
    const std::vector<Span> spans = AllSpans();
    unsigned lines = 0;
    unsigned suppressed = 0;
    std::uint8_t buffer[kChunk];

    for (std::size_t ri = 0; ri < recs_.size(); ++ri) {
        const Rec &rec = recs_[ri];
        if (!rec.audited) {
            ++skipped;
            continue;
        }
        ++audited;
        const std::uint8_t *gpu = DataPointerOf(rec.id);
        if (gpu != rec.gpu) {
            ++moved;
            log.Write("TEXAUDIT: NOTE %s: the data pointer moved from %p to %p since it was recorded\n",
                      rec.name.c_str(), static_cast<const void *>(rec.gpu), static_cast<const void *>(gpu));
            if (gpu == nullptr) {
                continue;
            }
        }
        bool textureDamaged = false;
        for (unsigned l = 0; l < rec.levels; ++l) {
            const Level &lv = rec.level[l];
            std::uint64_t set = 0;
            std::uint32_t bad = 0, zero = 0, first = 0, last = 0;
            std::uint32_t sample[4] = {};
            std::uint32_t sampleChunk[4] = {};
            unsigned samples = 0;
            const unsigned blockBytes = rec.blockBytes;
            for (std::uint32_t c = 0; c < lv.chunkCount; ++c) {
                const std::uint32_t off = c * kChunk;
                const std::uint32_t n = std::min(kChunk, lv.bytes - off);
                std::memcpy(buffer, gpu + lv.offset + off, n); // word loads: byte reads of CDRAM are slow
                for (std::uint32_t b = 0; b + blockBytes <= n; b += blockBytes) {
                    set += BlockHash(buffer + b, blockBytes);
                }
                const std::uint32_t got = assets::Crc32(buffer, n);
                if (got != chunks_[lv.chunkFirst + c]) {
                    if (bad == 0) {
                        first = off;
                    }
                    last = off;
                    ++bad;
                    const bool allZero = AllZero(buffer, n);
                    if (allZero) {
                        ++zero;
                    }
                    if (!allZero &&
                        samples < 4) { // a zero chunk matches any legitimate zero chunk: not evidence of an owner
                        sample[samples] = got;
                        sampleChunk[samples] = c;
                        ++samples;
                    }
                }
            }
            ++levelsRead;
            bytesRead += lv.bytes;
            if (bad == 0) {
                continue;
            }
            ++damagedLevels;
            if (!textureDamaged) {
                textureDamaged = true;
                ++damagedTextures;
            }
            if (lines >= kMaxDamageLines) {
                ++suppressed;
                continue;
            }
            ++lines;
            if (!ownersBuilt) {
                ownersBuilt = true;
                for (std::size_t rj = 0; rj < recs_.size(); ++rj) {
                    if (!recs_[rj].audited) {
                        continue;
                    }
                    for (unsigned lj = 0; lj < recs_[rj].levels; ++lj) {
                        const Level &o = recs_[rj].level[lj];
                        for (std::uint32_t c = 0; c < o.chunkCount; ++c) {
                            owners.push_back({chunks_[o.chunkFirst + c], static_cast<std::uint16_t>(rj),
                                              static_cast<std::uint8_t>(lj), c});
                        }
                    }
                }
                std::sort(owners.begin(), owners.end(),
                          [](const ChunkRef &a, const ChunkRef &b) { return a.crc < b.crc; });
            }
            char foreign[200];
            foreign[0] = 0;
            int fn = 0;
            for (unsigned s = 0; s < samples && fn >= 0 && static_cast<std::size_t>(fn) + 60 < sizeof foreign; ++s) {
                const auto it = std::lower_bound(owners.begin(), owners.end(), sample[s],
                                                 [](const ChunkRef &a, std::uint32_t v) { return a.crc < v; });
                if (it != owners.end() && it->crc == sample[s] &&
                    !(it->rec == ri && it->level == l && it->chunk == sampleChunk[s])) {
                    fn +=
                        std::snprintf(foreign + fn, sizeof foreign - fn, " chunk@%lu=holds[%s l%u c%lu]",
                                      static_cast<unsigned long>(sampleChunk[s] * kChunk), recs_[it->rec].name.c_str(),
                                      static_cast<unsigned>(it->level), static_cast<unsigned long>(it->chunk));
                }
            }
            char nearText[200];
            Neighbours(spans, rec.gpu, nearText, sizeof nearText);
            const bool setOk = set == lv.setHash;
            if (setOk) {
                ++setMismatchOnly; // same blocks, wrong places: a layout model error or a permutation
            }
            const std::uint32_t lastByte = std::min(lv.bytes, last + kChunk) - 1;
            log.Write(
                "TEXAUDIT: DAMAGED %s level %u (%ux%u) at %p+%lu, %lu bytes: %lu of %lu chunks differ (first byte "
                "%lu, last byte %lu), %lu all zero, blocks_same_set=%d%s | %s\n",
                rec.name.c_str(), l, static_cast<unsigned>(lv.width), static_cast<unsigned>(lv.height),
                static_cast<const void *>(gpu), static_cast<unsigned long>(lv.offset),
                static_cast<unsigned long>(lv.bytes), static_cast<unsigned long>(bad),
                static_cast<unsigned long>(lv.chunkCount), static_cast<unsigned long>(first),
                static_cast<unsigned long>(lastByte), static_cast<unsigned long>(zero), setOk ? 1 : 0, foreign,
                nearText);
        }
    }

    // --- the ranges of the render targets (once) and the overlap test over every range
    if (!targetsLogged_) {
        targetsLogged_ = true;
        for (const Range &r : ranges_) {
            log.Write("TEXAUDIT: RANGE %s: %p - %p, %lu KiB%s, %s\n", r.name.c_str(),
                      static_cast<const void *>(r.address), static_cast<const void *>(r.address + r.bytes),
                      static_cast<unsigned long>(r.bytes >> 10), r.estimate ? " (estimate)" : "",
                      platform::MemoryKindName(platform::KindOfAddress(r.address)));
        }
        for (const Rec &r : recs_) {
            if (!r.audited) {
                log.Write("TEXAUDIT: not audited %s: %s\n", r.name.c_str(), r.skip != nullptr ? r.skip : "?");
            }
        }
    }
    unsigned overlaps = 0;
    const std::uint8_t *maxEnd = nullptr;
    const Span *maxSpan = nullptr;
    for (const Span &s : spans) {
        if (maxEnd != nullptr && s.begin < maxEnd) {
            ++overlaps;
            if (overlaps <= kMaxOverlapLines) {
                log.Write("TEXAUDIT: OVERLAP %s (%p-%p) starts %ld bytes inside %s (ends %p)\n", s.name->c_str(),
                          static_cast<const void *>(s.begin), static_cast<const void *>(s.end),
                          static_cast<long>(maxEnd - s.begin), maxSpan->name->c_str(),
                          static_cast<const void *>(maxEnd));
            }
        }
        if (maxEnd == nullptr || s.end > maxEnd) {
            maxEnd = s.end;
            maxSpan = &s;
        }
    }
    if (suppressed != 0) {
        log.Write("TEXAUDIT: ... and %u more damaged levels not listed\n", suppressed);
    }
    log.Write("TEXAUDIT: check #%u \"%s\" at %lu ms: %u textures audited (%u not), %u levels, %lu KiB read from GPU "
              "memory, %u DAMAGED levels in %u "
              "textures (%u of them hold the right blocks in the wrong places), %u range overlaps, %u moved pointers, "
              "took %lu ms\n",
              checks_, when, static_cast<unsigned long>(platform::ProcessMicros() / 1000), audited, skipped, levelsRead,
              static_cast<unsigned long>(bytesRead >> 10), damagedLevels, damagedTextures, setMismatchOnly, overlaps,
              moved, static_cast<unsigned long>((platform::MonotonicMicros() - startUs + 500) / 1000));
    log.Flush();
}

} // namespace render::texture_audit
