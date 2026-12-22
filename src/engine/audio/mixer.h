#pragma once

// The mixer: the one pair of files (mixer.h, mixer_soloud.cpp) that includes SoLoud (layering rule 8, D-102, D-015).
// All calls except Init, Shutdown and CreateSource come from the audio control thread (core 2) only; SoLoud's own mixer
// thread (created by its Vita backend) calls back into the sources.
//
// What SoLoud is used for: mixing the voices, the Vita output backend, decoding Ogg (WavStream, stb_vorbis inside) and
// the 16-bit PCM sources of short sounds (our own AudioSource, plan 12.2, proven in the S-4 spike). What it is NOT used
// for: 3D. SoLoud's own 3D (play3d, set3dListenerParameters, update3dAudio) and its pan law are not called; the engine
// computes distance gain and panning itself (model3d.h, D-141 item 6) and gives SoLoud the per-channel volumes.

#include "platform/log.h"

#include <atomic>
#include <cstdint>
#include <memory>

namespace audio {

// What the bank hands the mixer for one sound.
struct SoundData {
    bool pcm = false; // true: int16 interleaved samples; false: the bytes of an Ogg Vorbis file
    const std::uint8_t *data =
        nullptr; // pcm: the samples (after the entry header); ogg: the whole file. Must outlive the mixer.
    std::uint32_t bytes = 0;
    std::uint32_t frames = 0;  // pcm only
    std::uint32_t rate = 0;    // pcm only
    std::uint8_t channels = 0; // pcm only
    bool forceMono = false;    // Ogg only: a stereo file is mixed down to mono while it plays (D-128)
    // D-176: an Ogg read from the pack while it plays, never kept in RAM. `data` is null then; the entry is named instead. The strings
    // must outlive the mixer (the bank's entry name and a static path).
    bool stream = false;
    const char *packPath = nullptr;   // "app0:assets/game.pak"
    std::uint32_t packId = 0;         // the pack header's id (docs/ASSETS.md)
    const char *entryName = nullptr;  // the type-6 entry
};

struct SourceInfo {
    std::uint32_t rate = 0;    // Hz of the source
    std::uint8_t channels = 0; // channels as the mixer plays it (1 after forceMono)
    std::uint32_t frames = 0;  // pcm: exact; ogg: 0 (not read ahead)
};

// Measured on the mixer's own thread by a silent voice that never ends.
struct MixerShared {
    std::atomic<int> mixerThread{0};         // kernel id of SoLoud's mixer thread (0 until the first callback)
    std::atomic<std::uint32_t> callbacks{0}; // buffers the mixer has asked for
    std::atomic<std::uint32_t> maxGapUs{0};  // longest time between two callbacks
    std::atomic<std::uint32_t> lateGaps{0};  // callbacks later than kLateGapUs after the previous
    std::atomic<std::uint32_t> windowMaxGapUs{0}; // D-187: the longest gap since the last TakeHealth
    std::atomic<std::uint32_t> resumes{0};        // D-187: NoteResume counts; a gap across one is not measured
};
constexpr std::uint32_t kMixerBufferFrames = 1024; // S-4 settings: 44.1 kHz, 1024 frames (23.2 ms), stereo
constexpr std::uint32_t kMixerRate = 44100;
constexpr std::uint32_t kLateGapUs = 35000; // 1.5 buffers

using Voice = std::uint32_t; // SoLoud's voice handle; 0 = none

// M6 step 6.6 (D-154): what the PCM stream of the boot video counted since it started.
struct StreamStats {
    std::uint32_t pushedFrames = 0;  // frames the feeder handed over
    std::uint32_t playedFrames = 0;  // frames the mixer took
    std::uint32_t droppedFrames = 0; // frames that did not fit (the ring was full)
    std::uint32_t underruns = 0;     // mixer buffers that found the ring empty after the stream had begun
    std::uint32_t queuedFrames = 0;  // waiting in the ring now
};

// D-187: what the return's report wants to know of the mixer.
struct MixerHealth {
    std::uint32_t maxGapUs = 0; // longest time between two mixer callbacks since the last TakeHealth
    std::uint32_t starves = 0;  // times a streamed voice ran out of data, since the start
    std::uint32_t silentMs = 0; // silence played instead, since the start
};

// D-176: what every streamed GAME sound has cost since the bank was made (all the sources together; counted on the mixer thread and the
// control thread, read from any thread).
struct GameStreamStats {
    std::uint32_t sources = 0;     // streamed sources made at the load
    std::uint32_t lanes = 0;       // stream files open now: one per source, one more for each extra voice that ever overlapped
    std::uint32_t plays = 0;       // voices started
    std::uint32_t laneReuses = 0;  // plays that found a parsed, idle lane of their source (no parse)
    std::uint32_t laneOpens = 0;   // plays that had to make a lane (open the pack, parse the Ogg): the first play of a source is not one
    std::uint32_t noLane = 0;      // plays refused: the source already has kMaxLanesPerSource voices
    std::uint32_t reads = 0;       // block reads of the reader thread, all lanes
    std::uint32_t readErrors = 0;  // reads that failed even after reopening the pack (tried again 250 ms later)
    std::uint32_t reopens = 0;     // the pack was opened again after a failed read
    std::uint32_t maxReadUs = 0;   // the longest refill
    std::uint32_t maxStartUs = 0;  // the longest Play of a streamed source on the control thread (lane work included)
    std::uint64_t bytes = 0;       // bytes read
    std::uint64_t ramBytes = 0;    // RAM held by the sounds' heads and the lanes' read-ahead rings (decoders not counted)
};
constexpr unsigned kMaxLanesPerSource = 4; // voices of one streamed sound that can play at the same time

// M7 (D-159): the streamed music (the main menu's track): what its reads cost, counted on the reader thread (D-187).
struct MusicStats {
    std::uint32_t reads = 0;      // blocks read ahead (stream_cache.h, one sceIoRead each)
    std::uint32_t readErrors = 0; // reads that failed even after reopening the pack (tried again 250 ms later)
    std::uint32_t reopens = 0;    // the pack was opened again after a failed read (e.g. after the system's sleep)
    std::uint32_t maxReadUs = 0;  // the longest read, on the reader thread
    std::uint64_t bytes = 0;      // bytes read
    std::uint32_t lastStartUs = 0; // the last MusicPlay (the voice's decoder opened from the head in RAM), control thread
};
constexpr int kMusicSlots = 2; // M7 (D-159): the track opened twice: two passes can overlap at the loop point (a crossfade)

class Mixer {
  public:
    Mixer();
    ~Mixer();
    Mixer(const Mixer &) = delete;
    Mixer &operator=(const Mixer &) = delete;

    // Main thread, once. Starts SoLoud on the Vita backend (44.1 kHz, 1024-frame buffer, stereo, CLIP_ROUNDOFF as in
    // S-4), allows `maxActiveVoices` mixed voices and starts the silent keep-alive voice. False (logged) on failure.
    bool Init(unsigned maxActiveVoices, platform::Log &log);
    void Shutdown();
    bool Ready() const;

    // Main thread, or the loader thread while the bank is built (before the control thread plays anything). Returns the source number (0..),
    // or -1 with `error` set. A streamed sound (SoundData::stream, D-176) opens the entry once here: the Ogg headers are parsed and the
    // lane that will serve the first voice is made; `info` gets the rate and channels the file says.
    int CreateSource(const SoundData &sound, SourceInfo &info, const char *&error);
    // M6 step 6.6 (D-154, the language switch): puts a new sound in the place of source `source`, so that every number the game
    // holds (SoundId, source) stays valid. Every voice of the old source stops. Only while nothing of it matters (the loading screen
    // of the next Play): the caller guarantees that no command of the game is in flight. `loop` re-applies LoopSound. False with
    // `error` set; the old source stays then.
    bool ReplaceSource(int source, const SoundData &sound, bool loop, SourceInfo &info, const char *&error);

    // Audio control thread. Play starts the voice with the given gains (volume x left, volume x right per channel);
    // `startPaused` leaves it paused (the engine is paused). Returns 0 if SoLoud has no voice or the stream cannot
    // open.
    Voice Play(int source, float volume, float left, float right, bool startPaused);
    void Stop(Voice voice);
    bool IsPlaying(Voice voice);
    void SetGains(Voice voice, float volume, float left, float right);
    void SetPause(Voice voice, bool paused);
    // LoopSound: later voices of the source loop (and the ones playing now, through LoopVoice).
    void LoopSource(int source);
    void LoopVoice(int source, Voice voice);
    void SetGlobalVolume(float volume);
    unsigned ActiveVoices();
    unsigned VoiceCount();

    // --- M6 step 6.6 (D-154): the PCM stream of the boot video (sceAvPlayer's decoded audio), through the same SoLoud mixer as every
    // other sound (one audio output, D-015). One stream at a time. StreamStart / Pause / Stop: main thread; StreamPush: ONE other
    // thread (the feeder), lock-free; the mixer thread reads. `volume` is the voice's own gain (the Effects setting; the master
    // volume is SoLoud's global one).
    bool StreamStart(unsigned rate, unsigned channels, float volume, platform::Log &log);
    // Returns how many frames were taken (the ring has room for kStreamRingFrames): the feeder keeps the rest and offers it again, it never drops.
    unsigned StreamPush(const std::int16_t *interleaved, unsigned frames);
    // Frames waiting in the ring now: the feeder pulls the next block from the player only while this is small, so that the MIXER's real
    // consumption paces sceAvPlayer's clock (the player runs its clock on the audio that is taken from it).
    unsigned StreamQueued() const;
    void StreamPause(bool paused);
    void StreamStop();
    StreamStats StreamStatistics() const;

    // --- M7 (D-159): the streamed music sources (kMusicSlots: the main menu's track, twice, for the crossfaded loop). Not
    // sounds of the bank (sound_bank.h reads every sound into RAM): an Ogg Vorbis file stored unchanged as a raw entry of a
    // pack, decoded by SoLoud's WavStream while it plays. D-187: the decoder reads RAM only (stream_cache.h: the entry's
    // head, and a ring per slot that the mixer's reader thread keeps filled); a voice whose data is late plays silence and
    // fades back in where it was. The same holds for the streamed game sounds (D-176). MusicLoad: main thread, once
    // (reads the head, parses the Vorbis headers). MusicPlay: audio control thread, no card access; a `loop` source loops
    // (WavStream rewinds the file to 0:00), the other ends at its end; one voice per slot at a time (the caller stops it
    // first: the slot's read-ahead is shared by its voices).
    bool MusicLoad(int slot, const char *packPath, std::uint32_t packId, const char *entryName, bool loop, platform::Log &log);
    bool MusicLoaded(int slot) const;
    Voice MusicPlay(int slot, float volume, bool startPaused);
    MusicStats MusicStatistics(int slot) const;
    double MusicLength(int slot) const;  // seconds (WavStream::getLength: the stream's length in samples / rate)
    double VoiceTime(Voice voice);       // seconds of the voice that have been played (a music voice: without the silence
                                         // of a late read, D-187); control thread
    bool VoiceStarved(Voice voice) const; // D-187: a music voice is silent for want of data; control thread

    // D-187: for the report after a return from the system. NoteResume starts a new window.
    void NoteResume();
    MixerHealth TakeHealth();

    // D-176: the streamed game sounds' counters (every source together).
    GameStreamStats GameStreams() const;

    const MixerShared &Shared() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace audio
