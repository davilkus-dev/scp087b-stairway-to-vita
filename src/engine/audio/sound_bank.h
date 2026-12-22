#pragma once

// Every sound of the game set, loaded at Play (plan section 14: no lazy loading) from the opened packs, by pack entry
// name (D-128: `<path>.2d` for LoadSound, `<path>.3d` for Load3DSound; the load command decides, as in
// gxaudio.cpp:217). `pcm` entries (short sounds, decoded offline) are kept as int16 and played by our own SoLoud
// source; `ogg` entries (the original bytes) are kept compressed and decoded while they play; `ogg_stream` entries (D-176: the
// game's long music, the same original bytes) are NOT read: the mixer opens each on its own pack handle and reads it a block at a time
// while it plays. Plain C++ apart from the Mixer.
//
// Failure rule (D-015): an entry that is malformed, a duplicate name across the packs or a mixer that cannot open an
// Ogg stops loading with one "AUDIO: FAIL ..." line; there is no placeholder sound.
//
// THREADING: the bank is built once, before the control thread plays anything: Begin on the render thread, then Add for every sound
// entry on the LOADER thread (assets/pack_loader.h, core 1: M7 step 7.4, D-156; the reads and this set-up stay off core 0 and off the
// mixer's core 2), then End on the render thread after the loader has been joined. Afterwards the arrays are
// read by both threads; the fields marked "simulation thread" (SoundVolume, LoopSound, SoundNoFalloff) are written and
// read by the simulation thread only, the audio thread reads only the immutable ones.

#include "engine/assets/pack.h"
#include "engine/audio/mixer.h"
#include "engine/audio/sound_group.h"
#include "engine/audio/types.h"
#include "platform/log.h"

#include <cstdint>
#include <memory>

namespace audio {

// The list position of the language pack in the bank (menu 0, game 1, language 2: the pack index given to Add): what a language reload replaces.
constexpr unsigned kLanguagePackIndex = 2;

struct SoundInfo {
    char name[64] = {};                  // the pack entry name, e.g. "sfx/button.ogg.2d"
    bool is3d = false;                   // loaded with Load3DSound
    SoundGroup group = SoundGroup::Effects; // M6 step 6.5: the volume group of the name (sound_group.h)
    bool pcm = false;                    // decoded offline (else Ogg bytes)
    bool stream = false;                 // D-176: an ogg_stream entry: read from the pack while it plays, nothing of it in RAM
    std::uint8_t sourceChannels = 0;     // channels of the original Ogg
    std::uint8_t playChannels = 0;       // channels the mixer plays (1 for a 3D sound)
    std::uint32_t rate = 0;              // Hz as the mixer plays it
    std::uint32_t frames = 0;            // pcm only
    std::uint32_t ramBytes = 0;          // bytes kept in RAM (0 for a streamed sound; its lanes' blocks are counted by the mixer)
    std::uint32_t cardBytes = 0;         // streamed sounds: the entry's size in the pack
    int source = -1;                     // mixer source
    std::uint8_t defaultVolume255 = 255; // SoundVolume, simulation thread (gxsound.cpp:41-44)
    bool loop = false;                   // LoopSound, simulation thread (gxsound.cpp:32-34)
    bool noFalloff = false;              // SoundNoFalloff, simulation thread (D-181)
    std::uint8_t pack = 0;               // M6 step 6.6: the place of the entry's pack in the list Load was given (0 menu, 1 game, 2 language)
    bool deferred = false;               // AddDeferred: registered, nothing read, no mixer source yet (plays nothing)
};

struct BankStats {
    unsigned sounds = 0;
    unsigned pcm = 0, ogg = 0, sounds2d = 0, sounds3d = 0;
    unsigned streams = 0;                  // D-176: streamed sounds (counted in `sounds` and in sounds2d / sounds3d)
    std::uint64_t pcmBytes = 0, oggBytes = 0;
    std::uint64_t streamBytes = 0;         // their size in the packs (what the load did NOT read into RAM)
    std::uint64_t readMicros = 0;  // the loader's time in the sound read requests
    std::uint64_t totalMicros = 0; // wall time from Begin to End
};

class SoundBank {
  public:
    SoundBank() = default;
    SoundBank(const SoundBank &) = delete;
    SoundBank &operator=(const SoundBank &) = delete;

    // Empties the bank. Then, one call per sound entry in the order the loader reads them (the pack list position `packIndex`: 0 menu,
    // 1 game, 2 language, as a language reload expects): Add takes the entry's stored bytes (the bank keeps them: the mixer does not copy them),
    // checks and describes them and makes the mixer source. False after the first failure (nothing more is added; Error() says which
    // entry and why; the bank is empty). Add does not log. End sorts the index for Find and logs the one AUDIO: line (or the failure);
    // `readMicros` is the loader's time in the sound reads, for that line.
    void Begin();
    bool Add(unsigned packIndex, const assets::Pack &pack, std::uint32_t entry, std::unique_ptr<std::uint8_t[]> blob, Mixer &mixer);
    bool End(platform::Log &log, std::uint64_t readMicros);
    // Between Begin and End: registers `name` (a sound of the pack at `packIndex`) without reading it. It gets its SoundId like
    // any other and stays silent until LoadDeferred reads it. LoadDeferred reads every deferred sound of that list position from
    // `pack` and makes its mixer source; the ids do not change. Only while no game command of those sounds is in flight (the
    // loading screen of Play). False (one "AUDIO: FAIL" line from LoadDeferred) on any error.
    bool AddDeferred(unsigned packIndex, const char *name);
    bool LoadDeferred(assets::Pack &pack, unsigned packIndex, Mixer &mixer, platform::Log &log);
    const char *Error() const { return error_; }
    bool Loaded() const { return count_ != 0; }

    // M6 step 6.6 (D-154, plan 14: "unload and reload only when the language changes"): replaces the sounds of the language pack
    // (the entries Load read from the pack at list position `packIndex`) with those of another language pack, IN PLACE: every
    // SoundId, mixer source number and the name order stay valid, so the game's ids and the loop and volume it set remain. Each old
    // entry is freed as its replacement is made, so the peak is one entry more than the set. Only while no voice and no game command
    // of the language sounds is in flight (the loading screen of Play): the caller guarantees it.
    // Three calls, so that the loader's threads can do the reading and the set-up (D-194):
    //   BeginReload  the two packs must hold exactly the same names (nothing is changed if they differ; "AUDIO: FAIL" line);
    //   Reload       once per sound entry of the new pack, with its stored bytes; a deferred sound is left alone (LoadDeferred
    //                reads it from the new pack when it is needed). One thread. Does not log; false after the first failure.
    //   EndReload    logs the one line (or the failure).
    bool BeginReload(assets::Pack &pack, unsigned packIndex, platform::Log &log);
    bool Reload(unsigned packIndex, const assets::Pack &pack, std::uint32_t entry, std::unique_ptr<std::uint8_t[]> blob,
                Mixer &mixer);
    bool EndReload(platform::Log &log, std::uint64_t readMicros);

    // `path` is the Blitz string ("SFX\\Button.ogg") or an already normalised one. 0 if there is no such entry (Blitz:
    // the file could not be loaded).
    SoundId Find(const char *path, bool use3d) const;
    const SoundInfo *Info(SoundId id) const {
        return id >= 1 && static_cast<unsigned>(id) <= count_ ? &sounds_[id - 1] : nullptr;
    }
    SoundInfo *Mutable(SoundId id) {
        return id >= 1 && static_cast<unsigned>(id) <= count_ ? &sounds_[id - 1] : nullptr;
    }
    unsigned Count() const { return count_; }
    const BankStats &Stats() const { return stats_; }

  private:
    SoundInfo sounds_[kMaxSounds];
    std::unique_ptr<std::uint8_t[]> blobs_[kMaxSounds];
    std::uint16_t order_[kMaxSounds] = {}; // sound indices sorted by name, for Find
    unsigned count_ = 0;
    BankStats stats_;
    bool Fail(const char *name, const char *reason);
    bool failed_ = false;
    char error_[160] = {};
    std::uint64_t beginUs_ = 0;
    // the reload in progress
    bool ReloadFail(const char *name, const char *reason);
    bool reloadFailed_ = false;
    unsigned replaced_ = 0, replacedPcm_ = 0, replacedOgg_ = 0;
    std::uint64_t replacedBytes_ = 0;
    std::uint64_t reloadUs_ = 0;
};

} // namespace audio
