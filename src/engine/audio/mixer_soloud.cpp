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

#include "engine/audio/stream_cache.h"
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

// --- M7 (D-159), D-176, D-187: the streamed sounds: Ogg entries decoded by SoLoud straight from a pack while they play ------
// The decoder runs on SoLoud's mixer thread with SoLoud's audio lock held, so NOTHING here reads the card there. A SoLoud::File
// over a read-ahead in RAM (stream_cache.h) serves it; the mixer's reader thread fills that read-ahead. A voice whose data is
// late plays silence, leaves its decoder where it is, and fades back in when the data is there. The decoder must never be
// given less than it asks for: this SoLoud's WavStreamInstance::getAudio asks for further frames until it has reached the
// length of the stream, so a file that reads as ended before that would hold the mixer thread in that loop for good.
constexpr std::uint32_t kReaderIdleUs = 20000;  // the reader looks for work every 20 ms
constexpr std::uint32_t kRampFrames = 4410;     // 100 ms: the fade back in after silence

// D-176: the counters of every streamed GAME sound together (the menu track keeps its own per-voice ones).
struct GameTotals {
    std::atomic<std::uint32_t> sources{0}, lanes{0}, plays{0}, laneReuses{0}, laneOpens{0}, noLane{0}, maxStartUs{0};
    std::atomic<std::uint64_t> ramBytes{0};
    StreamCounters io;
};

void RaiseTo(std::atomic<std::uint32_t> &highest, std::uint32_t value) {
    if (value > highest.load(std::memory_order_relaxed)) {
        highest.store(value, std::memory_order_relaxed);
    }
}

class PackStreamFile final : public SoLoud::File {
  public:
    PackStreamFile(StreamEntry &entry, StreamCounters *total) : cache(entry, total) {}
    int eof() override { return position_ >= length() ? 1 : 0; }
    unsigned int read(unsigned char *destination, unsigned int bytes) override {
        unsigned int done = 0;
        while (done < bytes && position_ < length()) {
            // `direct`: the parse on the loading thread, before the reader knows this file: what is missing is read here
            while (direct && !cache.Ready(position_, std::min<std::uint32_t>(bytes - done, kStreamBlockBytes))) {
                if (cache.Fill() != StreamCache::Step::Filled) {
                    break;
                }
            }
            const std::uint32_t got = cache.Read(position_, destination + done, bytes - done);
            if (got == 0) {
                break;
            }
            done += got;
            position_ += got;
        }
        return done;
    }
    unsigned int length() override { return cache.entry().Size(); }
    void seek(int offset) override {
        position_ = offset < 0 ? 0u : std::min<std::uint32_t>(static_cast<std::uint32_t>(offset), length());
    }
    unsigned int pos() override { return position_; }
    bool Ready(std::uint32_t bytes) { return cache.Ready(position_, bytes); }

    StreamCache cache;
    bool direct = false;

  private:
    std::uint32_t position_ = 0;
};

// One voice of a stream: SoLoud's Vorbis instance behind a gate.
class GatedStreamInstance final : public SoLoud::WavStreamInstance {
  public:
    GatedStreamInstance(SoLoud::WavStream *parent, PackStreamFile &file)
        : SoLoud::WavStreamInstance(parent), file_(file), planes_(parent->mChannels) {
        file_.cache.silentFrames.store(0, std::memory_order_relaxed);
        file_.cache.starving.store(false, std::memory_order_relaxed);
        file_.cache.playing.store(true, std::memory_order_relaxed);
    }
    ~GatedStreamInstance() override {
        file_.cache.starving.store(false, std::memory_order_relaxed);
        file_.cache.playing.store(false, std::memory_order_relaxed);
        file_.cache.Want(0); // the next voice starts at 0: the reader gets what follows the head ready for it
    }
    void getAudio(float *buffer, unsigned requested) override {
        StreamCache &cache = file_.cache;
        if (starved_) {
            if (!file_.Ready(kStreamResumeReserve)) {
                Silence(buffer, requested);
                return;
            }
            starved_ = false;
            ramp_ = 0;
            cache.starving.store(false, std::memory_order_relaxed);
        } else if (!file_.Ready(kStreamDecodeReserve)) {
            starved_ = true;
            cache.starving.store(true, std::memory_order_relaxed);
            cache.starves.fetch_add(1, std::memory_order_relaxed);
            if (ramp_ >= kRampFrames && file_.Ready(kStreamLastReserve)) { // one last buffer, fading out: no click
                SoLoud::WavStreamInstance::getAudio(buffer, requested);
                for (unsigned c = 0; c < planes_; ++c) {
                    for (unsigned i = 0; i < requested; ++i) {
                        buffer[c * requested + i] *= static_cast<float>(requested - i) / static_cast<float>(requested);
                    }
                }
            } else {
                Silence(buffer, requested);
            }
            return;
        }
        SoLoud::WavStreamInstance::getAudio(buffer, requested);
        if (ramp_ < kRampFrames) {
            for (unsigned c = 0; c < planes_; ++c) {
                for (unsigned i = 0; i < requested; ++i) {
                    const std::uint32_t at = ramp_ + i;
                    if (at < kRampFrames) {
                        buffer[c * requested + i] *= static_cast<float>(at) / static_cast<float>(kRampFrames);
                    }
                }
            }
            ramp_ = std::min(kRampFrames, ramp_ + requested);
        }
    }

  private:
    void Silence(float *buffer, unsigned requested) {
        std::fill(buffer, buffer + static_cast<std::size_t>(planes_) * requested, 0.0f);
        file_.cache.silentFrames.fetch_add(requested, std::memory_order_relaxed);
        file_.cache.silentTotal.fetch_add(requested, std::memory_order_relaxed);
    }

    PackStreamFile &file_;
    unsigned planes_;
    std::uint32_t ramp_ = kRampFrames; // a voice starts at full level
    bool starved_ = false;
};

// What WavStream::loadFile found in a stream (all public members of SoLoud 111's WavStream and AudioSource).
struct ParsedStream {
    int ogg = 0;
    unsigned int dataOffset = 0, bits = 0, sampleCount = 0, channels = 0;
    float rate = 0.0f;
};

class GatedWavStream final : public SoLoud::WavStream {
  public:
    explicit GatedWavStream(PackStreamFile &file) : file_(file) {}
    SoLoud::AudioSourceInstance *createInstance() override { return new GatedStreamInstance(this, file_); }
    // What loadFile found in the first voice's parse, without a second parse (no card access for a further voice).
    ParsedStream Parsed() const { return {mOgg, mDataOffset, mBits, mSampleCount, mChannels, mBaseSamplerate}; }
    void UseParsed(const ParsedStream &from) {
        mOgg = from.ogg;
        mDataOffset = from.dataOffset;
        mBits = from.bits;
        mSampleCount = from.sampleCount;
        mChannels = from.channels;
        mBaseSamplerate = from.rate;
        mStreamFile = &file_;
    }

  private:
    PackStreamFile &file_;
};

// One voice's worth of a stream: its own read-ahead and its own WavStream over it. A WavStream shares its one File between
// all its voices (SoLoud 111), and the game does play one music source on two voices at once (`ChaseSFX` as the chase
// channel and the music channel; a `MusicChannel` handle that is overwritten while the old voice plays on), so a sound
// owns one lane per simultaneous voice: lanes are made when a play finds none idle and are kept (never freed during play).
struct StreamLane {
    StreamLane(StreamEntry &entry, StreamCounters *total) : file(entry, total), wav(new GatedWavStream(file)) {}
    PackStreamFile file; // declared first: destroyed after `wav`
    std::unique_ptr<GatedWavStream> wav;
    Voice voice = 0; // the control thread's; a lane is idle when this voice is not (or no longer) valid
};

// One streamed entry of a pack with everything its lanes share.
struct StreamSound {
    StreamEntry entry;
    std::unique_ptr<StreamLane> proto; // the lane that parsed the Ogg; the first user of the sound takes it
    ParsedStream parsed;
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
            // a gap that spans the system's freeze of the app (sleep) is not one of the return's
            if (shared_.resumes.load(std::memory_order_relaxed) == resumes_) {
                RaiseTo(shared_.windowMaxGapUs, gap32);
            }
        }
        last_ = now;
        resumes_ = shared_.resumes.load(std::memory_order_relaxed);
        shared_.callbacks.fetch_add(1, std::memory_order_relaxed);
    }
    bool hasEnded() override { return false; }

  private:
    MixerShared &shared_;
    std::uint64_t last_ = 0;
    std::uint32_t resumes_ = 0; // MixerShared::resumes at `last_`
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
    std::vector<std::unique_ptr<StreamSound>> streamSounds; // before every lane: the lanes read through them
    StreamReader reader;                                    // every lane's read-ahead (D-187)
    platform::Thread readerThread;
    std::atomic<bool> readerStop{false};
    bool ready = false;
    std::unique_ptr<KeepAliveSource> keepAlive;
    struct Source {
        std::unique_ptr<SoLoud::AudioSource> source; // null for a streamed source (its lanes hold the WavStreams)
        PcmSource *pcm = nullptr;            // set for a pcm source
        SoLoud::WavStream *stream = nullptr; // set for an Ogg source from memory
        // D-176: a streamed source (SoundData::stream)
        bool streamed = false;
        bool loop = false; // LoopSound: every later lane voice loops (the playing ones through LoopVoice)
        StreamSound *sound = nullptr;
        std::vector<std::unique_ptr<StreamLane>> lanes;
    };
    std::vector<Source> sources;
    // M6 step 6.6: the boot video's PCM stream (one at a time) and its voice
    std::unique_ptr<StreamSource> stream;
    SoLoud::handle streamVoice = 0;
    StreamStats lastStreamStats;
    // M7 (D-159): the streamed music. Declared after `soloud`: destroyed before it (the WavStream stops its voices first).
    std::unique_ptr<StreamLane> music[kMusicSlots];
    std::atomic<std::uint32_t> musicStartUs[kMusicSlots] = {{0}, {0}};

    static void ReaderEntry(void *user) {
        auto &d = *static_cast<Impl *>(user);
        while (!d.readerStop.load(std::memory_order_acquire)) {
            if (!d.reader.Pump()) {
                platform::SleepMicros(kReaderIdleUs);
            }
        }
    }

    // The music slot whose current voice is `voice`, or null.
    const StreamLane *MusicLane(Voice voice) const {
        for (const std::unique_ptr<StreamLane> &lane : music) {
            if (lane != nullptr && lane->voice == voice && voice != 0) {
                return lane.get();
            }
        }
        return nullptr;
    }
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
    d.readerStop.store(false, std::memory_order_release);
    if (!d.readerThread.Start("audio_reader", 2, &Impl::ReaderEntry, &d)) {
        log.Write("AUDIO: FAIL the stream reader thread did not start\n");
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
    d.readerStop.store(true, std::memory_order_release);
    d.readerThread.Join(); // before the lanes it fills go
    d.sources.clear();
    for (std::unique_ptr<StreamLane> &lane : d.music) {
        lane.reset();
    }
    d.streamSounds.clear();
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

// The shared part of a streamed entry: the one that exists, else a new one: the pack opened on a handle of its own, the head
// read and the Ogg parsed (the parse reads the entry's last block for the length). Card access: the loading thread only.
StreamSound *FindOrOpenSound(std::vector<std::unique_ptr<StreamSound>> &sounds, const char *packPath, std::uint32_t packId,
                             const char *entryName, std::uint8_t entryType, StreamCounters *total, const char *&error) {
    for (const std::unique_ptr<StreamSound> &sound : sounds) {
        if (sound->entry.Is(packPath, entryName)) {
            return sound.get();
        }
    }
    std::unique_ptr<StreamSound> sound(new StreamSound);
    if (!sound->entry.Open(packPath, packId, entryName, entryType, error)) {
        return nullptr;
    }
    sound->proto.reset(new StreamLane(sound->entry, total));
    sound->proto->file.direct = true;
    const bool parsed = sound->proto->wav->loadFile(&sound->proto->file) == 0;
    sound->proto->file.direct = false;
    if (!parsed) {
        error = "SoLoud could not open the Ogg";
        return nullptr;
    }
    sound->parsed = sound->proto->wav->Parsed();
    sound->proto->file.cache.Want(0); // the parse ended at the entry's tail: read ahead for a voice from the start
    sounds.push_back(std::move(sound));
    return sounds.back().get();
}

// One more voice's lane of a sound, handed to the reader. No card access. Null if the reader's list is full.
std::unique_ptr<StreamLane> NewLane(StreamSound &sound, StreamCounters *total, StreamReader &reader, bool loop) {
    std::unique_ptr<StreamLane> lane = std::move(sound.proto);
    if (lane == nullptr) {
        lane.reset(new StreamLane(sound.entry, total));
        lane->wav->UseParsed(sound.parsed);
    }
    lane->wav->setLooping(loop);
    lane->wav->setInaudibleBehavior(true, false); // a voice at volume 0 keeps playing (FMOD does: game.bb:713, 4057)
    if (!reader.Add(&lane->file.cache)) {
        return nullptr;
    }
    return lane;
}

// A further lane of a streamed game source, appended to `lanes` and counted.
StreamLane *AddLane(GameTotals &totals, StreamReader &reader, StreamSound &sound,
                    std::vector<std::unique_ptr<StreamLane>> &lanes, bool loop) {
    std::unique_ptr<StreamLane> lane = NewLane(sound, &totals.io, reader, loop);
    if (lane == nullptr) {
        return nullptr;
    }
    totals.lanes.fetch_add(1, std::memory_order_relaxed);
    totals.ramBytes.fetch_add(lane->file.cache.RamBytes() + sizeof(StreamLane), std::memory_order_relaxed);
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
        entry.sound = FindOrOpenSound(d.streamSounds, sound.packPath, sound.packId, sound.entryName, 6, &d.gameTotals.io, error);
        if (entry.sound == nullptr) {
            return -1;
        }
        d.gameTotals.ramBytes.fetch_add(entry.sound->entry.RamBytes(), std::memory_order_relaxed);
        StreamLane *lane = AddLane(d.gameTotals, d.reader, *entry.sound, entry.lanes, false);
        if (lane == nullptr) {
            error = "the stream reader's list is full";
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
            if (entry.lanes.size() >= kMaxLanesPerSource) {
                d.gameTotals.noLane.fetch_add(1, std::memory_order_relaxed); // the caller counts it as a play that failed, like "no free voice"
                return 0;
            }
            lane = AddLane(d.gameTotals, d.reader, *entry.sound, entry.lanes, entry.loop); // no card access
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
        // the instance is made inside play(): the Ogg's headers are parsed here, on the control thread, from the head in RAM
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
    s.reads = t.io.reads.load(std::memory_order_relaxed);
    s.readErrors = t.io.readErrors.load(std::memory_order_relaxed);
    s.reopens = t.io.reopens.load(std::memory_order_relaxed);
    s.maxReadUs = t.io.maxReadUs.load(std::memory_order_relaxed);
    s.maxStartUs = t.maxStartUs.load(std::memory_order_relaxed);
    s.bytes = t.io.bytes.load(std::memory_order_relaxed);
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
    const std::uint64_t start = platform::MonotonicMicros();
    const char *error = nullptr;
    StreamSound *sound = FindOrOpenSound(d.streamSounds, packPath, packId, entryName, 0, nullptr, error);
    std::unique_ptr<StreamLane> lane = sound != nullptr ? NewLane(*sound, nullptr, d.reader, loop) : nullptr;
    const std::uint64_t took = platform::MonotonicMicros() - start;
    if (lane == nullptr) {
        log.Write("AUDIO: FAIL music stream %s in %s: %s\n", entryName, packPath, error != nullptr ? error : "?");
        log.Flush();
        return false;
    }
    GatedWavStream &music = *lane->wav;
    log.Write("AUDIO: music stream %d %s: %u bytes, %.0f Hz, %u channels, %.1f s, %s, streamed from %s (not in RAM): head %u KiB "
              "(shared by the slots) + %u x %u KiB read ahead per slot, filled by the reader thread; opened in %u us\n",
              slot, entryName, lane->file.length(), static_cast<double>(music.mBaseSamplerate),
              static_cast<unsigned>(music.mChannels), static_cast<double>(music.getLength()), loop ? "looped" : "played once",
              packPath, static_cast<unsigned>(kStreamHeadBytes / 1024), kStreamRingBlocks,
              static_cast<unsigned>(kStreamBlockBytes / 1024), static_cast<unsigned>(took));
    log.Flush();
    d.music[slot] = std::move(lane);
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
    // play() creates the voice's instance before it takes SoLoud's lock: stb_vorbis parses the headers from the head in
    // RAM. No card access on this thread or on the mixer's.
    StreamLane &lane = *d.music[slot];
    const std::uint64_t start = platform::MonotonicMicros();
    const SoLoud::handle voice = d.soloud.play(*lane.wav, 1.0f, 0.0f, true);
    d.musicStartUs[slot].store(static_cast<std::uint32_t>(platform::MonotonicMicros() - start), std::memory_order_relaxed);
    if (voice == 0 || !d.soloud.isValidVoiceHandle(voice)) {
        lane.voice = 0;
        return 0;
    }
    lane.voice = voice;
    d.soloud.setVolume(voice, volume);
    if (!startPaused) {
        d.soloud.setPause(voice, false);
    }
    return voice;
}

double Mixer::MusicLength(int slot) const {
    return MusicLoaded(slot) ? static_cast<double>(impl_->music[slot]->wav->getLength()) : 0.0;
}

double Mixer::VoiceTime(Voice voice) {
    double seconds = static_cast<double>(impl_->soloud.getStreamTime(voice));
    // SoLoud's clock runs on while a music voice waits for data: take the silence off, so that the loop's crossfade and
    // the credits follow what has been heard.
    if (const StreamLane *lane = impl_->MusicLane(voice)) {
        seconds -= static_cast<double>(lane->file.cache.silentFrames.load(std::memory_order_relaxed)) /
                   static_cast<double>(lane->wav->mBaseSamplerate);
    }
    return seconds > 0.0 ? seconds : 0.0;
}

bool Mixer::VoiceStarved(Voice voice) const {
    const StreamLane *lane = impl_->MusicLane(voice);
    return lane != nullptr && lane->file.cache.starving.load(std::memory_order_relaxed);
}

MusicStats Mixer::MusicStatistics(int slot) const {
    if (!MusicLoaded(slot)) {
        return MusicStats{};
    }
    StreamCounters &c = impl_->music[slot]->file.cache.counters();
    MusicStats s;
    s.reads = c.reads.load(std::memory_order_relaxed);
    s.readErrors = c.readErrors.load(std::memory_order_relaxed);
    s.reopens = c.reopens.load(std::memory_order_relaxed);
    s.maxReadUs = c.maxReadUs.load(std::memory_order_relaxed);
    s.bytes = c.bytes.load(std::memory_order_relaxed);
    s.lastStartUs = impl_->musicStartUs[slot].load(std::memory_order_relaxed);
    return s;
}

void Mixer::NoteResume() {
    impl_->shared.resumes.fetch_add(1, std::memory_order_relaxed);
    impl_->shared.windowMaxGapUs.store(0, std::memory_order_relaxed);
}

MixerHealth Mixer::TakeHealth() {
    MixerHealth h;
    h.maxGapUs = impl_->shared.windowMaxGapUs.exchange(0, std::memory_order_relaxed);
    std::uint64_t silentFrames = 0;
    impl_->reader.Totals(h.starves, silentFrames);
    h.silentMs = static_cast<std::uint32_t>(silentFrames * 1000u / kMixerRate);
    return h;
}

} // namespace audio
