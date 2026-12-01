#include "probe.h"

#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>
#include <soloud.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace platform_probe {
namespace {

constexpr unsigned kSampleRate = 44100;
constexpr unsigned kBufferFrames = 1024;
constexpr unsigned kLeadFrames = kSampleRate / 2;
constexpr unsigned kToneFrames = kSampleRate / 2;
constexpr unsigned kGapFrames = kSampleRate / 4;
constexpr unsigned kRightStartFrame = kLeadFrames + kToneFrames + kGapFrames;
constexpr unsigned kFrameCount = kRightStartFrame + kToneFrames;
constexpr int kTargetMask = SCE_KERNEL_CPU_MASK_USER_2;

struct MixerEvidence {
    std::atomic<int> threadId{0};
    std::atomic<bool> sampleAfterPin{false};
    std::atomic<int> observedCpu{-1};
};

using PcmFrame = std::array<std::int16_t, 2>;

class ToneInstance final : public SoLoud::AudioSourceInstance {
public:
    ToneInstance(const std::vector<PcmFrame> &pcm, MixerEvidence &evidence) : pcm_(pcm), evidence_(evidence) {}

    // The VitaSDK SoLoud package gives each channel a plane of requested frames.
    void getAudio(float *buffer, unsigned requested) override {
        if (cursor_ == 0 && requested != 0) {
            evidence_.threadId.store(sceKernelGetThreadId(), std::memory_order_release);
        }
        if (evidence_.sampleAfterPin.load(std::memory_order_acquire)) {
            evidence_.observedCpu.store(sceKernelGetCpuId(), std::memory_order_relaxed);
        }

        const unsigned frames = std::min(requested, kFrameCount - cursor_);
        constexpr float kInt16Scale = 1.0f / 32768.0f;
        for (unsigned i = 0; i < frames; ++i) {
            const auto &sample = pcm_[cursor_ + i];
            buffer[i] = sample[0] * kInt16Scale;
            buffer[requested + i] = sample[1] * kInt16Scale;
        }
        std::fill(buffer + frames, buffer + requested, 0.f);
        std::fill(buffer + requested + frames, buffer + 2 * requested, 0.f);
        cursor_ += frames;
    }

    bool hasEnded() override { return cursor_ == kFrameCount; }

private:
    const std::vector<PcmFrame> &pcm_;
    MixerEvidence &evidence_;
    unsigned cursor_ = 0;
};

class ToneSource final : public SoLoud::AudioSource {
public:
    explicit ToneSource(MixerEvidence &evidence) : pcm_(kFrameCount), evidence_(evidence) {
        mChannels = 2;
        mBaseSamplerate = kSampleRate;
        FillTone(0, kLeadFrames, 440.f);
        FillTone(1, kRightStartFrame, 660.f);
    }

    SoLoud::AudioSourceInstance *createInstance() override { return new ToneInstance(pcm_, evidence_); }

private:
    void FillTone(unsigned channel, unsigned start, float frequency) {
        constexpr unsigned kFadeFrames = kSampleRate / 100;
        constexpr float kTau = 6.28318530718f;
        for (unsigned i = 0; i < kToneFrames; ++i) {
            const unsigned ramp = std::min({i, kToneFrames - 1 - i, kFadeFrames});
            const float envelope = static_cast<float>(ramp) / kFadeFrames;
            const float phase = kTau * frequency * i / kSampleRate;
            pcm_[start + i][channel] = static_cast<std::int16_t>(6500.f * envelope * std::sin(phase));
        }
    }

    std::vector<PcmFrame> pcm_;
    MixerEvidence &evidence_;
};

bool IsCore2Only(int mask) {
    // The affinity may be reported as a user mask or as the equivalent low bits.
    return mask == kTargetMask || mask == (kTargetMask >> 16);
}

} // namespace

bool TestAudio(std::FILE *log) {
    MixerEvidence evidence;
    ToneSource source(evidence);
    SoLoud::Soloud engine;
    const auto result = engine.init(SoLoud::Soloud::CLIP_ROUNDOFF, SoLoud::Soloud::VITA_HOMEBREW,
                                    kSampleRate, kBufferFrames, 2);
    if (result != 0) {
        std::fprintf(log, "S-4 FAIL: SoLoud Vita init returned %d (%s)\n", result, engine.getErrorString(result));
        return false;
    }
    const char *backendName = engine.getBackendString();
    std::fprintf(log, "S-4 backend: %s, %u Hz, %u channels\n", backendName != nullptr ? backendName : "Vita Homebrew",
                 engine.getBackendSamplerate(), engine.getBackendChannels());
    const int mainThread = sceKernelGetThreadId();
    const auto voice = engine.play(source);

    int mixerThread = 0;
    for (int attempt = 0; attempt < 50 && mixerThread == 0 && engine.isValidVoiceHandle(voice); ++attempt) {
        sceKernelDelayThread(5000);
        mixerThread = evidence.threadId.load(std::memory_order_acquire);
    }
    if (mixerThread <= 0 || mixerThread == mainThread) {
        std::fprintf(log, "S-4 FAIL: no separate mixer callback thread (main=0x%08x, mixer=0x%08x)\n",
                     static_cast<unsigned>(mainThread), static_cast<unsigned>(mixerThread));
        return false;
    }

    const int before = sceKernelGetThreadCpuAffinityMask(mixerThread);
    const int change = sceKernelChangeThreadCpuAffinityMask(mixerThread, kTargetMask);
    const int after = sceKernelGetThreadCpuAffinityMask(mixerThread);
    evidence.sampleAfterPin.store(true, std::memory_order_release);
    std::fprintf(log, "S-4 mixer=0x%08x initial mask=0x%08x set result=0x%08x readback mask=0x%08x\n",
                 static_cast<unsigned>(mixerThread), static_cast<unsigned>(before), static_cast<unsigned>(change),
                 static_cast<unsigned>(after));

    for (int attempt = 0; attempt < 300 && engine.isValidVoiceHandle(voice); ++attempt) {
        sceKernelDelayThread(10000);
    }
    const bool finished = !engine.isValidVoiceHandle(voice);
    const int observedCpu = evidence.observedCpu.load(std::memory_order_relaxed);
    const int finalMask = sceKernelGetThreadCpuAffinityMask(mixerThread);
    const bool pinned = change >= 0 && IsCore2Only(after) && IsCore2Only(finalMask) && observedCpu == 2;
    std::fprintf(log, "S-4 final mask=0x%08x callback CPU=%d voice completed=%s\n",
                 static_cast<unsigned>(finalMask), observedCpu, finished ? "yes" : "no");
    const bool success = pinned && finished;
    std::fprintf(log, "S-4: %s. Check the left tone, then the right tone by ear.\n",
                 success ? "affinity and playback checks passed" : "FAIL");
    return success;
}

} // namespace platform_probe
