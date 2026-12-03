// SYNTAX-CHECK STUB, not SoLoud. The VitaSDK `soloud` package headers are not in the repository. This file declares the
// subset of the SoLoud API that src/engine/audio/mixer_soloud.cpp calls, with the signatures of the package's pinned
// version (upstream SoLoud commit 7b6cb71, SOLOUD_VERSION 111), as the maintainer checked them: the old `void
// getAudio(float *, unsigned)`, play(src, volume, pan, paused, bus), setPanAbsolute with four defaulted channel
// arguments, WavStream::loadMem(data, length, copy, takeOwnership). The enum VALUES (BACKENDS) are placeholders; they
// are not used by the check. It lets `clang -fsyntax-only` find typos and type errors in OUR code; the real build is
// the check (docs/DECISIONS.md D-141, "not built").
#pragma once

namespace SoLoud {

typedef unsigned int result;
typedef unsigned int handle;

class AudioSourceInstance {
  public:
    virtual ~AudioSourceInstance() {}
    virtual void getAudio(float *aBuffer, unsigned int aSamples) = 0;
    virtual bool hasEnded() = 0;
};

class AudioSource {
  public:
    unsigned int mChannels = 1;
    float mBaseSamplerate = 44100;
    virtual ~AudioSource() {}
    virtual AudioSourceInstance *createInstance() = 0;
    void setLooping(bool aLoop) { (void)aLoop; }
    void setInaudibleBehavior(bool aMustTick, bool aKill) {
        (void)aMustTick;
        (void)aKill;
    }
};

class WavStream;

class WavStreamInstance : public AudioSourceInstance {
  public:
    WavStreamInstance(WavStream *aParent) { (void)aParent; }
    void getAudio(float *aBuffer, unsigned int aSamples) override {
        (void)aBuffer;
        (void)aSamples;
    }
    bool hasEnded() override { return false; }
};

class WavStream : public AudioSource {
  public:
    result loadMem(unsigned char *aData, unsigned int aDataLen, bool aCopy = false, bool aTakeOwnership = true) {
        (void)aData;
        (void)aDataLen;
        (void)aCopy;
        (void)aTakeOwnership;
        return 0;
    }
    AudioSourceInstance *createInstance() override { return new WavStreamInstance(this); }
};

class Soloud {
  public:
    enum BACKENDS { AUTO = 0, VITA_HOMEBREW = 13 };
    enum FLAGS { CLIP_ROUNDOFF = 1 };
    result init(unsigned int aFlags = CLIP_ROUNDOFF, unsigned int aBackend = AUTO, unsigned int aSamplerate = 0,
                unsigned int aBufferSize = 0, unsigned int aChannels = 2);
    void deinit();
    unsigned int getVersion() const;
    const char *getErrorString(result aErrorCode) const;
    const char *getBackendString();
    unsigned int getBackendSamplerate();
    unsigned int getBackendChannels();
    unsigned int getBackendBufferSize();
    handle play(AudioSource &aSound, float aVolume = -1.0f, float aPan = 0.0f, bool aPaused = 0, unsigned int aBus = 0);
    void stop(handle aVoiceHandle);
    bool isValidVoiceHandle(handle aVoiceHandle);
    void setVolume(handle aVoiceHandle, float aVolume);
    void setPanAbsolute(handle aVoiceHandle, float aLVolume, float aRVolume, float aLBVolume = 0, float aRBVolume = 0,
                        float aCVolume = 0, float aSVolume = 0);
    void setPause(handle aVoiceHandle, bool aPause);
    void setLooping(handle aVoiceHandle, bool aLooping);
    result setMaxActiveVoiceCount(unsigned int aVoiceCount);
    void setGlobalVolume(float aVolume);
    unsigned int getActiveVoiceCount();
    unsigned int getVoiceCount();
};

} // namespace SoLoud
