// NOT SoLoud: see soloud.h in this folder. The public members carry the names of the package's soloud_wavstream.h.
#pragma once
#include "soloud.h"

namespace SoLoud {

class WavStream;

class WavStreamInstance : public AudioSourceInstance {
  public:
    explicit WavStreamInstance(WavStream *parent);
    void getAudio(float *buffer, unsigned int samples) override;
    bool hasEnded() override;

  private:
    void Rewind();
    int Next();
    WavStream *mParent;
    File *mFile;
    unsigned int mOffset = 0; // samples given out in this pass
    int held_ = 0;            // the current word and how often it has still to be given
    unsigned int left_ = 0;
};

class WavStream : public AudioSource {
  public:
    int mOgg = 0;
    char *mFilename = nullptr;
    File *mMemFile = nullptr;
    File *mStreamFile = nullptr;
    unsigned int mDataOffset = 0;
    unsigned int mBits = 0;
    unsigned int mSampleCount = 0;

    result loadMem(unsigned char *, unsigned int, bool = false, bool = true) { return 1; }
    result loadFile(File *file);
    AudioSourceInstance *createInstance() override;
    time getLength() { return static_cast<double>(mSampleCount) / mBaseSamplerate; }
};

} // namespace SoLoud
