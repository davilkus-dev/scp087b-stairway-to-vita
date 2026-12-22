#include "engine/audio/audio.h"

#include "platform/runtime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace audio {
namespace {

constexpr std::uint32_t kWorkerPeriodUs = 4000; // the control thread looks for a published tick every 4 ms
constexpr unsigned kReapEvery = 4;              // and for finished voices every 16 ms
constexpr float kGainEpsilon = 1.0e-4f;
// D-187: the most one pass of the control thread may move a fade. After a stall of this thread a fade goes on from where
// it was instead of jumping to its end.
constexpr std::uint64_t kMaxFadeStepUs = 100000;
} // namespace

Engine::Engine() = default;

Engine::~Engine() {
    Shutdown();
}

bool Engine::Start(platform::Log &log) {
    if (running_.load(std::memory_order_acquire)) {
        return true;
    }
    if (!mixer_.Init(kMaxActiveVoices, log)) {
        return false;
    }
    stop_.store(false, std::memory_order_release);
    if (!thread_.Start("audio_control", 2, &Engine::WorkerEntry, this)) {
        log.Write("AUDIO: FAIL the control thread did not start\n");
        log.Flush();
        mixer_.Shutdown();
        return false;
    }
    running_.store(true, std::memory_order_release);
    log.Write("AUDIO: control thread started on core 2 (poll %u ms, queue %u commands of %u bytes, %u channel slots)\n",
              kWorkerPeriodUs / 1000, CommandQueue::kCapacity, static_cast<unsigned>(sizeof(Command)), kChannelSlots);
    log.Flush();
    return true;
}

bool Engine::ReloadLanguageSounds(assets::Pack &languagePack, platform::Log &log, ProgressHook hook, void *user) {
    return bank_.ReloadPack(languagePack, kLanguagePackIndex, mixer_, log, hook, user);
}

bool Engine::VideoAudioStart(unsigned rate, unsigned channels, platform::Log &log) {
    return mixer_.StreamStart(rate, channels, GroupGain(SoundGroup::Effects), log);
}

void Engine::VideoAudioStop(platform::Log &log) {
    mixer_.StreamStop();
    const StreamStats stats = mixer_.StreamStatistics();
    log.Write("AUDIO: video stream stopped: pushed %u frames, played %u, dropped %u, underruns %u, still queued %u\n",
              stats.pushedFrames, stats.playedFrames, stats.droppedFrames, stats.underruns, stats.queuedFrames);
    log.Flush();
}

void Engine::Shutdown() {
    if (!running_.exchange(false, std::memory_order_acq_rel)) {
        return;
    }
    stop_.store(true, std::memory_order_release);
    thread_.Join();
    mixer_.Shutdown();
}

// --- simulation thread ---------------------------------------------------------------------------------------------

void Engine::SoundVolume(SoundId sound, float volume) {
    if (SoundInfo *info = bank_.Mutable(sound)) {
        info->defaultVolume255 = ToVolume255(volume);
    }
}

void Engine::SoundNoFalloff(SoundId sound) {
    if (SoundInfo *info = bank_.Mutable(sound)) {
        info->noFalloff = true;
    }
}

void Engine::LoopSound(SoundId sound) {
    SoundInfo *info = bank_.Mutable(sound);
    if (info == nullptr) {
        return; // bbaudio.cpp:34 `if( !sound ) return`
    }
    info->loop = true;
    Command c;
    c.op = Op::LoopSound;
    c.sound = sound;
    if (!queue_.Push(c)) {
        // The control thread would not learn about the loop: the same counter as every refused control command.
        ++refused_;
    }
}

ChannelId Engine::StartChannel(SoundId sound, const float *position) {
    const SoundInfo *info = bank_.Info(sound);
    if (info == nullptr) {
        return 0; // bbaudio.cpp:58
    }
    ++plays_;
    const ChannelId channel = table_.Allocate(sound);
    if (channel == 0) {
        return 0; // gxaudio.cpp:197: FMOD had no free channel
    }
    Command c;
    c.op = Op::Play;
    c.slot = static_cast<std::uint16_t>(SlotOf(channel));
    c.serial = SerialOf(channel);
    c.sound = sound;
    c.volume255 = info->defaultVolume255;
    c.epoch = static_cast<std::uint16_t>(stopEpoch_.load(std::memory_order_relaxed));
    if (position != nullptr) {
        c.flags = kPlayHasPosition;
        c.v[0] = position[0];
        c.v[1] = position[1];
        c.v[2] = position[2];
    }
    if (info->noFalloff) {
        c.flags |= kPlayNoFalloff;
    }
    if (!queue_.Push(c)) {
        table_.Release(channel);
        ++refused_;
        return 0;
    }
    return channel;
}

ChannelId Engine::PlaySound(SoundId sound) {
    return StartChannel(sound, nullptr);
}

ChannelId Engine::PlaySoundAt(SoundId sound, const float position[3]) {
    return StartChannel(sound, position);
}

void Engine::StopChannel(ChannelId channel) {
    ChannelTable::Resolved r;
    if (!table_.Resolve(channel, r)) {
        if (channel != 0) {
            ++staleCalls_;
        }
        return;
    }
    table_.MarkStopped(channel);
    Command c;
    c.op = Op::Stop;
    c.slot = static_cast<std::uint16_t>(r.slot);
    c.serial = r.serial;
    if (!queue_.Push(c)) {
        ++refused_;
    }
}

bool Engine::ChannelPlaying(ChannelId channel) {
    return table_.IsPlaying(channel);
}

unsigned Engine::StopAllChannels() {
    const unsigned stopped = table_.StopAll();
    // Not a queued command: no tick may follow (the main menu sends none), and it must be in force before an unpause
    // that follows it (release here; MaintainPause reads the pause flags first, then this).
    stopEpoch_.fetch_add(1, std::memory_order_release);
    return stopped;
}

void Engine::ChannelVolume(ChannelId channel, float volume) {
    ChannelTable::Resolved r;
    if (!table_.Resolve(channel, r)) {
        if (channel != 0) {
            ++staleCalls_;
        }
        return;
    }
    Command c;
    c.op = Op::Volume;
    c.slot = static_cast<std::uint16_t>(r.slot);
    c.serial = r.serial;
    c.volume255 = ToVolume255(volume);
    if (!queue_.Push(c)) {
        ++refused_;
    }
}

bool Engine::SetChannelPosition(ChannelId channel, const float position[3]) {
    ChannelTable::Resolved r;
    if (!table_.Resolve(channel, r)) {
        return false;
    }
    Command c;
    c.op = Op::Position;
    c.slot = static_cast<std::uint16_t>(r.slot);
    c.serial = r.serial;
    c.v[0] = position[0];
    c.v[1] = position[1];
    c.v[2] = position[2];
    queue_.PushPosition(c); // dropped (and counted) when the ring is nearly full: the next tick repeats it
    return true;
}

void Engine::SetListener(const ListenerPose &pose) {
    Command c;
    c.op = Op::Listener;
    for (int i = 0; i < 3; ++i) {
        c.v[i] = pose.pos[i];
        c.v[3 + i] = pose.forward[i];
        c.v[6 + i] = pose.up[i];
    }
    queue_.PushPosition(c);
}

void Engine::SetListenerOptions(float rolloff, float doppler, float distance) {
    Command c;
    c.op = Op::Options;
    c.v[0] = rolloff;
    c.v[1] = doppler;
    c.v[2] = distance;
    if (!queue_.Push(c)) {
        ++refused_;
    }
}

void Engine::DescribeGameStreams(char *buffer, std::size_t capacity, const char *why) const {
    const GameStreamStats g = mixer_.GameStreams();
    std::snprintf(buffer, capacity,
                  "AUDIO: game streams (%s): %u sources, %u lanes open (%u extra, made for overlapping voices), about %.0f KiB of RAM; "
                  "%u plays (%u on an idle lane, %u refused: source at %u voices); %u block reads = %.1f MiB, %u errors, %u reopens, "
                  "longest read %u us (reader thread); longest Play on the control thread %u us",
                  why, g.sources, g.lanes, g.laneOpens, static_cast<double>(g.ramBytes) / 1024.0, g.plays, g.laneReuses, g.noLane,
                  static_cast<unsigned>(kMaxLanesPerSource), g.reads, static_cast<double>(g.bytes) / 1048576.0, g.readErrors, g.reopens,
                  g.maxReadUs, g.maxStartUs);
}

EngineStats Engine::Stats() const {
    EngineStats s;
    s.liveChannels = table_.LiveCount();
    s.noSlot = table_.NoSlotCount();
    s.plays = plays_;
    s.refused = refused_;
    s.staleCalls = staleCalls_;
    s.queue = queue_.Stats();
    s.drains = drains_.load(std::memory_order_relaxed);
    s.commands = commands_.load(std::memory_order_relaxed);
    s.playFailed = playFailed_.load(std::memory_order_relaxed);
    s.activeVoices = activeVoices_.load(std::memory_order_relaxed);
    s.voices = voiceCount_.load(std::memory_order_relaxed);
    s.pauseChanges = pauseChanges_.load(std::memory_order_relaxed);
    s.paused = pausedFlag_.load(std::memory_order_relaxed);
    const MixerShared &m = mixer_.Shared();
    s.mixerCallbacks = m.callbacks.load(std::memory_order_relaxed);
    s.mixerMaxGapUs = m.maxGapUs.load(std::memory_order_relaxed);
    s.mixerLateGaps = m.lateGaps.load(std::memory_order_relaxed);
    s.mixerThread = m.mixerThread.load(std::memory_order_acquire);
    s.mixerMask = mixerMask_.load(std::memory_order_relaxed);
    s.mixerPinned = mixerPinnedFlag_.load(std::memory_order_relaxed);
    return s;
}

// --- audio control thread (core 2) ----------------------------------------------------------------------------------

void Engine::WorkerEntry(void *self) {
    static_cast<Engine *>(self)->WorkerMain();
}

void Engine::WorkerMain() {
    unsigned loop = 0;
    std::uint64_t lastPassUs = platform::MonotonicMicros();
    std::uint32_t lastPassResumes = 0;
    while (!stop_.load(std::memory_order_acquire)) {
        const std::uint64_t passUs = platform::MonotonicMicros();
        // D-187: the longest time between two passes since the last TakeHealth (a freeze that spans the resume is not
        // one of the return's)
        const std::uint32_t resumes = resumes_.load(std::memory_order_relaxed);
        if (resumes == lastPassResumes) {
            const std::uint32_t gap = static_cast<std::uint32_t>(passUs - lastPassUs);
            if (gap > maxPassGapUs_.load(std::memory_order_relaxed)) {
                maxPassGapUs_.store(gap, std::memory_order_relaxed);
            }
        }
        lastPassUs = passUs;
        lastPassResumes = resumes;
        MaintainPin();
        MaintainPause();
        MaintainMusic();
        if (queue_.HasPublished()) {
            Drain();
        }
        if (++loop % kReapEvery == 0) {
            Reap();
            activeVoices_.store(mixer_.ActiveVoices(), std::memory_order_relaxed);
            voiceCount_.store(mixer_.VoiceCount(), std::memory_order_relaxed);
        }
        platform::SleepMicros(kWorkerPeriodUs);
    }
    for (unsigned slot = 0; slot < kChannelSlots; ++slot) {
        if (channels_[slot].active) {
            mixer_.Stop(channels_[slot].voice);
            channels_[slot].active = false;
        }
    }
    for (MusicVoice &m : music_) {
        if (m.voice != 0) {
            mixer_.Stop(m.voice);
            m = MusicVoice{};
        }
    }
}

void Engine::MaintainPin() {
    if (pinned_) {
        return;
    }
    const int thread = mixer_.Shared().mixerThread.load(std::memory_order_acquire);
    if (thread == 0) {
        return;
    }
    // S-4 (D-102): SoLoud's mixer thread is moved to core 2 after its first callback, as the probe did.
    const int mask = platform::PinThreadToCore(thread, 2);
    mixerMask_.store(mask, std::memory_order_relaxed);
    mixerPinnedFlag_.store(platform::MaskIsCore(mask, 2), std::memory_order_release);
    pinned_ = true;
}

void Engine::MaintainPause() {
    const bool want = systemPaused_.load(std::memory_order_acquire) || gamePaused_.load(std::memory_order_acquire);
    ApplyStopAll(); // A14: AFTER the flags are read and BEFORE they are applied, so a stopped voice is never resumed
    if (want != paused_) {
        // Voice by voice, not SoLoud's pause-all: the keep-alive voice keeps ticking so that the mixer's callbacks stay
        // measurable while the game is silent, and a voice started while paused starts paused (Play).
        for (unsigned slot = 0; slot < kChannelSlots; ++slot) {
            if (channels_[slot].active) {
                mixer_.SetPause(channels_[slot].voice, want);
            }
        }
        for (const MusicVoice &m : music_) {
            if (m.voice != 0) {
                mixer_.SetPause(m.voice, want);
            }
        }
        paused_ = want;
        pausedFlag_.store(want, std::memory_order_relaxed);
        pauseChanges_.fetch_add(1, std::memory_order_relaxed);
    }
    const float master = masterVolume_.load(std::memory_order_acquire);
    if (master != appliedMaster_) {
        mixer_.SetGlobalVolume(master < 0.0f ? 0.0f : master);
        appliedMaster_ = master;
    }
    // M6 step 6.5: a Music or Effects change reaches the voices that are playing now at once (the menus send no ticks)
    bool groupChanged = false;
    for (unsigned g = 0; g < kSoundGroupCount; ++g) {
        const float gain = GroupGain(static_cast<SoundGroup>(g));
        if (gain != appliedGroup_[g]) {
            appliedGroup_[g] = gain;
            groupChanged = true;
        }
    }
    if (groupChanged) {
        for (AudioChannel &channel : channels_) {
            if (channel.active) {
                ApplyGains(channel);
            }
        }
    }
}

// A14: the voices of the channels started before the latest StopAllChannels. Their mirror marks keep the handles finished.
void Engine::ApplyStopAll() {
    const std::uint16_t epoch = static_cast<std::uint16_t>(stopEpoch_.load(std::memory_order_acquire));
    if (epoch == appliedEpoch_) {
        return;
    }
    appliedEpoch_ = epoch;
    for (unsigned slot = 0; slot < kChannelSlots; ++slot) {
        if (channels_[slot].active && channels_[slot].epoch != epoch) {
            mixer_.Stop(channels_[slot].voice);
            EndChannel(slot);
        }
    }
}

void Engine::Drain() {
    Command command;
    while (queue_.Pop(command)) {
        Apply(command);
        commands_.fetch_add(1, std::memory_order_relaxed);
    }
    // update3dAudio's place (gxaudio.cpp:250 FSOUND_Update): after a whole tick of commands, every positioned channel
    // gets its gains from the listener and its position of that tick.
    for (AudioChannel &channel : channels_) {
        if (channel.active) {
            ApplyGains(channel);
        }
    }
    drains_.fetch_add(1, std::memory_order_relaxed);
}

void Engine::Apply(const Command &c) {
    switch (c.op) {
    case Op::Play:
        Play(c);
        break;
    case Op::Stop:
        if (c.slot < kChannelSlots && channels_[c.slot].active && channels_[c.slot].serial == c.serial) {
            mixer_.Stop(channels_[c.slot].voice);
            EndChannel(c.slot);
        }
        break;
    case Op::Volume:
        if (c.slot < kChannelSlots && channels_[c.slot].active && channels_[c.slot].serial == c.serial) {
            channels_[c.slot].volume = static_cast<float>(c.volume255) / 255.0f;
        }
        break;
    case Op::Position:
        if (c.slot < kChannelSlots && channels_[c.slot].active && channels_[c.slot].serial == c.serial) {
            std::memcpy(channels_[c.slot].position, c.v, sizeof(float) * 3);
        }
        break;
    case Op::Listener:
        std::memcpy(listener_.pos, c.v, sizeof(float) * 3);
        std::memcpy(listener_.forward, c.v + 3, sizeof(float) * 3);
        std::memcpy(listener_.up, c.v + 6, sizeof(float) * 3);
        break;
    case Op::LoopSound: {
        const SoundInfo *info = bank_.Info(c.sound);
        if (info != nullptr) {
            mixer_.LoopSource(info->source);
            for (const AudioChannel &channel : channels_) {
                if (channel.active && channel.sound == c.sound) {
                    mixer_.LoopVoice(info->source, channel.voice);
                }
            }
        }
        break;
    }
    case Op::Options:
        options_.rolloff = c.v[0];
        options_.distanceScale = c.v[2] > 0.0f ? c.v[2] : 1.0f;
        // c.v[1], the doppler scale, is accepted and not applied (A5 in model3d.h)
        break;
    }
}

void Engine::Play(const Command &c) {
    const SoundInfo *info = bank_.Info(c.sound);
    if (c.slot >= kChannelSlots) {
        return;
    }
    ApplyStopAll();
    if (c.epoch != appliedEpoch_) { // requested before a StopAllChannels, not started yet: it never starts (A14)
        mirror_.MarkEnded(c.slot, c.serial);
        return;
    }
    if (channels_[c.slot].active) {
        // The simulation thread reuses a slot only after its channel is over, so this means a lost end mark: stop the
        // old voice rather than leak it.
        mixer_.Stop(channels_[c.slot].voice);
        channels_[c.slot].active = false;
    }
    if (info == nullptr) {
        mirror_.MarkEnded(c.slot, c.serial);
        return;
    }
    AudioChannel &channel = channels_[c.slot];
    channel = AudioChannel{};
    channel.serial = c.serial;
    channel.epoch = c.epoch;
    channel.sound = c.sound;
    channel.source = info->source;
    channel.is3d = info->is3d;
    channel.group = info->group;
    channel.volume = static_cast<float>(c.volume255) / 255.0f;
    // A play without a position leaves v at 0: a 3D-loaded sound started with PlaySound sits at the world origin (A6,
    // D-141; the game no longer does that, D-181).
    std::memcpy(channel.position, c.v, sizeof(float) * 3);
    channel.falloff = (c.flags & kPlayNoFalloff) == 0;

    float volume = channel.volume * GroupGain(channel.group), left = 1.0f, right = 1.0f;
    if (channel.is3d) {
        const Gains3d g = Compute3d(listener_, channel.position, options_);
        volume *= channel.falloff ? g.attenuation : 1.0f;
        left = g.left;
        right = g.right;
    }
    channel.voice = mixer_.Play(channel.source, volume, left, right, paused_);
    if (channel.voice == 0) {
        playFailed_.fetch_add(1, std::memory_order_relaxed);
        mirror_.MarkEnded(c.slot, c.serial);
        return;
    }
    channel.active = true;
    channel.appliedVolume = volume;
    channel.appliedLeft = left;
    channel.appliedRight = right;
}

// The Music or Effects volume of the player's settings (0..1), the same for every sound of the group.
bool Engine::LoadMenuMusic(const char *packPath, std::uint32_t packId, const char *entryName, platform::Log &log) {
    // The same entry twice, each played once per pass (not looped by SoLoud): MaintainMusic does the loop, with a crossfade.
    const bool ok = mixer_.MusicLoad(0, packPath, packId, entryName, /*loop*/ false, log) &&
                    mixer_.MusicLoad(1, packPath, packId, entryName, /*loop*/ false, log);
    musicLengthS_ = mixer_.MusicLength(0);
    return ok;
}

// M7 (D-159): the control thread's side of the music. Runs every loop (4 ms). The fades are ours, in steps of the loop's real
// elapsed time (not SoLoud's fader), so the Music volume can change during them; they do not advance while the system has the app
// paused (the voices' stream time does not either).
void Engine::MaintainMusic() {
    if (!mixer_.MusicLoaded(0) || !mixer_.MusicLoaded(1)) {
        return;
    }
    const std::uint64_t now = platform::MonotonicMicros();
    const std::uint64_t elapsed = musicLastUs_ == 0 || paused_ ? 0 : std::min(now - musicLastUs_, kMaxFadeStepUs);
    musicLastUs_ = now;
    const bool want = static_cast<MusicMode>(musicMode_.load(std::memory_order_acquire)) != MusicMode::Off;
    for (int i = 0; i < kMusicSlots; ++i) { // a pass that has played to its end
        if (music_[i].voice != 0 && !mixer_.IsPlaying(music_[i].voice)) {
            music_[i] = MusicVoice{};
            if (musicActive_ == i) {
                musicActive_ = -1;
            }
        }
    }
    // C10: the level follows its target; from silence it is taken at once
    const float level = std::min(1.0f, std::max(0.0f, musicLevel_.load(std::memory_order_acquire)));
    if (music_[0].voice == 0 && music_[1].voice == 0) {
        musicGain_ = level;
    } else {
        const float most = static_cast<float>(elapsed) / static_cast<float>(kMusicFadeUs);
        musicGain_ += std::min(most, std::max(-most, level - musicGain_));
    }
    auto start = [&](int slot) {
        MusicVoice &m = music_[slot];
        m = MusicVoice{};
        m.voice = mixer_.MusicPlay(slot, 0.0f, paused_);
        m.applied = 0.0f;
        if (m.voice == 0) {
            playFailed_.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        musicActive_ = slot;
        return true;
    };
    if (want) {
        if (musicActive_ < 0) { // from silence (or the pass ended without a successor): a new pass, faded in
            const int slot = music_[0].voice == 0 ? 0 : 1;
            if (music_[slot].voice == 0) {
                start(slot);
            }
        } else if (musicLengthS_ > 0.0) { // near the end of the pass: the next one starts on the other voice
            const int other = 1 - musicActive_;
            const double left = musicLengthS_ - mixer_.VoiceTime(music_[musicActive_].voice);
            if (music_[other].voice == 0 && left * 1.0e6 <= static_cast<double>(kLoopOverlapUs)) {
                const int ending = musicActive_;
                if (start(other)) {
                    music_[ending].outgoing = true;
                    musicLoops_.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    }
    bool any = false;
    for (int i = 0; i < kMusicSlots; ++i) {
        MusicVoice &m = music_[i];
        if (m.voice == 0) {
            continue;
        }
        float step;
        if (want && mixer_.VoiceStarved(m.voice)) {
            step = 0.0f; // D-187: nothing is heard of it: the fade waits with it (the fade to silence still runs)
        } else if (!want) {
            step = -static_cast<float>(elapsed) / static_cast<float>(kMusicFadeUs);
        } else if (m.outgoing) {
            step = -static_cast<float>(elapsed) / static_cast<float>(kLoopOverlapUs);
        } else {
            const bool looped = music_[1 - i].outgoing; // a loop's new pass fades in faster than a start from silence
            step = static_cast<float>(elapsed) / static_cast<float>(looped ? kLoopFadeInUs : kMusicFadeUs);
        }
        m.level = std::min(1.0f, std::max(0.0f, m.level + step));
        if (m.level <= 0.0f && (m.outgoing || !want)) {
            mixer_.Stop(m.voice);
            if (musicActive_ == i) {
                musicActive_ = -1;
            }
            m = MusicVoice{};
            continue;
        }
        any = true;
        const float volume = m.level * musicGain_ * GroupGain(SoundGroup::Music);
        if (std::fabs(volume - m.applied) > kGainEpsilon) {
            mixer_.SetGains(m.voice, volume, 1.0f, 1.0f);
            m.applied = volume;
        }
    }
    musicSilent_.store(!any, std::memory_order_release);
    std::uint64_t position = 0;
    if (musicActive_ >= 0) {
        const Voice voice = music_[musicActive_].voice;
        position = (static_cast<std::uint64_t>(voice) << 32) |
                   static_cast<std::uint32_t>(mixer_.VoiceTime(voice) * 1000.0);
    }
    musicNow_.store(position, std::memory_order_release);
}

void Engine::NoteResume() {
    resumes_.fetch_add(1, std::memory_order_relaxed);
    maxPassGapUs_.store(0, std::memory_order_relaxed);
    mixer_.NoteResume();
}

AudioHealth Engine::TakeHealth() {
    const MixerHealth m = mixer_.TakeHealth();
    AudioHealth h;
    h.controlGapUs = maxPassGapUs_.exchange(0, std::memory_order_relaxed);
    h.mixerGapUs = m.maxGapUs;
    h.starves = m.starves;
    h.silentMs = m.silentMs;
    return h;
}

float Engine::GroupGain(SoundGroup group) const {
    const float gain = groupVolume_[static_cast<unsigned>(group)].load(std::memory_order_acquire);
    return gain < 0.0f ? 0.0f : (gain > 1.0f ? 1.0f : gain);
}

void Engine::ApplyGains(AudioChannel &channel) {
    float volume = channel.volume * GroupGain(channel.group), left = 1.0f, right = 1.0f;
    if (channel.is3d) {
        const Gains3d g = Compute3d(listener_, channel.position, options_);
        volume *= channel.falloff ? g.attenuation : 1.0f;
        left = g.left;
        right = g.right;
    }
    if (std::fabs(volume - channel.appliedVolume) > kGainEpsilon ||
        std::fabs(left - channel.appliedLeft) > kGainEpsilon ||
        std::fabs(right - channel.appliedRight) > kGainEpsilon) {
        mixer_.SetGains(channel.voice, volume, left, right);
        channel.appliedVolume = volume;
        channel.appliedLeft = left;
        channel.appliedRight = right;
    }
}

void Engine::EndChannel(unsigned slot) {
    mirror_.MarkEnded(slot, channels_[slot].serial);
    channels_[slot].active = false;
}

void Engine::Reap() {
    for (unsigned slot = 0; slot < kChannelSlots; ++slot) {
        if (channels_[slot].active && !mixer_.IsPlaying(channels_[slot].voice)) {
            EndChannel(slot);
        }
    }
}

} // namespace audio
