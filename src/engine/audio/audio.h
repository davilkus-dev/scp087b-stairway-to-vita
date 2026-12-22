#pragma once

// Engine audio: the Blitz sound commands the game uses, over SoLoud (M4 step 4.3, D-141 Proposed; plan section 4
// "Audio commands", D-102, D-116). The facade of this module: game and debug code include this header, never SoLoud.
//
// THREADS (D-116)
//   core 1 simulation   calls the Blitz commands below. Never calls SoLoud, never waits: a command is a few bytes in a
//                       lock-free ring (command_queue.h) published once per tick with EndTick(). ChannelPlaying is
//                       answered from the simulation thread's own channel table plus the mirror the audio thread
//                       writes (channel_table.h): a channel started in this tick reads as playing in this tick.
//   core 2 control      a thread of this module that drains the ring (every published tick, polled every 4 ms), plays,
//                       stops and sets gains through the Mixer, recomputes the 3D gains of every positioned channel
//                       from the listener (model3d.h) and reports ended channels. It allocates only inside SoLoud (one
//                       voice instance per play; an Ogg voice also opens its decoder), never in the simulation thread.
//   core 2 mixer       SoLoud's own thread, pinned to core 2 (S-4); calls back into the sources.
//
// BLITZ COMMANDS PORTED (everything game.bb calls; bbaudio.cpp, bbblitz3d.cpp:1322-1337)
//   LoadSound, Load3DSound, SoundVolume, LoopSound, PlaySound, EmitSound (sound_scene.h), StopChannel, ChannelPlaying,
//   ChannelVolume, CreateListener (sound_scene.h).
// REFUSED (not used by game.bb, server.bb or dreamfilter.bb; no stub that pretends): FreeSound, SoundPitch, SoundPan,
//   ChannelPitch, ChannelPan, PauseChannel, ResumeChannel, PlayMusic, PlayCDTrack.

#include "engine/audio/channel_table.h"
#include "engine/audio/command_queue.h"
#include "engine/audio/mixer.h"
#include "engine/audio/model3d.h"
#include "engine/audio/sound_bank.h"
#include "engine/audio/types.h"
#include "platform/log.h"
#include "platform/thread.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace audio {

// M7 (D-159): what the streamed music should be doing (Engine::SetMusic).
enum class MusicMode : std::uint8_t {
    Off,     // fade out (1 s) and stop
    Menu,    // the main menu
    Credits, // the ending-2 credits (the same track; Menu <-> Credits keeps it playing)
};

constexpr unsigned kMaxActiveVoices =
    32; // plan 12.2: raised from SoLoud's 16; the game's voices at one time are measured by the page

struct EngineStats {
    // simulation side
    unsigned liveChannels = 0;
    std::uint32_t plays = 0;      // PlaySound / PlaySoundAt / EmitSound calls that reached a loaded sound
    std::uint32_t noSlot = 0;     // PlaySound found every channel slot live
    std::uint32_t refused = 0;    // a control command could not be queued (ring full)
    std::uint32_t staleCalls = 0; // StopChannel / ChannelVolume on a finished or unknown channel (harmless)
    QueueStats queue;
    // audio control thread
    std::uint32_t drains = 0; // published ticks applied
    std::uint32_t commands = 0;
    std::uint32_t playFailed = 0;   // SoLoud gave no voice (Ogg could not open, or no free voice)
    std::uint32_t activeVoices = 0; // SoLoud's mixed voices (the keep-alive voice is one)
    std::uint32_t voices = 0;       // SoLoud's voices, paused and inaudible ones included
    std::uint32_t pauseChanges = 0;
    bool paused = false;
    // mixer thread
    std::uint32_t mixerCallbacks = 0;
    std::uint32_t mixerMaxGapUs = 0;
    std::uint32_t mixerLateGaps = 0;
    int mixerThread = 0;
    int mixerMask = 0; // affinity mask read back after pinning, or a negative error, or 0 before the first callback
    bool mixerPinned = false;
};

// D-187: for the report after a return from the system (main.cpp).
struct AudioHealth {
    std::uint32_t controlGapUs = 0; // longest time between two passes of the control thread since the last TakeHealth
    std::uint32_t mixerGapUs = 0;   // the same between two callbacks of the mixer
    std::uint32_t starves = 0;      // times a streamed voice ran out of data, since the start
    std::uint32_t silentMs = 0;     // silence played instead, since the start
};

class Engine {
  public:
    Engine();
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    // --- start-up, main thread ---------------------------------------------------------------------------------------
    // Starts SoLoud and the control thread (on core 2). False (logged) on failure.
    bool Start(platform::Log &log);
    // Loads every sound entry of the packs (menu, game, language) into RAM and the mixer, before the first Play. M7 step 7.4 (D-156):
    // the reading is the loader's (assets/pack_loader.h, whose worker thread also calls AddSound for each entry); the three
    // calls bracket it: BeginSoundLoad before the loader starts, EndSoundLoad (render thread) after it has been joined. AddSound does
    // not log; SoundLoadError() says what stopped the load. `packIndex`: 0 menu, 1 game, 2 language (sound_bank.h).
    void BeginSoundLoad() { bank_.Begin(); }
    bool AddSound(unsigned packIndex, const assets::Pack &pack, std::uint32_t entry, std::unique_ptr<std::uint8_t[]> blob) {
        return bank_.Add(packIndex, pack, entry, std::move(blob), mixer_);
    }
    bool EndSoundLoad(platform::Log &log, std::uint64_t readMicros) { return bank_.End(log, readMicros); }
    // A sound that is left out of the load but keeps its place (sound_bank.h AddDeferred / LoadDeferred).
    bool AddDeferredSound(unsigned packIndex, const char *name) { return bank_.AddDeferred(packIndex, name); }
    bool LoadDeferredLanguageSounds(assets::Pack &languagePack, platform::Log &log) {
        return bank_.LoadDeferred(languagePack, kLanguagePackIndex, mixer_, log);
    }
    const char *SoundLoadError() const { return bank_.Error(); }
    void Shutdown();
    bool Running() const { return running_.load(std::memory_order_acquire); }

    // --- M6 step 6.6 (D-154)
    // The language switch: replaces the sounds of the language pack (pack index kLanguagePackIndex of the sound load: en.pak or
    // ru.pak) with those of another language pack, in place (sound_bank.h BeginReload / Reload / EndReload). Call only while the game
    // plays nothing (the loading screen of Play): not from the audio thread, and with no game command of those sounds in flight.
    // ReloadLanguageSound is the loader's worker thread's (it does not log).
    bool BeginLanguageReload(assets::Pack &languagePack, platform::Log &log) {
        return bank_.BeginReload(languagePack, kLanguagePackIndex, log);
    }
    bool ReloadLanguageSound(const assets::Pack &pack, std::uint32_t entry, std::unique_ptr<std::uint8_t[]> blob) {
        return bank_.Reload(kLanguagePackIndex, pack, entry, std::move(blob), mixer_);
    }
    bool EndLanguageReload(platform::Log &log, std::uint64_t readMicros) { return bank_.EndReload(log, readMicros); }
    // The audio of the boot video: sceAvPlayer's decoded PCM (platform/video_player.h) played through this engine's mixer, as one more
    // voice (D-015: no second audio output). It follows the Master volume (SoLoud's global gain) and the EFFECTS group gain (the video
    // is a sound effect, not a music track). Start, Pause, Stop: main thread; Push: the one feeder thread, between Start and Stop.
    bool VideoAudioStart(unsigned rate, unsigned channels, platform::Log &log);
    unsigned VideoAudioPush(const std::int16_t *interleaved, unsigned frames) { return mixer_.StreamPush(interleaved, frames); }
    unsigned VideoAudioQueued() const { return mixer_.StreamQueued(); }
    void VideoAudioPause(bool paused) { mixer_.StreamPause(paused); }
    void VideoAudioStop(platform::Log &log);

    // --- Blitz commands: the simulation thread only
    // -------------------------------------------------------------------- bbaudio.cpp:13-25, 105-109: the file is a
    // pack entry name (`<normalised path>.2d` / `.3d`, D-128). 0 if absent.
    SoundId LoadSound(const char *path) const { return bank_.Find(path, false); }
    SoundId Load3DSound(const char *path) const { return bank_.Find(path, true); }
    // bbaudio.cpp:45-49, gxsound.cpp:41-44: the volume of the NEXT plays of the sound (0..1, truncated to 1/255 steps).
    void SoundVolume(SoundId sound, float volume);
    // NOT a Blitz command: the later plays of this 3D-loaded sound are panned from their position but not attenuated by
    // the distance. For a sound whose loudness the game already sets by distance itself (D-181, OB-011).
    void SoundNoFalloff(SoundId sound);
    // bbaudio.cpp:33-37, gxsound.cpp:32-34: the loop mode of the sample; its later channels loop, and so do the ones
    // playing now (assumption A8: FMOD reads the mode from the sample while mixing).
    void LoopSound(SoundId sound);
    // bbaudio.cpp:57-61, gxsound.cpp:22-25: starts the sound at its default volume; 0 for sound 0 or no free channel.
    ChannelId PlaySound(SoundId sound);
    // bbaudio.cpp:71-74: nothing for 0, a stale or a finished channel.
    void StopChannel(ChannelId channel);
    // bbaudio.cpp:101-103; false for 0 and for a stale handle.
    bool ChannelPlaying(ChannelId channel);
    // bbaudio.cpp:91-94, gxaudio.cpp:24-26: 0..1 (truncated to 1/255, clamped).
    void ChannelVolume(ChannelId channel, float volume);

    // --- A14 (not a Blitz command): a run is over ---------------------------------------------------------------------
    // Stops EVERY channel (2D, 3D, streamed, paused, looping, kept or fire-and-forget), and drops the PlaySound /
    // EmitSound calls made before this one that the control thread has not started yet: none of them starts or resumes
    // afterwards. The music (SetMusic) and the video stream are not channels and go on. Does not need EndTick. Returns how
    // many channels were live (started or requested, not finished or stopped). Simulation thread only. Where the original
    // leaves its main loop the program ends and FMOD with it (game.bb:958, 4352, 5527); the port goes on to its menu.
    unsigned StopAllChannels();

    // --- what sound_scene.h builds on (EmitSound, CreateListener) ----------------------------------------------------
    // gxSound::play3d (gxsound.cpp:27-30): starts the sound positioned at `position`. A 2D-loaded sound ignores the
    // position (D-128: FMOD leaves FSOUND_2D samples out of 3D processing).
    ChannelId PlaySoundAt(SoundId sound, const float position[3]);
    // gxChannel::set3d (gxaudio.cpp:30-32); false if the channel is not live.
    bool SetChannelPosition(ChannelId channel, const float position[3]);
    // gxAudio::set3dListener (gxaudio.cpp:248-251) and set3dOptions (242-246).
    void SetListener(const ListenerPose &pose);
    void SetListenerOptions(float rolloff, float doppler, float distance);

    // Publishes this tick's commands to the audio thread. Once per tick, after the last audio call of the tick.
    void EndTick() { queue_.Publish(); }

    // --- pause (any thread)
    // ------------------------------------------------------------------------------------------- The platform
    // lifecycle (PS button, LiveArea overlay, sleep): every voice pauses and resumes where it was. The game's own pause
    // screen uses the same call through SetGamePaused (M5 decides when).
    void SetSystemPaused(bool paused) { systemPaused_.store(paused, std::memory_order_release); }
    void SetGamePaused(bool paused) { gamePaused_.store(paused, std::memory_order_release); }
    // The player's volume setting (plan 15.3, M6): a master gain over every voice. 1.0 is neutral.
    void SetMasterVolume(float volume) { masterVolume_.store(volume, std::memory_order_release); }
    // M6 step 6.5 (D-152): the Music and Effects volumes of plan 15.3, 0..1 each; a sound's group is that of its pack
    // entry name (sound_group.h). Applied to every playing channel and to the ones that start later, by the control
    // thread.
    void SetGroupVolume(SoundGroup group, float volume) {
        groupVolume_[static_cast<unsigned>(group)].store(volume, std::memory_order_release);
    }

    // --- D-187: the return from the system (any one thread) ------------------------------------------------------------
    void NoteResume(); // starts a new window of the gaps
    AudioHealth TakeHealth();

    // --- M7 (D-159): the music of the main menu and of the ending-2 credits, STREAMED (mixer.h MusicLoad: an Ogg read from the pack
    // while it plays, never in RAM). LoadMenuMusic: main thread, once, after Start: the track is opened TWICE (two mixer slots, each
    // with its own file handle and read-ahead), so that one pass can start on the second voice while the first one ends.
    // SetMusic: any thread; the control thread follows it. From silence, Menu or Credits starts a pass from the track's start and
    // fades it in over kMusicFadeUs. Each pass plays ONCE; kLoopOverlapUs before its end the next pass starts on the other voice
    // from the start, fading in over kLoopFadeInUs, while the ending one fades out over the overlap (a crossfade: the file ends in
    // a 1 s fade to silence and starts loud, so a plain loop would jump). Menu <-> Credits while playing changes nothing. Off fades
    // every voice out over kMusicFadeUs and stops. Volume: the Music group's (and the Master, SoLoud's global volume); the system's
    // pause pauses it like every voice. MenuMusicSilent: true once every voice has stopped (or none started).
    bool LoadMenuMusic(const char *packPath, std::uint32_t packId, const char *entryName, platform::Log &log);
    void SetMusic(MusicMode mode) { musicMode_.store(static_cast<std::uint8_t>(mode), std::memory_order_release); }
    // C10 (D-178): a level (0..1) on top of the fades and the Music volume: the credits' envelope (game/credits_music.h), 1
    // everywhere else. While the music sounds it moves no faster than full scale in kMusicFadeUs (credits left early: no
    // jump to full); from silence it is taken at once (so a pass can start quietly).
    void SetMusicLevel(float level) { musicLevel_.store(level, std::memory_order_release); }
    // The voice of the current pass and the seconds it has played (voice 0: none), as of the control thread's last loop.
    struct MusicPosition {
        std::uint32_t voice = 0;
        double seconds = 0.0;
    };
    MusicPosition MusicNow() const {
        const std::uint64_t packed = musicNow_.load(std::memory_order_acquire);
        return {static_cast<std::uint32_t>(packed >> 32), static_cast<double>(packed & 0xFFFFFFFFu) / 1000.0};
    }
    bool MenuMusicSilent() const { return musicSilent_.load(std::memory_order_acquire); }
    MusicStats MenuMusicStats(int slot) const { return mixer_.MusicStatistics(slot); }
    std::uint32_t MenuMusicLoops() const { return musicLoops_.load(std::memory_order_relaxed); } // crossfaded loop points so far
    static constexpr std::uint64_t kMusicFadeUs = 1000000;   // 1 s fade in from silence and out to silence (owner, 2026-12-08)
    static constexpr std::uint64_t kLoopOverlapUs = 1500000; // the next pass starts 1.5 s before the end of the current one
    static constexpr std::uint64_t kLoopFadeInUs = 750000;   // ... and fades in over 0.75 s, while the ending pass fades out

    // D-176: the streamed GAME sounds' counters (sound_bank.h: the long music tracks read from the pack while they play), all together.
    GameStreamStats GameStreams() const { return mixer_.GameStreams(); }
    // One boot.log line about them: `AUDIO: game streams (<why>): ...`, written into `buffer` (no newline, always terminated). Any thread.
    void DescribeGameStreams(char *buffer, std::size_t capacity, const char *why) const;

    EngineStats Stats() const;
    const SoundBank &Bank() const { return bank_; }

  private:
    struct AudioChannel {
        bool active = false;
        std::uint32_t serial = 0;
        SoundId sound = 0;
        Voice voice = 0;
        int source = -1;
        bool is3d = false;
        bool falloff = true; // false: SoundNoFalloff (panned, not attenuated)
        SoundGroup group = SoundGroup::Effects;
        float volume = 1.0f;    // ChannelVolume as 0..1
        float position[3] = {}; // 3D sounds
        float appliedVolume = -1.0f, appliedLeft = -1.0f, appliedRight = -1.0f;
        std::uint16_t epoch = 0; // the stop generation of its Play command (A14)
    };

    ChannelId StartChannel(SoundId sound, const float *position);
    static void WorkerEntry(void *self);
    void WorkerMain();
    void Drain();
    void Apply(const Command &command);
    void Play(const Command &command);
    void ApplyGains(AudioChannel &channel);
    void EndChannel(unsigned slot);
    void Reap();
    void MaintainPause();
    void ApplyStopAll();
    void MaintainPin();
    void MaintainMusic();

    Mixer mixer_;
    SoundBank bank_;
    Mirror mirror_;
    ChannelTable table_{mirror_};
    CommandQueue queue_;
    platform::Thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_{false};
    std::atomic<bool> systemPaused_{false}, gamePaused_{false};
    std::atomic<std::uint32_t> stopEpoch_{0}; // A14: StopAllChannels counts here (written by the simulation thread only)
    std::atomic<float> masterVolume_{1.0f};
    std::atomic<float> groupVolume_[kSoundGroupCount] = {{1.0f}, {1.0f}}; // M6 step 6.5
    // M7 (D-159): the streamed music (the control thread owns everything below `musicLoops_`)
    std::atomic<std::uint8_t> musicMode_{0};
    std::atomic<bool> musicSilent_{true};
    std::atomic<std::uint32_t> musicLoops_{0};
    std::atomic<float> musicLevel_{1.0f};      // C10: SetMusicLevel
    std::atomic<std::uint64_t> musicNow_{0};   // C10: (voice << 32) | milliseconds played, one value so it is never torn
    std::atomic<std::uint32_t> maxPassGapUs_{0}, resumes_{0}; // D-187
    float musicGain_ = 1.0f;                   // C10: the level in force (control thread)
    struct MusicVoice {
        Voice voice = 0;
        float level = 0.0f;    // 0..1, the fade
        float applied = -1.0f; // the gain last given to the mixer
        bool outgoing = false; // fading out under the next pass
    };
    MusicVoice music_[kMusicSlots];
    int musicActive_ = -1;      // the slot of the pass that is not fading out
    double musicLengthS_ = 0.0; // the track's length (WavStream::getLength)
    std::uint64_t musicLastUs_ = 0;

    // simulation-thread counters
    std::uint32_t refused_ = 0, staleCalls_ = 0, plays_ = 0;

    // audio-control-thread state (written by the worker only)
    AudioChannel channels_[kChannelSlots];
    ListenerPose listener_;
    Model3dOptions options_;
    bool paused_ = false;
    std::uint16_t appliedEpoch_ = 0; // the stop generation already carried out
    float appliedMaster_ = 1.0f;
    float appliedGroup_[kSoundGroupCount] = {1.0f, 1.0f};
    float GroupGain(SoundGroup group) const;
    bool pinned_ = false;
    std::atomic<std::uint32_t> drains_{0}, commands_{0}, playFailed_{0}, activeVoices_{0}, voiceCount_{0},
        pauseChanges_{0};
    std::atomic<bool> pausedFlag_{false};
    std::atomic<int> mixerMask_{0};
    std::atomic<bool> mixerPinnedFlag_{false};
};

} // namespace audio
