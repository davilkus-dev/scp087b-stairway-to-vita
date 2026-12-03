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

#include "platform/runtime.h"
#include "platform/thread.h"

#include <soloud.h>
#include <soloud_audiosource.h>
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

} // namespace

struct Mixer::Impl {
    SoLoud::Soloud soloud;
    MixerShared shared;
    bool ready = false;
    std::unique_ptr<KeepAliveSource> keepAlive;
    struct Source {
        std::unique_ptr<SoLoud::AudioSource> source;
        PcmSource *pcm = nullptr;            // set for a pcm source
        SoLoud::WavStream *stream = nullptr; // set for an Ogg source
    };
    std::vector<Source> sources;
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
    d.keepAlive.reset();
    d.ready = false;
}

int Mixer::CreateSource(const SoundData &sound, SourceInfo &info, const char *&error) {
    Impl &d = *impl_;
    error = nullptr;
    if (!d.ready || d.sources.size() >= kMaxSources || sound.data == nullptr) {
        error = "mixer not ready or full";
        return -1;
    }
    Impl::Source entry;
    if (sound.pcm) {
        if (sound.channels < 1 || sound.channels > 2 || sound.frames == 0) {
            error = "bad pcm description";
            return -1;
        }
        entry.pcm =
            new PcmSource(reinterpret_cast<const std::int16_t *>(sound.data), sound.frames, sound.rate, sound.channels);
        entry.source.reset(entry.pcm);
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
            return -1;
        }
        info.rate = static_cast<std::uint32_t>(stream->mBaseSamplerate);
        info.channels = static_cast<std::uint8_t>(stream->mChannels);
        info.frames = 0;
        entry.stream = stream.get();
        entry.source.reset(stream.release());
    }
    entry.source->setInaudibleBehavior(true, false); // a voice at volume 0 keeps playing (FMOD does: game.bb:713, 4057)
    d.sources.push_back(std::move(entry));
    return static_cast<int>(d.sources.size()) - 1;
}

Voice Mixer::Play(int source, float volume, float left, float right, bool startPaused) {
    Impl &d = *impl_;
    if (!d.ready || source < 0 || static_cast<std::size_t>(source) >= d.sources.size()) {
        return 0;
    }
    SoLoud::AudioSource &src = *d.sources[static_cast<std::size_t>(source)].source;
    // Created paused, set up, then released: the first buffer is never mixed with the wrong gains (the same order as
    // gxaudio.cpp:202-205, which plays an emitted sound paused, sets its 3D attributes, then unpauses).
    // play() returns UNKNOWN_ERROR (7), not 0, when no voice is free (only possible when every voice is protected): a
    // handle that is not valid is a failure.
    const SoLoud::handle voice = d.soloud.play(src, 1.0f, 0.0f, true);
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
    if (s.pcm != nullptr) {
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
    if (d.sources[static_cast<std::size_t>(source)].stream != nullptr) {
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

const MixerShared &Mixer::Shared() const {
    return impl_->shared;
}

} // namespace audio
