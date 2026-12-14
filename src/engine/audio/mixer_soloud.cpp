// The SoLoud side of the engine audio (M4 step 4.3, D-141 Proposed). The only file that includes SoLoud headers.
//
// API used: the VitaSDK package `soloud` builds upstream SoLoud at one pinned commit (7b6cb71, SOLOUD_VERSION 111, no
// source patches, NoExceptions and NoRTTI, the vita_homebrew backend and the null driver). Every call below was
// **checked by the maintainer against that version, not yet built** (the S-4 spike,
// tools/platform_probe/audio_test.cpp, ran init, play, isValidVoiceHandle, getAudio / hasEnded and the backend queries
// on the owner's Vita):
//   Soloud::init(flags, VITA_HOMEBREW, rate, buffer, channels), deinit, getVersion, getErrorString, getBackendString
//   (NULL on this backend: guarded), getBackendSamplerate / Channels, play(source, volume, pan, paused, bus), stop,
//   setVolume, setPanAbsolute, setPause, setLooping(handle, bool), isValidVoiceHandle, setMaxActiveVoiceCount
//   (1..1023), setGlobalVolume, getActiveVoiceCount, getVoiceCount; AudioSource::createInstance / mChannels /
//   mBaseSamplerate / setLooping / setInaudibleBehavior; AudioSourceInstance: the old `void getAudio(float *,
//   unsigned)` (planar, channel stride = the sample count, always 512 from the mixer, every sample must be written) and
//   `hasEnded`; WavStream::loadMem(data, length, copy, takeOwnership), WavStream::createInstance,
//   WavStreamInstance(WavStream *) and its getAudio, callable as the base.
// getAudio, hasEnded and instance destructors run with SoLoud's non-recursive audio mutex held: nothing in them calls
// SoLoud (the keep-alive voice below calls only the platform layer). RTTI is off for this file (the package is built
// without it; the probe does the same).

#include "engine/audio/mixer.h"

#include "engine/assets/pack.h"
#include "platform/runtime.h"
#include "platform/thread.h"

#include <soloud.h>
#include <soloud_audiosource.h>
#include <soloud_file.h>
#include <soloud_wavstream.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <vector>

namespace audio {
namespace {

constexpr float kInt16Scale = 1.0f / 32768.0f;
constexpr unsigned kMaxSources = 256;

// --- 16-bit PCM source (plan 12.2: int16 in RAM, half of SoLoud's float Wav) ---------------------------------------
class PcmSource final : public SoLoud::AudioSource {
  public:
    PcmSource(const std::int16_t *samples, std::uint32_t frames, std::uint32_t rate, unsigned channels)
        : samples_(samples), frames_(frames) {
        mChannels = channels;
        mBaseSamplerate = static_cast<float>(rate);
    }
    SoLoud::AudioSourceInstance *createInstance() override;
    const std::int16_t *samples() const { return samples_; }
    std::uint32_t frames() const { return frames_; }
    unsigned channels() const { return mChannels; }
    // LoopSound: the loop mode belongs to the sample, so every voice of it, playing or later, follows
    // (gxsound.cpp:32-34).
    bool looping() const { return loop_.load(std::memory_order_relaxed); }
    void setLoop() { loop_.store(true, std::memory_order_relaxed); }

  private:
    const std::int16_t *samples_;
    std::uint32_t frames_;
    std::atomic<bool> loop_{false};
};

class PcmInstance final : public SoLoud::AudioSourceInstance {
  public:
    explicit PcmInstance(const PcmSource &source) : source_(source) {}

    void getAudio(float *buffer, unsigned requested) override {
        const unsigned channels = source_.channels();
        const std::int16_t *samples = source_.samples();
        const std::uint32_t frames = source_.frames();
        unsigned done = 0;
        while (done < requested) {
            if (cursor_ >= frames) {
                if (!source_.looping()) {
                    break;
                }
                cursor_ = 0; // seamless wrap inside one buffer
            }
            const unsigned n = std::min<std::uint32_t>(requested - done, frames - cursor_);
            for (unsigned c = 0; c < channels; ++c) {
                float *plane = buffer + c * requested + done;
                const std::int16_t *in = samples + static_cast<std::size_t>(cursor_) * channels + c;
                for (unsigned i = 0; i < n; ++i) {
                    plane[i] = static_cast<float>(in[static_cast<std::size_t>(i) * channels]) * kInt16Scale;
                }
            }
            cursor_ += n;
            done += n;
        }
        for (unsigned c = 0; c < channels; ++c) {
            std::fill(buffer + c * requested + done, buffer + (c + 1) * requested, 0.0f);
        }
    }

    bool hasEnded() override { return cursor_ >= source_.frames() && !source_.looping(); }

  private:
    const PcmSource &source_;
    std::uint32_t cursor_ = 0;
};

SoLoud::AudioSourceInstance *PcmSource::createInstance() {
    return new PcmInstance(*this);
}

// --- stereo Ogg played as mono (D-128 owner decision (a): the 3D ambients and radiomusic stay stereo in the pack)
// -------- FMOD mixes a Load3DSound file down to mono when it loads it (gxaudio.cpp:217); the engine does the same
// while the stream decodes: (L + R) / 2 into both planes, so the two channel volumes of the 3D model act on a mono
// signal.
class MonoStreamInstance final : public SoLoud::WavStreamInstance {
  public:
    explicit MonoStreamInstance(SoLoud::WavStream *parent)
        : SoLoud::WavStreamInstance(parent), stereo_(parent->mChannels == 2) {}
    void getAudio(float *buffer, unsigned requested) override {
        SoLoud::WavStreamInstance::getAudio(buffer, requested);
        if (!stereo_) {
            return; // a mono file has one plane: nothing to mix (the bank asks for this class for every 3D Ogg)
        }
        float *left = buffer;
        float *right = buffer + requested;
        for (unsigned i = 0; i < requested; ++i) {
            const float mono = (left[i] + right[i]) * 0.5f;
            left[i] = mono;
            right[i] = mono;
        }
    }

  private:
    bool stereo_;
};

class MonoWavStream final : public SoLoud::WavStream {
  public:
    SoLoud::AudioSourceInstance *createInstance() override { return new MonoStreamInstance(this); }
};

// --- M7 (D-159): the streamed music's file: one raw pack entry read through a read-ahead buffer ---------------------------
// SoLoud's WavStream (loadFile) decodes Vorbis from a SoLoud::File: stb_vorbis asks it for a few bytes at a time, so every call is
// served from `buffer_`, and only a miss reads the next kMusicReadBytes of the entry from the pack (assets::Pack::ReadPart, its own
// file handle, never shared with the loader thread). The calls come from the main thread (MusicLoad parses the headers) and, while the
// voice plays, from the mixer thread only (one voice at a time). A failed read reopens the pack once (a handle can go bad across the
// system's sleep) and tries again; if that fails too the file reads as ended and the voice stops.
// D-176: the counters of every streamed GAME sound together (all their files add to these; the menu track keeps its own per-file ones).
struct GameTotals {
    std::atomic<std::uint32_t> sources{0}, lanes{0}, plays{0}, laneReuses{0}, laneOpens{0}, noLane{0};
    std::atomic<std::uint32_t> reads{0}, readErrors{0}, reopens{0}, maxReadUs{0}, maxStartUs{0};
    std::atomic<std::uint64_t> bytes{0}, ramBytes{0};
};

void RaiseTo(std::atomic<std::uint32_t> &highest, std::uint32_t value) {
    if (value > highest.load(std::memory_order_relaxed)) {
        highest.store(value, std::memory_order_relaxed);
    }
}

class PackStreamFile final : public SoLoud::File {
  public:
    // `entryType`: 0 for the menu track (a raw entry, D-159), 6 for a streamed game sound (D-176). `totals`: the game sounds' shared counters, or null.
    bool Open(const char *packPath, std::uint32_t packId, const char *entryName, std::uint8_t entryType, GameTotals *totals, const char *&error) {
        packPath_ = packPath;
        packId_ = packId;
        entryName_ = entryName;
        entryType_ = entryType;
        totals_ = totals;
        if (!OpenPack(error)) {
            return false;
        }
        bufferStart_ = 0;
        bufferLength_ = 0;
        position_ = 0;
        return true;
    }
    int eof() override { return position_ >= size_ ? 1 : 0; }
    unsigned int read(unsigned char *destination, unsigned int bytes) override {
        unsigned int done = 0;
        while (done < bytes && position_ < size_) {
            if (position_ < bufferStart_ || position_ >= bufferStart_ + bufferLength_) {
                if (!Fill(position_)) {
                    break;
                }
            }
            const std::uint32_t offset = position_ - bufferStart_;
            const std::uint32_t take = std::min<std::uint32_t>(bytes - done, bufferLength_ - offset);
            std::memcpy(destination + done, buffer_ + offset, take);
            done += take;
            position_ += take;
        }
        return done;
    }
    unsigned int length() override { return size_; }
    // D-176: reads the entry's first block into the read-ahead buffer now, so that the first voice's decoder opens (headers, first
    // packets) from memory on the control thread instead of waiting for the card. True if the block is there afterwards.
    bool Prime() {
        position_ = 0;
        return (bufferLength_ != 0 && bufferStart_ == 0) || Fill(0);
    }
    // RAM this file holds: the read-ahead block, the object, and the pack's table of contents (its strings are not counted).
    std::uint64_t RamBytes() const { return sizeof(PackStreamFile) + static_cast<std::uint64_t>(pack_.EntryCount()) * sizeof(assets::Entry); }
    void seek(int offset) override {
        position_ = offset < 0 ? 0u : std::min<std::uint32_t>(static_cast<std::uint32_t>(offset), size_);
    }
    unsigned int pos() override { return position_; }
    MusicStats Stats() const {
        MusicStats s;
        s.reads = reads_.load(std::memory_order_relaxed);
        s.readErrors = readErrors_.load(std::memory_order_relaxed);
        s.reopens = reopens_.load(std::memory_order_relaxed);
        s.maxReadUs = maxReadUs_.load(std::memory_order_relaxed);
        s.bytes = bytes_.load(std::memory_order_relaxed);
        return s;
    }

  private:
    bool OpenPack(const char *&error) {
        const assets::Status opened = pack_.Open(packPath_, packId_);
        if (opened != assets::Status::Ok) {
            error = assets::StatusText(opened);
            return false;
        }
        index_ = pack_.Find(entryName_);
        const assets::Entry *e = index_ == assets::Pack::kNotFound ? nullptr : pack_.At(index_);
        if (e == nullptr || e->type != entryType_) { // a raw entry (tools/assets/port_streams.py) or an ogg_stream entry (music_streams.py)
            error = e == nullptr ? "the entry is not in the pack" : "the entry is not of the stream type expected";
            pack_.Close();
            return false;
        }
        size_ = e->dataSize;
        return true;
    }
    bool Fill(std::uint32_t at) {
        const std::uint32_t want = std::min<std::uint32_t>(kMusicReadBytes, size_ - at);
        const std::uint64_t start = platform::MonotonicMicros();
        bool ok = pack_.ReadPart(index_, at, buffer_, want) == assets::Status::Ok;
        if (!ok) {
            const char *error = nullptr;
            reopens_.fetch_add(1, std::memory_order_relaxed);
            if (totals_ != nullptr) {
                totals_->reopens.fetch_add(1, std::memory_order_relaxed);
            }
            ok = OpenPack(error) && pack_.ReadPart(index_, at, buffer_, want) == assets::Status::Ok;
        }
        const std::uint32_t us = static_cast<std::uint32_t>(platform::MonotonicMicros() - start);
        RaiseTo(maxReadUs_, us);
        if (totals_ != nullptr) {
            RaiseTo(totals_->maxReadUs, us);
        }
        if (!ok) {
            readErrors_.fetch_add(1, std::memory_order_relaxed);
            if (totals_ != nullptr) {
                totals_->readErrors.fetch_add(1, std::memory_order_relaxed);
            }
            bufferLength_ = 0;
            position_ = size_; // ends the stream: the voice stops instead of playing garbage
            return false;
        }
        reads_.fetch_add(1, std::memory_order_relaxed);
        bytes_.fetch_add(want, std::memory_order_relaxed);
        if (totals_ != nullptr) {
            totals_->reads.fetch_add(1, std::memory_order_relaxed);
            totals_->bytes.fetch_add(want, std::memory_order_relaxed);
        }
        bufferStart_ = at;
        bufferLength_ = want;
        return true;
    }

    assets::Pack pack_;
    GameTotals *totals_ = nullptr;
    std::uint8_t entryType_ = 0;
    const char *packPath_ = nullptr;
    const char *entryName_ = nullptr;
    std::uint32_t packId_ = 0;
    std::uint32_t index_ = assets::Pack::kNotFound;
    std::uint32_t size_ = 0;
    std::uint32_t position_ = 0;
    std::uint32_t bufferStart_ = 0, bufferLength_ = 0;
    unsigned char buffer_[kMusicReadBytes];
    std::atomic<std::uint32_t> reads_{0}, readErrors_{0}, reopens_{0}, maxReadUs_{0};
    std::atomic<std::uint64_t> bytes_{0};
};

// D-176: one voice's worth of a streamed game sound: its own file (a pack handle and a read-ahead block) and its own WavStream over it.
// A WavStream shares its one File between all its voices (SoLoud 111), and the game does play one music source on two voices at once
// (`ChaseSFX` as the chase channel and the music channel; a `MusicChannel` handle that is overwritten while the old voice plays on), so a
// source owns one lane per simultaneous voice: lanes are made when a play finds none idle and are kept (never freed during play).
struct StreamLane {
    PackStreamFile file;                 // declared first: destroyed after `wav`
    std::unique_ptr<SoLoud::WavStream> wav;
    Voice voice = 0;                     // the control thread's; a lane is idle when this voice is not (or no longer) valid
};

// --- the keep-alive voice: silence that never ends, and the evidence about the mixer thread
// ----------------------------
class KeepAliveInstance final : public SoLoud::AudioSourceInstance {
  public:
    explicit KeepAliveInstance(MixerShared &shared) : shared_(shared) {}
    void getAudio(float *buffer, unsigned requested) override {
        std::fill(buffer, buffer + requested, 0.0f);
        const std::uint64_t now = platform::MonotonicMicros();
        if (shared_.mixerThread.load(std::memory_order_relaxed) == 0) {
            shared_.mixerThread.store(platform::CurrentThreadId(), std::memory_order_release);
        }
        if (last_ != 0) {
            const std::uint64_t gap = now - last_;
            const std::uint32_t gap32 = gap > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<std::uint32_t>(gap);
            if (gap32 > shared_.maxGapUs.load(std::memory_order_relaxed)) {
                shared_.maxGapUs.store(gap32, std::memory_order_relaxed);
            }
            if (gap32 > kLateGapUs) {
                shared_.lateGaps.fetch_add(1, std::memory_order_relaxed);
            }
        }
        last_ = now;
        shared_.callbacks.fetch_add(1, std::memory_order_relaxed);
    }
    bool hasEnded() override { return false; }

  private:
    MixerShared &shared_;
    std::uint64_t last_ = 0;
};

class KeepAliveSource final : public SoLoud::AudioSource {
  public:
    explicit KeepAliveSource(MixerShared &shared) : shared_(shared) {
        mChannels = 1;
        mBaseSamplerate = static_cast<float>(kMixerRate);
    }
    SoLoud::AudioSourceInstance *createInstance() override { return new KeepAliveInstance(shared_); }

  private:
    MixerShared &shared_;
};

// --- the PCM stream of the boot video (M6 step 6.6, D-154) --------------------------------------------------------------
// The video's audio is decoded by the system (sceAvPlayer) and handed over as interleaved 16-bit PCM by a feeder thread; SoLoud
// resamples it (the stream's own rate, normally 48 kHz, to the mixer's 44.1 kHz) and mixes it like any voice. A single-producer /
// single-consumer ring of frames: the feeder writes `write_`, the mixer thread reads `read_`; nothing locks. When the ring is
// empty the voice plays silence (it never ends by itself: the caller stops it).
constexpr unsigned kStreamRingFrames = 32768; // a power of two: 0.68 s at 48 kHz

class StreamSource final : public SoLoud::AudioSource {
  public:
    StreamSource(unsigned rate, unsigned channels)
        : ring_(new std::int16_t[static_cast<std::size_t>(kStreamRingFrames) * channels]), channels_(channels) {
        mChannels = channels;
        mBaseSamplerate = static_cast<float>(rate);
    }
    SoLoud::AudioSourceInstance *createInstance() override;

    // The feeder thread.
    unsigned push(const std::int16_t *in, unsigned frames) {
        const std::uint32_t w = write_.load(std::memory_order_relaxed);
        const std::uint32_t r = read_.load(std::memory_order_acquire);
        const std::uint32_t room = kStreamRingFrames - (w - r);
        const unsigned n = frames < room ? frames : room;
        for (unsigned i = 0; i < n; ++i) {
            std::int16_t *out = ring_.get() + static_cast<std::size_t>((w + i) & (kStreamRingFrames - 1)) * channels_;
            for (unsigned c = 0; c < channels_; ++c) {
                out[c] = in[static_cast<std::size_t>(i) * channels_ + c];
            }
        }
        write_.store(w + n, std::memory_order_release);
        pushed_.fetch_add(n, std::memory_order_relaxed);
        dropped_.fetch_add(frames - n, std::memory_order_relaxed); // counted for the log; the feeder offers what was refused again
        started_.store(true, std::memory_order_relaxed);
        return n;
    }
    unsigned queued() const { return write_.load(std::memory_order_relaxed) - read_.load(std::memory_order_relaxed); }
    // The mixer thread: fills `planes` (planar, `stride` floats per channel) with up to `want` frames; returns how many.
    unsigned pop(float *planes, unsigned stride, unsigned want) {
        const std::uint32_t r = read_.load(std::memory_order_relaxed);
        const std::uint32_t w = write_.load(std::memory_order_acquire);
        const std::uint32_t have = w - r;
        const unsigned n = want < have ? want : have;
        for (unsigned i = 0; i < n; ++i) {
            const std::int16_t *in = ring_.get() + static_cast<std::size_t>((r + i) & (kStreamRingFrames - 1)) * channels_;
            for (unsigned c = 0; c < channels_; ++c) {
                planes[static_cast<std::size_t>(c) * stride + i] = static_cast<float>(in[c]) * kInt16Scale;
            }
        }
        read_.store(r + n, std::memory_order_release);
        played_.fetch_add(n, std::memory_order_relaxed);
        if (n < want && started_.load(std::memory_order_relaxed)) {
            underruns_.fetch_add(1, std::memory_order_relaxed);
        }
        return n;
    }
    unsigned channels() const { return channels_; }
    StreamStats stats() const {
        StreamStats s;
        s.pushedFrames = pushed_.load(std::memory_order_relaxed);
        s.playedFrames = played_.load(std::memory_order_relaxed);
        s.droppedFrames = dropped_.load(std::memory_order_relaxed);
        s.underruns = underruns_.load(std::memory_order_relaxed);
        s.queuedFrames = write_.load(std::memory_order_relaxed) - read_.load(std::memory_order_relaxed);
        return s;
    }

  private:
    std::unique_ptr<std::int16_t[]> ring_;
    unsigned channels_;
    std::atomic<std::uint32_t> write_{0}, read_{0};
    std::atomic<std::uint32_t> pushed_{0}, played_{0}, dropped_{0}, underruns_{0};
    std::atomic<bool> started_{false};
};

class StreamInstance final : public SoLoud::AudioSourceInstance {
  public:
    explicit StreamInstance(StreamSource &source) : source_(source) {}
    void getAudio(float *buffer, unsigned requested) override {
        const unsigned channels = source_.channels();
        const unsigned got = source_.pop(buffer, requested, requested);
        for (unsigned c = 0; c < channels; ++c) {
            std::fill(buffer + c * requested + got, buffer + (c + 1) * requested, 0.0f);
        }
    }
    bool hasEnded() override { return false; }

  private:
    StreamSource &source_;
};

SoLoud::AudioSourceInstance *StreamSource::createInstance() {
    return new StreamInstance(*this);
}

} // namespace

struct Mixer::Impl {
    SoLoud::Soloud soloud;
    MixerShared shared;
    GameTotals gameTotals; // D-176: before `sources`, so that the lanes' files never outlive the counters they add to
    bool ready = false;
    std::unique_ptr<KeepAliveSource> keepAlive;
    struct Source {
        std::unique_ptr<SoLoud::AudioSource> source; // null for a streamed source (its lanes hold the WavStreams)
        PcmSource *pcm = nullptr;            // set for a pcm source
        SoLoud::WavStream *stream = nullptr; // set for an Ogg source from memory
        // D-176: a streamed source (SoundData::stream)
        bool streamed = false;
        bool loop = false; // LoopSound: every later lane voice loops (the playing ones through LoopVoice)
        const char *packPath = nullptr;
        std::uint32_t packId = 0;
        const char *entryName = nullptr;
        std::vector<std::unique_ptr<StreamLane>> lanes;
    };
    std::vector<Source> sources;
    // M6 step 6.6: the boot video's PCM stream (one at a time) and its voice
    std::unique_ptr<StreamSource> stream;
    SoLoud::handle streamVoice = 0;
    StreamStats lastStreamStats;
    // M7 (D-159): the streamed music. Declared after `soloud`: destroyed before it (the WavStream stops its voices first), and the
    // file after the WavStream that reads it.
    std::unique_ptr<PackStreamFile> musicFile[kMusicSlots];
    std::unique_ptr<SoLoud::WavStream> music[kMusicSlots];
    std::atomic<std::uint32_t> musicStartUs[kMusicSlots] = {{0}, {0}};
};

Mixer::Mixer() : impl_(new Impl) {}
Mixer::~Mixer() {
    Shutdown();
}

bool Mixer::Ready() const {
    return impl_->ready;
}

bool Mixer::Init(unsigned maxActiveVoices, platform::Log &log) {
    Impl &d = *impl_;
    if (d.ready) {
        return true;
    }
    d.sources.reserve(kMaxSources);
    // The S-4 settings, proven on the Vita (D-102): CLIP_ROUNDOFF, VITA_HOMEBREW, 44.1 kHz, 1024 frames, stereo.
    const SoLoud::result result =
        d.soloud.init(SoLoud::Soloud::CLIP_ROUNDOFF, SoLoud::Soloud::VITA_HOMEBREW, kMixerRate, kMixerBufferFrames, 2);
    if (result != 0) {
        log.Write("AUDIO: FAIL SoLoud init returned %d (%s)\n", static_cast<int>(result),
                  d.soloud.getErrorString(result));
        log.Flush();
        return false;
    }
    const char *backend = d.soloud.getBackendString(); // NULL on the Vita backend
    // One more than the game's voices: the keep-alive voice takes one of the active places.
    const SoLoud::result maxResult = d.soloud.setMaxActiveVoiceCount(maxActiveVoices + 1);
    log.Write("AUDIO: SoLoud %u backend=%s %u Hz %u channels buffer=%u frames max_active_voices=%u (set result %d)\n",
              static_cast<unsigned>(d.soloud.getVersion()), backend != nullptr ? backend : "?",
              static_cast<unsigned>(d.soloud.getBackendSamplerate()),
              static_cast<unsigned>(d.soloud.getBackendChannels()), kMixerBufferFrames, maxActiveVoices,
              static_cast<int>(maxResult));
    log.Flush();
    d.keepAlive.reset(new KeepAliveSource(d.shared));
    d.keepAlive->setInaudibleBehavior(true, false);
    const SoLoud::handle keepAliveVoice = d.soloud.play(*d.keepAlive, 1.0f, 0.0f);
    if (keepAliveVoice == 0 || !d.soloud.isValidVoiceHandle(keepAliveVoice)) {
        log.Write("AUDIO: FAIL the keep-alive voice did not start\n");
        log.Flush();
        d.soloud.deinit();
        return false;
    }
    d.ready = true;
    return true;
}

void Mixer::Shutdown() {
    Impl &d = *impl_;
    if (!d.ready) {
        return;
    }
    // Order: deinit first (it stops every voice and ends the mixer thread, so nothing mixes a source any more), then
    // the sources go while the Soloud object still exists (Impl declares `soloud` before `sources`, so it is also
    // destroyed after them). An AudioSource's destructor calls stop on the Soloud object; no voice and no thread is
    // left to race with it.
    d.soloud.deinit();
    d.sources.clear();
    for (int i = 0; i < kMusicSlots; ++i) {
        d.music[i].reset();
        d.musicFile[i].reset();
    }
    d.keepAlive.reset();
    d.ready = false;
}

namespace {

// Builds the SoLoud source of one sound (shared by CreateSource and ReplaceSource). `entry.source` is null on failure.
bool MakeSource(const SoundData &sound, SourceInfo &info, const char *&error, PcmSource *&pcmOut,
                SoLoud::WavStream *&streamOut, std::unique_ptr<SoLoud::AudioSource> &out) {
    error = nullptr;
    pcmOut = nullptr;
    streamOut = nullptr;
    if (sound.data == nullptr) {
        error = "no sound data";
        return false;
    }
    if (sound.pcm) {
        if (sound.channels < 1 || sound.channels > 2 || sound.frames == 0) {
            error = "bad pcm description";
            return false;
        }
        pcmOut =
            new PcmSource(reinterpret_cast<const std::int16_t *>(sound.data), sound.frames, sound.rate, sound.channels);
        out.reset(pcmOut);
        info.rate = sound.rate;
        info.channels = sound.channels;
        info.frames = sound.frames;
    } else {
        // Ogg from memory: compressed in RAM, decoded on the mixer thread while it plays (plan 12.2).
        std::unique_ptr<SoLoud::WavStream> stream(sound.forceMono ? new MonoWavStream : new SoLoud::WavStream);
        const SoLoud::result result = stream->loadMem(const_cast<unsigned char *>(sound.data), sound.bytes,
                                                      /*aCopy*/ false, /*aTakeOwnership*/ false);
        if (result != 0) {
            error = "SoLoud could not open the Ogg";
            return false;
        }
        info.rate = static_cast<std::uint32_t>(stream->mBaseSamplerate);
        info.channels = static_cast<std::uint8_t>(stream->mChannels);
        info.frames = 0;
        streamOut = stream.get();
        out.reset(stream.release());
    }
    out->setInaudibleBehavior(true, false); // a voice at volume 0 keeps playing (FMOD does: game.bb:713, 4057)
    return true;
}

// D-176: makes one lane of a streamed source and appends it to `lanes`: opens the entry on its own pack handle and parses the Ogg (the
// headers and the length read the first and the last block of the entry). Null with `error` set on failure.
StreamLane *OpenLane(GameTotals &totals, std::vector<std::unique_ptr<StreamLane>> &lanes, const char *packPath, std::uint32_t packId,
                     const char *entryName, bool loop, const char *&error) {
    std::unique_ptr<StreamLane> lane(new StreamLane);
    if (!lane->file.Open(packPath, packId, entryName, 6, &totals, error)) {
        return nullptr;
    }
    lane->wav.reset(new SoLoud::WavStream);
    if (lane->wav->loadFile(&lane->file) != 0) {
        error = "SoLoud could not open the Ogg";
        return nullptr;
    }
    lane->wav->setLooping(loop);
    lane->wav->setInaudibleBehavior(true, false); // a voice at volume 0 keeps playing (FMOD does: game.bb:713, 4057)
    if (!lane->file.Prime()) {
        error = "the first block of the entry could not be read";
        return nullptr;
    }
    totals.lanes.fetch_add(1, std::memory_order_relaxed);
    totals.ramBytes.fetch_add(lane->file.RamBytes(), std::memory_order_relaxed);
    lanes.push_back(std::move(lane));
    return lanes.back().get();
}

} // namespace

int Mixer::CreateSource(const SoundData &sound, SourceInfo &info, const char *&error) {
    Impl &d = *impl_;
    error = nullptr;
    if (!d.ready || d.sources.size() >= kMaxSources || (sound.data == nullptr && !sound.stream)) {
        error = "mixer not ready or full";
        return -1;
    }
    Impl::Source entry;
    if (sound.stream) {
        entry.streamed = true;
        entry.packPath = sound.packPath;
        entry.packId = sound.packId;
        entry.entryName = sound.entryName;
        StreamLane *lane = OpenLane(d.gameTotals, entry.lanes, entry.packPath, entry.packId, entry.entryName, false, error);
        if (lane == nullptr) {
            return -1;
        }
        info.rate = static_cast<std::uint32_t>(lane->wav->mBaseSamplerate);
        info.channels = static_cast<std::uint8_t>(lane->wav->mChannels);
        info.frames = 0;
        d.gameTotals.sources.fetch_add(1, std::memory_order_relaxed);
    } else if (!MakeSource(sound, info, error, entry.pcm, entry.stream, entry.source)) {
        return -1;
    }
    d.sources.push_back(std::move(entry));
    return static_cast<int>(d.sources.size()) - 1;
}

bool Mixer::ReplaceSource(int source, const SoundData &sound, bool loop, SourceInfo &info, const char *&error) {
    Impl &d = *impl_;
    error = nullptr;
    if (!d.ready || source < 0 || static_cast<std::size_t>(source) >= d.sources.size()) {
        error = "no such source";
        return false;
    }
    if (sound.stream || d.sources[static_cast<std::size_t>(source)].streamed) { // the language packs hold no streamed sound (the bank refuses it)
        error = "a streamed sound cannot be replaced";
        return false;
    }
    Impl::Source entry;
    if (!MakeSource(sound, info, error, entry.pcm, entry.stream, entry.source)) {
        return false;
    }
    if (loop) { // LoopSound belongs to the sample (gxsound.cpp:32-34): the new one keeps it
        if (entry.pcm != nullptr) {
            entry.pcm->setLoop();
        } else {
            entry.source->setLooping(true);
        }
    }
    // The old source goes here: SoLoud stops every voice of it first (AudioSource's destructor), under its own audio lock.
    d.sources[static_cast<std::size_t>(source)] = std::move(entry);
    return true;
}

Voice Mixer::Play(int source, float volume, float left, float right, bool startPaused) {
    Impl &d = *impl_;
    if (!d.ready || source < 0 || static_cast<std::size_t>(source) >= d.sources.size()) {
        return 0;
    }
    Impl::Source &entry = d.sources[static_cast<std::size_t>(source)];
    const std::uint64_t startUs = platform::MonotonicMicros();
    StreamLane *lane = nullptr;
    if (entry.streamed) {
        // D-176: an idle lane of the source (its last voice has ended or was stopped: its handle is no longer valid, so SoLoud has already
        // removed the voice's instance and nothing reads the lane's file), else a new lane for this overlapping voice.
        for (const std::unique_ptr<StreamLane> &candidate : entry.lanes) {
            if (candidate->voice == 0 || !d.soloud.isValidVoiceHandle(candidate->voice)) {
                lane = candidate.get();
                d.gameTotals.laneReuses.fetch_add(1, std::memory_order_relaxed);
                break;
            }
        }
        if (lane == nullptr) {
            const char *error = nullptr;
            if (entry.lanes.size() >= kMaxLanesPerSource) {
                d.gameTotals.noLane.fetch_add(1, std::memory_order_relaxed); // the caller counts it as a play that failed, like "no free voice"
                return 0;
            }
            lane = OpenLane(d.gameTotals, entry.lanes, entry.packPath, entry.packId, entry.entryName, entry.loop, error);
            if (lane == nullptr) {
                return 0;
            }
            d.gameTotals.laneOpens.fetch_add(1, std::memory_order_relaxed);
        }
        lane->wav->setLooping(entry.loop);
        d.gameTotals.plays.fetch_add(1, std::memory_order_relaxed);
    }
    SoLoud::AudioSource &src = lane != nullptr ? static_cast<SoLoud::AudioSource &>(*lane->wav) : *entry.source;
    // Created paused, set up, then released: the first buffer is never mixed with the wrong gains (the same order as
    // gxaudio.cpp:202-205, which plays an emitted sound paused, sets its 3D attributes, then unpauses).
    // play() returns UNKNOWN_ERROR (7), not 0, when no voice is free (only possible when every voice is protected): a
    // handle that is not valid is a failure.
    const SoLoud::handle voice = d.soloud.play(src, 1.0f, 0.0f, true);
    if (lane != nullptr) {
        lane->voice = voice != 0 && d.soloud.isValidVoiceHandle(voice) ? voice : 0;
        // the instance is made inside play(): the Ogg's headers and the first block are read here, on the control thread
        RaiseTo(d.gameTotals.maxStartUs, static_cast<std::uint32_t>(platform::MonotonicMicros() - startUs));
    }
    if (voice == 0 || !d.soloud.isValidVoiceHandle(voice)) {
        return 0;
    }
    d.soloud.setVolume(voice, volume);
    d.soloud.setPanAbsolute(voice, left, right);
    if (!startPaused) {
        d.soloud.setPause(voice, false);
    }
    return voice;
}

void Mixer::Stop(Voice voice) {
    impl_->soloud.stop(voice);
}

bool Mixer::IsPlaying(Voice voice) {
    return voice != 0 && impl_->soloud.isValidVoiceHandle(voice);
}

void Mixer::SetGains(Voice voice, float volume, float left, float right) {
    impl_->soloud.setVolume(voice, volume);
    impl_->soloud.setPanAbsolute(voice, left, right);
}

void Mixer::SetPause(Voice voice, bool paused) {
    impl_->soloud.setPause(voice, paused);
}

void Mixer::LoopSource(int source) {
    Impl &d = *impl_;
    if (source < 0 || static_cast<std::size_t>(source) >= d.sources.size()) {
        return;
    }
    Impl::Source &s = d.sources[static_cast<std::size_t>(source)];
    if (s.streamed) { // D-176: the loop mode belongs to the sound: every lane's later voices loop (the playing ones: LoopVoice)
        s.loop = true;
        for (const std::unique_ptr<StreamLane> &lane : s.lanes) {
            lane->wav->setLooping(true);
        }
    } else if (s.pcm != nullptr) {
        s.pcm->setLoop();
    } else {
        s.source->setLooping(true);
    }
}

void Mixer::LoopVoice(int source, Voice voice) {
    Impl &d = *impl_;
    if (source < 0 || static_cast<std::size_t>(source) >= d.sources.size()) {
        return;
    }
    const Impl::Source &s = d.sources[static_cast<std::size_t>(source)];
    if (s.stream != nullptr || s.streamed) {
        d.soloud.setLooping(voice, true); // a pcm voice reads the source's flag
    }
}

void Mixer::SetGlobalVolume(float volume) {
    impl_->soloud.setGlobalVolume(volume);
}

unsigned Mixer::ActiveVoices() {
    return impl_->ready ? impl_->soloud.getActiveVoiceCount() : 0u;
}

unsigned Mixer::VoiceCount() {
    return impl_->ready ? impl_->soloud.getVoiceCount() : 0u;
}

bool Mixer::StreamStart(unsigned rate, unsigned channels, float volume, platform::Log &log) {
    Impl &d = *impl_;
    if (!d.ready || channels < 1 || channels > 2 || rate < 8000 || rate > 96000) {
        log.Write("AUDIO: video stream not started (mixer ready %d, %u channels, %u Hz)\n", d.ready ? 1 : 0, channels, rate);
        log.Flush();
        return false;
    }
    StreamStop();
    d.stream.reset(new StreamSource(rate, channels));
    d.stream->setInaudibleBehavior(true, false);
    d.streamVoice = d.soloud.play(*d.stream, volume, 0.0f, true);
    if (d.streamVoice == 0 || !d.soloud.isValidVoiceHandle(d.streamVoice)) {
        d.streamVoice = 0;
        d.stream.reset();
        log.Write("AUDIO: video stream not started (SoLoud gave no voice)\n");
        log.Flush();
        return false;
    }
    d.soloud.setPanAbsolute(d.streamVoice, 1.0f, 1.0f);
    d.soloud.setPause(d.streamVoice, false);
    log.Write("AUDIO: video stream started: %u Hz %u channels, ring %u frames, volume %.2f\n", rate, channels,
              kStreamRingFrames, static_cast<double>(volume));
    log.Flush();
    return true;
}

unsigned Mixer::StreamPush(const std::int16_t *interleaved, unsigned frames) {
    if (impl_->stream != nullptr && interleaved != nullptr && frames != 0) {
        return impl_->stream->push(interleaved, frames);
    }
    return 0;
}

unsigned Mixer::StreamQueued() const {
    return impl_->stream != nullptr ? impl_->stream->queued() : 0u;
}

void Mixer::StreamPause(bool paused) {
    if (impl_->streamVoice != 0) {
        impl_->soloud.setPause(impl_->streamVoice, paused);
    }
}

void Mixer::StreamStop() {
    Impl &d = *impl_;
    if (d.streamVoice != 0) {
        d.soloud.stop(d.streamVoice);
        d.streamVoice = 0;
    }
    if (d.stream != nullptr) {
        d.lastStreamStats = d.stream->stats();
        d.stream.reset();
    }
}

StreamStats Mixer::StreamStatistics() const {
    const Impl &d = *impl_;
    return d.stream != nullptr ? d.stream->stats() : d.lastStreamStats;
}

GameStreamStats Mixer::GameStreams() const {
    const GameTotals &t = impl_->gameTotals;
    GameStreamStats s;
    s.sources = t.sources.load(std::memory_order_relaxed);
    s.lanes = t.lanes.load(std::memory_order_relaxed);
    s.plays = t.plays.load(std::memory_order_relaxed);
    s.laneReuses = t.laneReuses.load(std::memory_order_relaxed);
    s.laneOpens = t.laneOpens.load(std::memory_order_relaxed);
    s.noLane = t.noLane.load(std::memory_order_relaxed);
    s.reads = t.reads.load(std::memory_order_relaxed);
    s.readErrors = t.readErrors.load(std::memory_order_relaxed);
    s.reopens = t.reopens.load(std::memory_order_relaxed);
    s.maxReadUs = t.maxReadUs.load(std::memory_order_relaxed);
    s.maxStartUs = t.maxStartUs.load(std::memory_order_relaxed);
    s.bytes = t.bytes.load(std::memory_order_relaxed);
    s.ramBytes = t.ramBytes.load(std::memory_order_relaxed);
    return s;
}

const MixerShared &Mixer::Shared() const {
    return impl_->shared;
}

bool Mixer::MusicLoad(int slot, const char *packPath, std::uint32_t packId, const char *entryName, bool loop, platform::Log &log) {
    Impl &d = *impl_;
    if (!d.ready || slot < 0 || slot >= kMusicSlots || d.music[slot]) {
        return d.ready && slot >= 0 && slot < kMusicSlots && d.music[slot] != nullptr;
    }
    std::unique_ptr<PackStreamFile> file(new PackStreamFile);
    const char *error = nullptr;
    if (!file->Open(packPath, packId, entryName, 0, nullptr, error)) {
        log.Write("AUDIO: FAIL music stream %s in %s: %s\n", entryName, packPath, error != nullptr ? error : "?");
        log.Flush();
        return false;
    }
    std::unique_ptr<SoLoud::WavStream> music(new SoLoud::WavStream);
    const std::uint64_t start = platform::MonotonicMicros();
    const SoLoud::result result = music->loadFile(file.get());
    const std::uint64_t took = platform::MonotonicMicros() - start;
    if (result != 0) {
        log.Write("AUDIO: FAIL music stream %s: SoLoud could not open the Ogg (%d %s)\n", entryName, static_cast<int>(result),
                  d.soloud.getErrorString(result));
        log.Flush();
        return false;
    }
    music->setLooping(loop);
    music->setInaudibleBehavior(true, false);
    log.Write("AUDIO: music stream %d %s: %u bytes, %.0f Hz, %u channels, %.1f s, %s, read-ahead %u KiB, streamed from %s (not in RAM); "
              "opened in %u us\n",
              slot, entryName, file->length(), static_cast<double>(music->mBaseSamplerate), static_cast<unsigned>(music->mChannels),
              static_cast<double>(music->getLength()), loop ? "looped" : "played once", kMusicReadBytes / 1024, packPath,
              static_cast<unsigned>(took));
    log.Flush();
    d.musicFile[slot] = std::move(file);
    d.music[slot] = std::move(music);
    return true;
}

bool Mixer::MusicLoaded(int slot) const {
    return slot >= 0 && slot < kMusicSlots && impl_->music[slot] != nullptr;
}

Voice Mixer::MusicPlay(int slot, float volume, bool startPaused) {
    Impl &d = *impl_;
    if (!d.ready || !MusicLoaded(slot)) {
        return 0;
    }
    // play() creates the voice's instance (stb_vorbis opens the stream: the headers and the first 64 KiB are read here, on the
    // control thread) before it takes SoLoud's lock; the mixer thread only decodes after the voice is unpaused.
    const std::uint64_t start = platform::MonotonicMicros();
    const SoLoud::handle voice = d.soloud.play(*d.music[slot], 1.0f, 0.0f, true);
    d.musicStartUs[slot].store(static_cast<std::uint32_t>(platform::MonotonicMicros() - start), std::memory_order_relaxed);
    if (voice == 0 || !d.soloud.isValidVoiceHandle(voice)) {
        return 0;
    }
    d.soloud.setVolume(voice, volume);
    if (!startPaused) {
        d.soloud.setPause(voice, false);
    }
    return voice;
}

double Mixer::MusicLength(int slot) const {
    return MusicLoaded(slot) ? static_cast<double>(impl_->music[slot]->getLength()) : 0.0;
}

double Mixer::VoiceTime(Voice voice) {
    return static_cast<double>(impl_->soloud.getStreamTime(voice));
}

MusicStats Mixer::MusicStatistics(int slot) const {
    if (!MusicLoaded(slot)) {
        return MusicStats{};
    }
    MusicStats s = impl_->musicFile[slot]->Stats();
    s.lastStartUs = impl_->musicStartUs[slot].load(std::memory_order_relaxed);
    return s;
}

} // namespace audio
