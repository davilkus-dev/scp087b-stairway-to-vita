#include "engine/audio/sound_bank.h"

#include "engine/audio/path.h"
#include "engine/audio/pcm_entry.h"
#include "platform/runtime.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <new>

namespace audio {
namespace {

constexpr std::uint8_t kEntryPcm = 2;
constexpr std::uint8_t kEntryOgg = 3;
constexpr std::uint8_t kEntryOggStream = 6; // D-176

// The pack files of the list positions the bank knows (0 menu, 1 game); the pack ids of docs/ASSETS.md are the same numbers. A streamed sound
// is read from its file again while it plays, so the bank must say where that is; the language packs never hold one (checked in Add).
const char *StreamPackPath(unsigned packIndex) {
    return packIndex == 0 ? "app0:assets/menu.pak" : (packIndex == 1 ? "app0:assets/game.pak" : nullptr);
}

bool EndsWith(const char *text, std::size_t length, const char *suffix) {
    const std::size_t n = std::strlen(suffix);
    return length >= n && std::memcmp(text + length - n, suffix, n) == 0;
}

// What a bank entry needs from its stored bytes: the mixer's description of the sound and the source channel count. `blob` is the
// whole stored entry and must outlive the mixer source (the mixer does not copy it).
bool Describe(const assets::Entry &e, const std::uint8_t *blob, bool is3d, SoundData &data, std::uint8_t &sourceChannels,
              const char *&error) {
    error = nullptr;
    if (e.type == kEntryPcm) {
        PcmHeader header;
        if (const char *problem = ParsePcmEntry(blob, e.dataSize, e.meta0, e.meta1, header)) {
            error = problem;
            return false;
        }
        data.pcm = true;
        data.data = blob + kPcmHeaderBytes; // 16-byte header: the samples are 2-byte aligned
        data.bytes = e.dataSize - static_cast<std::uint32_t>(kPcmHeaderBytes);
        data.frames = header.frames;
        data.rate = header.rate;
        data.channels = header.channels;
        sourceChannels = static_cast<std::uint8_t>(header.sourceChannels);
    } else {
        data.pcm = false;
        data.data = blob;
        data.bytes = e.dataSize;
        data.forceMono = is3d; // D-128: a stereo 3D Ogg is mixed to mono while it plays; a mono one is unchanged
        sourceChannels = 0;
    }
    return true;
}

} // namespace

void SoundBank::Begin() {
    stats_ = BankStats{};
    count_ = 0;
    failed_ = false;
    error_[0] = '\0';
    beginUs_ = platform::MonotonicMicros();
}

bool SoundBank::Fail(const char *name, const char *reason) {
    if (!failed_) {
        std::snprintf(error_, sizeof(error_), "%s: %s", name, reason);
    }
    failed_ = true;
    count_ = 0;
    return false;
}

// The per-entry work of the old Load, one entry at a time as the loader thread (assets/pack_loader.h) hands them over (M7 step 7.4, D-156).
// The entries arrive in the file order of each pack, packs in list order; the result is the same bank: ids in arrival order, the sorted
// index made by End. No logging here: the loader thread must not touch the log (it is not thread safe); the caller logs Error().
bool SoundBank::Add(unsigned packIndex, const assets::Pack &pack, std::uint32_t entryIndex, std::unique_ptr<std::uint8_t[]> blob,
                    Mixer &mixer) {
    if (failed_) {
        return false;
    }
    const assets::Entry *e = pack.At(entryIndex);
    if (e == nullptr || (e->type != kEntryPcm && e->type != kEntryOgg && e->type != kEntryOggStream)) {
        return Fail("(entry)", "not a sound entry");
    }
    const assets::Name nameView = pack.PathOf(*e);
    char name[sizeof(SoundInfo::name)];
    if (nameView.length == 0 || nameView.length >= sizeof(name) || count_ >= kMaxSounds) {
        return Fail("(entry)", "name too long or too many sounds");
    }
    std::memcpy(name, nameView.data, nameView.length);
    name[nameView.length] = '\0';
    const bool is3d = EndsWith(name, nameView.length, ".3d");
    if (!is3d && !EndsWith(name, nameView.length, ".2d")) {
        return Fail(name, "sound entry without a .2d or .3d suffix");
    }
    for (unsigned k = 0; k < count_; ++k) {
        if (std::strcmp(sounds_[k].name, name) == 0) {
            return Fail(name, "duplicate sound entry across the packs");
        }
    }

    SoundInfo &info = sounds_[count_];
    info = SoundInfo{};
    std::memcpy(info.name, name, nameView.length + 1);
    info.is3d = is3d;
    info.group = GroupOfSoundName(name);
    info.pack = static_cast<std::uint8_t>(packIndex);
    info.ramBytes = e->dataSize;
    SoundData data;
    std::uint8_t sourceChannels = 0;
    const char *describeError = nullptr;
    if (e->type == kEntryOggStream) {
        // D-176: nothing was read (blob is empty). Only a 2D sound of the menu or game pack can stream: a 3D sound is mixed to mono and
        // positioned by the engine each tick, and a language pack is swapped in place at a language change (the language reload).
        if (is3d || StreamPackPath(packIndex) == nullptr || blob != nullptr || e->meta0 == 0 || e->meta1 < 1 || e->meta1 > 2) {
            return Fail(name, "a streamed sound must be a 2D entry of the menu or game pack, with its rate and channels");
        }
        data.stream = true;
        data.packPath = StreamPackPath(packIndex);
        data.packId = packIndex;
        data.entryName = info.name; // the bank's own copy of the entry name: stable for the life of the bank
        info.ramBytes = 0;
        info.cardBytes = e->dataSize;
        info.stream = true;
    } else if (!Describe(*e, blob.get(), is3d, data, sourceChannels, describeError)) {
        return Fail(name, describeError != nullptr ? describeError : "bad entry");
    }
    if (data.stream) {
        stats_.streams++;
        stats_.streamBytes += e->dataSize;
    } else if (data.pcm) {
        info.pcm = true;
        info.sourceChannels = sourceChannels;
        stats_.pcm++;
        stats_.pcmBytes += e->dataSize;
    } else {
        stats_.ogg++;
        stats_.oggBytes += e->dataSize;
    }
    SourceInfo sourceInfo;
    const char *error = nullptr;
    const int source = mixer.CreateSource(data, sourceInfo, error);
    if (source < 0) {
        return Fail(name, error != nullptr ? error : "the mixer refused the sound");
    }
    info.source = source;
    info.rate = sourceInfo.rate;
    info.frames = sourceInfo.frames;
    if (info.stream) {
        // the file's own header must say what the pack's table of contents says (the build checked the source; this checks the bytes read)
        if (sourceInfo.rate != e->meta0 || sourceInfo.channels != e->meta1) {
            return Fail(name, "the streamed Ogg's rate or channels differ from the pack's table of contents");
        }
        info.sourceChannels = sourceInfo.channels;
        info.playChannels = sourceInfo.channels;
    } else if (info.pcm) {
        info.playChannels = sourceInfo.channels;
    } else {
        info.sourceChannels = sourceInfo.channels;
        info.playChannels = data.forceMono ? 1 : sourceInfo.channels; // a stereo 3D Ogg plays as mono
    }
    blobs_[count_] = std::move(blob); // empty for a streamed sound
    (is3d ? stats_.sounds3d : stats_.sounds2d)++;
    ++count_;
    return true;
}

bool SoundBank::AddDeferred(unsigned packIndex, const char *name) {
    if (failed_) {
        return false;
    }
    const std::size_t length = std::strlen(name);
    if (length == 0 || length >= sizeof(SoundInfo::name) || count_ >= kMaxSounds) {
        return Fail("(entry)", "name too long or too many sounds");
    }
    const bool is3d = EndsWith(name, length, ".3d");
    if (!is3d && !EndsWith(name, length, ".2d")) {
        return Fail(name, "sound entry without a .2d or .3d suffix");
    }
    for (unsigned k = 0; k < count_; ++k) {
        if (std::strcmp(sounds_[k].name, name) == 0) {
            return Fail(name, "duplicate sound entry across the packs");
        }
    }
    SoundInfo &info = sounds_[count_];
    info = SoundInfo{};
    std::memcpy(info.name, name, length + 1);
    info.is3d = is3d;
    info.group = GroupOfSoundName(name);
    info.pack = static_cast<std::uint8_t>(packIndex);
    info.deferred = true;
    blobs_[count_].reset();
    (is3d ? stats_.sounds3d : stats_.sounds2d)++;
    ++count_;
    return true;
}

bool SoundBank::LoadDeferred(assets::Pack &pack, unsigned packIndex, Mixer &mixer, platform::Log &log) {
    const std::uint64_t startUs = platform::MonotonicMicros();
    const auto fail = [&](const char *name, const char *reason) {
        log.Write("AUDIO: FAIL late load %s: %s\n", name, reason);
        log.Flush();
        return false;
    };
    unsigned made = 0;
    std::uint64_t bytes = 0;
    for (unsigned k = 0; k < count_; ++k) {
        SoundInfo &info = sounds_[k];
        if (!info.deferred || info.pack != packIndex) {
            continue;
        }
        const std::uint32_t index = pack.Find(info.name);
        const assets::Entry *e = index == assets::Pack::kNotFound ? nullptr : pack.At(index);
        if (e == nullptr || (e->type != kEntryPcm && e->type != kEntryOgg)) {
            return fail(info.name, "no such sound in the pack");
        }
        std::unique_ptr<std::uint8_t[]> blob(new (std::nothrow) std::uint8_t[e->dataSize]);
        if (!blob) {
            return fail(info.name, "out of memory");
        }
        const assets::Status status = pack.Read(index, blob.get(), e->dataSize);
        if (status != assets::Status::Ok) {
            return fail(info.name, assets::StatusText(status));
        }
        SoundData data;
        std::uint8_t sourceChannels = 0;
        const char *error = nullptr;
        if (!Describe(*e, blob.get(), info.is3d, data, sourceChannels, error)) {
            return fail(info.name, error != nullptr ? error : "bad entry");
        }
        SourceInfo sourceInfo;
        const int source = mixer.CreateSource(data, sourceInfo, error);
        if (source < 0) {
            return fail(info.name, error != nullptr ? error : "the mixer refused the sound");
        }
        if (info.loop) { // LoopSound was called while the sound was not there yet
            mixer.LoopSource(source);
        }
        info.source = source;
        info.pcm = data.pcm;
        info.rate = sourceInfo.rate;
        info.frames = sourceInfo.frames;
        info.ramBytes = e->dataSize;
        info.sourceChannels = data.pcm ? sourceChannels : sourceInfo.channels;
        info.playChannels = !data.pcm && data.forceMono ? 1 : sourceInfo.channels;
        info.deferred = false;
        blobs_[k] = std::move(blob);
        ++made;
        bytes += e->dataSize;
    }
    log.Write("AUDIO: %u deferred sounds loaded (%.2f MiB) in %" PRIu64 " ms\n", made, static_cast<double>(bytes) / 1048576.0,
              (platform::MonotonicMicros() - startUs) / 1000);
    log.Flush();
    return true;
}

bool SoundBank::End(platform::Log &log, std::uint64_t readMicros) {
    if (failed_) {
        log.Write("AUDIO: FAIL %s\n", error_);
        log.Flush();
        return false;
    }
    // The sorted index for Find (insertion sort: 112 entries, once).
    for (unsigned k = 0; k < count_; ++k) {
        unsigned at = k;
        while (at > 0 && std::strcmp(sounds_[order_[at - 1]].name, sounds_[k].name) > 0) {
            order_[at] = order_[at - 1];
            --at;
        }
        order_[at] = static_cast<std::uint16_t>(k);
    }
    stats_.sounds = count_;
    stats_.readMicros = readMicros;
    stats_.totalMicros = platform::MonotonicMicros() - beginUs_;
    log.Write("AUDIO: bank sounds=%u (2d %u, 3d %u) pcm=%u (%.2f MiB RAM) ogg=%u (%.2f MiB RAM) streamed=%u (%.2f MiB in the pack, "
              "none in RAM; D-176) read=%" PRIu64 " ms total=%" PRIu64 " ms\n",
              stats_.sounds, stats_.sounds2d, stats_.sounds3d, stats_.pcm,
              static_cast<double>(stats_.pcmBytes) / 1048576.0, stats_.ogg,
              static_cast<double>(stats_.oggBytes) / 1048576.0, stats_.streams,
              static_cast<double>(stats_.streamBytes) / 1048576.0, stats_.readMicros / 1000, stats_.totalMicros / 1000);
    log.Flush();
    return true;
}

bool SoundBank::BeginReload(assets::Pack &pack, unsigned packIndex, platform::Log &log) {
    reloadUs_ = platform::MonotonicMicros();
    reloadFailed_ = false;
    replaced_ = replacedPcm_ = replacedOgg_ = 0;
    replacedBytes_ = 0;
    error_[0] = '\0';
    const auto fail = [&](const char *name, const char *reason) {
        log.Write("AUDIO: FAIL language reload %s: %s\n", name, reason);
        log.Flush();
        return false;
    };
    // the new pack must hold exactly the entries the bank has for that position
    unsigned entries = 0;
    bool taken[kMaxSounds] = {};
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        const assets::Entry *e = pack.At(i);
        if (e->type != kEntryPcm && e->type != kEntryOgg) {
            continue;
        }
        const assets::Name nameView = pack.PathOf(*e);
        char name[sizeof(SoundInfo::name)];
        if (nameView.length == 0 || nameView.length >= sizeof(name) || entries >= kMaxSounds) {
            return fail("(entry)", "name too long or too many sounds");
        }
        std::memcpy(name, nameView.data, nameView.length);
        name[nameView.length] = '\0';
        int found = -1;
        for (unsigned k = 0; k < count_; ++k) {
            if (sounds_[k].pack == packIndex && !taken[k] && std::strcmp(sounds_[k].name, name) == 0) {
                found = static_cast<int>(k);
                break;
            }
        }
        if (found < 0) {
            return fail(name, "no sound of that name in the language set that is loaded");
        }
        taken[found] = true;
        ++entries;
    }
    unsigned have = 0;
    for (unsigned k = 0; k < count_; ++k) {
        have += sounds_[k].pack == packIndex ? 1u : 0u;
    }
    if (have != entries) {
        return fail("(pack)", "the two language packs do not hold the same sounds");
    }
    return true;
}

bool SoundBank::ReloadFail(const char *name, const char *reason) {
    if (!reloadFailed_) {
        std::snprintf(error_, sizeof(error_), "%s: %s", name, reason);
    }
    reloadFailed_ = true;
    return false;
}

bool SoundBank::Reload(unsigned packIndex, const assets::Pack &pack, std::uint32_t entryIndex, std::unique_ptr<std::uint8_t[]> blob,
                       Mixer &mixer) {
    if (reloadFailed_) {
        return false;
    }
    const assets::Entry *e = pack.At(entryIndex);
    if (e == nullptr || (e->type != kEntryPcm && e->type != kEntryOgg) || blob == nullptr) {
        return ReloadFail("(entry)", "not a sound entry");
    }
    const assets::Name nameView = pack.PathOf(*e);
    char name[sizeof(SoundInfo::name)];
    if (nameView.length == 0 || nameView.length >= sizeof(name)) {
        return ReloadFail("(entry)", "name too long");
    }
    std::memcpy(name, nameView.data, nameView.length);
    name[nameView.length] = '\0';
    unsigned slot = 0;
    while (slot < count_ && !(sounds_[slot].pack == packIndex && std::strcmp(sounds_[slot].name, name) == 0)) {
        ++slot;
    }
    if (slot == count_) {
        return ReloadFail(name, "no sound of that name in the language set that is loaded");
    }
    SoundInfo &info = sounds_[slot];
    if (info.deferred) {
        return true;
    }
    SoundData data;
    std::uint8_t sourceChannels = 0;
    const char *error = nullptr;
    if (!Describe(*e, blob.get(), info.is3d, data, sourceChannels, error)) {
        return ReloadFail(name, error != nullptr ? error : "bad entry");
    }
    SourceInfo sourceInfo;
    if (!mixer.ReplaceSource(info.source, data, info.loop, sourceInfo, error)) {
        return ReloadFail(name, error != nullptr ? error : "the mixer refused the sound");
    }
    // The old source is gone (ReplaceSource destroyed it), so its bytes can go with the move below.
    info.pcm = data.pcm;
    info.rate = sourceInfo.rate;
    info.frames = sourceInfo.frames;
    info.ramBytes = e->dataSize;
    if (data.pcm) {
        info.sourceChannels = sourceChannels;
        info.playChannels = sourceInfo.channels;
        ++replacedPcm_;
    } else {
        info.sourceChannels = sourceInfo.channels;
        info.playChannels = data.forceMono ? 1 : sourceInfo.channels;
        ++replacedOgg_;
    }
    blobs_[slot] = std::move(blob);
    ++replaced_;
    replacedBytes_ += e->dataSize;
    return true;
}

bool SoundBank::EndReload(platform::Log &log, std::uint64_t readMicros) {
    if (reloadFailed_) {
        log.Write("AUDIO: FAIL language reload %s\n", error_);
        log.Flush();
        return false;
    }
    log.Write("AUDIO: language reload: %u sounds replaced in place (pcm %u, ogg %u, %.2f MiB) read=%" PRIu64 " ms total=%" PRIu64
              " ms\n",
              replaced_, replacedPcm_, replacedOgg_, static_cast<double>(replacedBytes_) / 1048576.0, readMicros / 1000,
              (platform::MonotonicMicros() - reloadUs_) / 1000);
    log.Flush();
    return true;
}

SoundId SoundBank::Find(const char *path, bool use3d) const {
    char key[sizeof(SoundInfo::name)];
    if (!NormaliseSoundPath(path, use3d ? ".3d" : ".2d", key, sizeof(key))) {
        return 0;
    }
    unsigned lo = 0, hi = count_;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        const int c = std::strcmp(sounds_[order_[mid]].name, key);
        if (c == 0) {
            return static_cast<SoundId>(order_[mid]) + 1;
        }
        if (c < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return 0;
}

} // namespace audio
