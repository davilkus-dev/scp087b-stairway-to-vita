#include "engine/audio/sound_bank.h"

#include "engine/audio/path.h"
#include "engine/audio/pcm_entry.h"
#include "platform/runtime.h"

#include <cinttypes>
#include <cstring>
#include <new>

namespace audio {
namespace {

constexpr std::uint8_t kEntryPcm = 2;
constexpr std::uint8_t kEntryOgg = 3;

bool EndsWith(const char *text, std::size_t length, const char *suffix) {
    const std::size_t n = std::strlen(suffix);
    return length >= n && std::memcmp(text + length - n, suffix, n) == 0;
}

} // namespace

bool SoundBank::Load(assets::Pack *const *packs, unsigned packCount, Mixer &mixer, platform::Log &log,
                     ProgressHook hook, void *hookUser) {
    const std::uint64_t startUs = platform::MonotonicMicros();
    stats_ = BankStats{};
    count_ = 0;
    std::uint64_t totalBytes = 0;
    for (unsigned p = 0; p < packCount; ++p) {
        for (std::uint32_t i = 0; i < packs[p]->EntryCount(); ++i) {
            const assets::Entry *e = packs[p]->At(i);
            if (e->type == kEntryPcm || e->type == kEntryOgg) {
                totalBytes += e->dataSize;
            }
        }
    }
    const auto fail = [&](const char *name, const char *reason) {
        log.Write("AUDIO: FAIL %s: %s\n", name, reason);
        log.Flush();
        count_ = 0;
        return false;
    };
    std::uint64_t doneBytes = 0;
    for (unsigned p = 0; p < packCount; ++p) {
        assets::Pack &pack = *packs[p];
        for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
            const assets::Entry *e = pack.At(i);
            if (e->type != kEntryPcm && e->type != kEntryOgg) {
                continue;
            }
            const assets::Name nameView = pack.PathOf(*e);
            char name[sizeof(SoundInfo::name)];
            if (nameView.length == 0 || nameView.length >= sizeof(name) || count_ >= kMaxSounds) {
                return fail("(entry)", "name too long or too many sounds");
            }
            std::memcpy(name, nameView.data, nameView.length);
            name[nameView.length] = '\0';
            const bool is3d = EndsWith(name, nameView.length, ".3d");
            if (!is3d && !EndsWith(name, nameView.length, ".2d")) {
                return fail(name, "sound entry without a .2d or .3d suffix");
            }
            for (unsigned k = 0; k < count_; ++k) {
                if (std::strcmp(sounds_[k].name, name) == 0) {
                    return fail(name, "duplicate sound entry across the packs");
                }
            }

            std::unique_ptr<std::uint8_t[]> blob(new (std::nothrow) std::uint8_t[e->dataSize]);
            if (!blob) {
                return fail(name, "out of memory");
            }
            const std::uint64_t readStart = platform::MonotonicMicros();
            const assets::Status status = pack.Read(i, blob.get(), e->dataSize);
            stats_.readMicros += platform::MonotonicMicros() - readStart;
            if (status != assets::Status::Ok) {
                return fail(name, assets::StatusText(status));
            }

            SoundInfo &info = sounds_[count_];
            info = SoundInfo{};
            std::memcpy(info.name, name, nameView.length + 1);
            info.is3d = is3d;
            info.group = GroupOfSoundName(name);
            info.ramBytes = e->dataSize;
            SoundData data;
            if (e->type == kEntryPcm) {
                PcmHeader header;
                if (const char *error = ParsePcmEntry(blob.get(), e->dataSize, e->meta0, e->meta1, header)) {
                    return fail(name, error);
                }
                data.pcm = true;
                data.data = blob.get() + kPcmHeaderBytes; // 16-byte header: the samples are 2-byte aligned
                data.bytes = e->dataSize - static_cast<std::uint32_t>(kPcmHeaderBytes);
                data.frames = header.frames;
                data.rate = header.rate;
                data.channels = header.channels;
                info.pcm = true;
                info.sourceChannels = static_cast<std::uint8_t>(header.sourceChannels);
                stats_.pcm++;
                stats_.pcmBytes += e->dataSize;
            } else {
                data.data = blob.get();
                data.bytes = e->dataSize;
                data.forceMono =
                    is3d; // D-128: a stereo 3D Ogg is mixed to mono while it plays; a mono one is unchanged
                stats_.ogg++;
                stats_.oggBytes += e->dataSize;
            }
            SourceInfo sourceInfo;
            const char *error = nullptr;
            const int source = mixer.CreateSource(data, sourceInfo, error);
            if (source < 0) {
                return fail(name, error != nullptr ? error : "the mixer refused the sound");
            }
            info.source = source;
            info.rate = sourceInfo.rate;
            info.frames = sourceInfo.frames;
            if (info.pcm) {
                info.playChannels = sourceInfo.channels;
            } else {
                info.sourceChannels = sourceInfo.channels;
                info.playChannels = data.forceMono ? 1 : sourceInfo.channels; // a stereo 3D Ogg plays as mono
            }
            blobs_[count_] = std::move(blob);
            (is3d ? stats_.sounds3d : stats_.sounds2d)++;
            ++count_;
            doneBytes += e->dataSize;
            if (hook != nullptr) {
                hook(hookUser, static_cast<float>(doneBytes) / static_cast<float>(totalBytes != 0 ? totalBytes : 1));
            }
        }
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
    stats_.totalMicros = platform::MonotonicMicros() - startUs;
    log.Write("AUDIO: bank sounds=%u (2d %u, 3d %u) pcm=%u (%.2f MiB RAM) ogg=%u (%.2f MiB RAM) read=%" PRIu64
              " ms total=%" PRIu64 " ms\n",
              stats_.sounds, stats_.sounds2d, stats_.sounds3d, stats_.pcm,
              static_cast<double>(stats_.pcmBytes) / 1048576.0, stats_.ogg,
              static_cast<double>(stats_.oggBytes) / 1048576.0, stats_.readMicros / 1000, stats_.totalMicros / 1000);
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
