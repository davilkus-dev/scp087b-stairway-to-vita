// NOT SoLoud: a small host stand-in for the part of SoLoud that src/engine/audio/mixer_soloud.cpp uses, for
// tests/mixer_host.py. It reproduces what matters to the streamed sounds, as read from the VitaSDK package's objects
// (commit 7b6cb71): play() makes the instance before it takes the audio lock; the mixer calls getAudio with the lock held;
// WavStreamInstance::getAudio rewinds a looping stream from inside itself and asks for further frames until it has
// reached the stream's length, so a file that reads short before that would loop for ever (reported here as `hang`).
// The "Ogg" is a made-up format (tests/mixer_host.py): no Vorbis is decoded.
#pragma once

#include <cstdint>

namespace SoLoud {

typedef unsigned int handle;
typedef unsigned int result;
typedef double time;

class File {
  public:
    virtual ~File() {}
    virtual int eof() = 0;
    virtual unsigned int read(unsigned char *destination, unsigned int bytes) = 0;
    virtual unsigned int length() = 0;
    virtual void seek(int offset) = 0;
    virtual unsigned int pos() = 0;
};

class AudioSourceInstance {
  public:
    enum FLAGS { LOOPING = 1 };
    virtual ~AudioSourceInstance() {}
    virtual void getAudio(float *buffer, unsigned int samples) = 0;
    virtual bool hasEnded() = 0;
    unsigned int mFlags = 0;
    unsigned int mChannels = 1;
};

class Soloud;

class AudioSource {
  public:
    virtual ~AudioSource();
    virtual AudioSourceInstance *createInstance() = 0;
    void setLooping(bool loop) { mLoop = loop; }
    void setInaudibleBehavior(bool, bool) {}
    unsigned int mChannels = 1;
    float mBaseSamplerate = 44100.0f;
    bool mLoop = false;
    Soloud *mSoloud = nullptr;
};

class Soloud {
  public:
    enum { CLIP_ROUNDOFF = 1, VITA_HOMEBREW = 2 };
    result init(unsigned int flags, unsigned int backend, unsigned int rate, unsigned int buffer, unsigned int channels);
    void deinit();
    unsigned int getVersion() { return 111; }
    const char *getErrorString(result) { return "?"; }
    const char *getBackendString() { return nullptr; }
    unsigned int getBackendSamplerate() { return 44100; }
    unsigned int getBackendChannels() { return 2; }
    result setMaxActiveVoiceCount(unsigned int) { return 0; }
    handle play(AudioSource &source, float volume = 1.0f, float pan = 0.0f, bool paused = false);
    void stop(handle voice);
    void setVolume(handle, float) {}
    void setPanAbsolute(handle, float, float) {}
    void setPause(handle voice, bool paused);
    void setLooping(handle voice, bool loop);
    void setGlobalVolume(float) {}
    bool isValidVoiceHandle(handle voice);
    unsigned int getActiveVoiceCount();
    unsigned int getVoiceCount();
    time getStreamTime(handle voice);
    void stopSource(AudioSource &source);
};

} // namespace SoLoud
