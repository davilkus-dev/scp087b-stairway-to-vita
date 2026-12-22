#include "debug/sound_test.h"

#include "engine/render/draw2d.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace debug {
namespace {

constexpr unsigned kListRows = 14;
constexpr float kTwoPi = 6.28318530718f;
constexpr float kCircleSeconds = 12.0f; // one revolution
constexpr float kNearRadius = 2.0f;
constexpr float kFarRadius = 12.0f;
constexpr float kFixedAhead = 3.0f;
constexpr int kMusicRiseTicks = 100; // game.bb:1030: ChannelVolume MusicChannel, 1.0 - (MusicTimer / 100.0)
constexpr int kMusicFallTicks = 30;  // game.bb:2937: ChannelVolume MusicChannel, (30 - FloorTimer(i)) / 30.0
constexpr unsigned kTicksPerSecond = 60;
enum Colour : std::uint8_t { kWhite, kYellow, kGreen, kRed };

} // namespace

bool SoundTest::Init(audio::Engine *engine, scene::Scene &scene, scene::EntityId camera, platform::Log &log) {
    engine_ = engine;
    camera_ = camera;
    if (engine_ == nullptr) {
        log.Write("SOUNDTEST: no audio engine (it did not start); the page will say so\n");
        log.Flush();
        return true;
    }
    sounds_.reset(new audio::SoundScene(*engine_));
    if (!sounds_->CreateListener(scene, camera)) { // game.bb:478: microphone = CreateListener(camera)
        log.Write("SOUNDTEST: FAIL CreateListener\n");
        log.Flush();
        return false;
    }
    fixed_ = scene.CreatePivot();
    circler_ = scene.CreatePivot();
    const audio::SoundBank &bank = engine_->Bank();
    circleSound_ = engine_->Load3DSound("SFX\\Radio\\radioMusic.ogg"); // game.bb:5175 EmitSound(radioMusic, Radio)
    std::uint32_t largest = 0;
    for (unsigned id = 1; id <= bank.Count(); ++id) {
        const audio::SoundInfo *info = bank.Info(static_cast<audio::SoundId>(id));
        if (circleSound_ == 0 && info->is3d) {
            circleSound_ = static_cast<audio::SoundId>(id);
        }
        const std::uint32_t size = info->ramBytes != 0 ? info->ramBytes : info->cardBytes; // D-176: a streamed sound has no RAM bytes
        if (!info->is3d && !info->pcm && size > largest) {
            largest = size; // the longest 2d Ogg stands in for the game's music tracks (now a streamed one: Ice Demon)
            musicSound_ = static_cast<audio::SoundId>(id);
        }
    }
    log.Write("SOUNDTEST: ready, %u sounds; circle sound=%s music sound=%s; open from the debug menu\n", bank.Count(),
              circleSound_ != 0 ? bank.Info(circleSound_)->name : "-",
              musicSound_ != 0 ? bank.Info(musicSound_)->name : "-");
    log.Flush();
    return true;
}

void SoundTest::StopAll() {
    if (engine_ == nullptr) {
        return;
    }
    for (unsigned id = 0; id <= audio::kMaxSounds; ++id) {
        for (unsigned k = 0; k < kCopies; ++k) {
            if (copies_[id][k] != 0) {
                engine_->StopChannel(copies_[id][k]);
            }
        }
    }
    engine_->StopChannel(circleChannel_);
    engine_->StopChannel(musicChannel_);
}

void SoundTest::Shutdown() {
    *this = SoundTest{}; // sounds_ (the listener of the freed scene) and every handle of the page
}

void SoundTest::Select(int delta) {
    const int count = static_cast<int>(engine_->Bank().Count());
    if (count == 0) {
        return;
    }
    selected_ = std::max(1, std::min(count, selected_ + delta));
}

void SoundTest::PlaySelected(scene::Scene &scene, bool loop, LogQueue &queue) {
    const audio::SoundId sound = static_cast<audio::SoundId>(selected_);
    const audio::SoundInfo *info = engine_->Bank().Info(sound);
    if (info == nullptr) {
        return;
    }
    // A copy slot of this entry that is free (never used, or its channel has ended). All of them playing: no new copy,
    // so that no handle of a playing channel is ever overwritten and lost (Circle must reach every copy).
    unsigned slot = kCopies;
    for (unsigned k = 0; k < kCopies; ++k) {
        if (!engine_->ChannelPlaying(copies_[selected_][k])) {
            slot = k;
            break;
        }
    }
    if (slot == kCopies) {
        std::snprintf(lastAction_, sizeof lastAction_, "%u copies of %.63s are playing: Circle stops them", kCopies,
                      info->name);
        queue.Push("SOUNDTEST: %u copies of %s are already playing, none added", kCopies, info->name);
        return;
    }
    if (loop) {
        engine_->LoopSound(sound);
    }
    audio::ChannelId channel = 0;
    if (!info->is3d) {
        channel = engine_->PlaySound(sound);
    } else {
        const core::b3d::Transform &cam = scene.WorldTransform(camera_);
        scene.PositionEntity(fixed_, cam.v.x + cam.m.k.x * kFixedAhead, cam.v.y + cam.m.k.y * kFixedAhead,
                             cam.v.z + cam.m.k.z * kFixedAhead, true);
        channel = sounds_->EmitSound(sound, scene, fixed_);
    }
    copies_[selected_][slot] = channel;
    std::snprintf(lastAction_, sizeof lastAction_, "%s %.63s: channel %d%s (copies playing %u)",
                  loop ? "loop+play" : "play", info->name, channel, channel == 0 ? " (REFUSED)" : "",
                  PlayingCopies(selected_));
    queue.Push("SOUNDTEST: %s %s via %s channel=%d playing=%d copies_playing=%u", loop ? "LoopSound+play" : "play",
               info->name, info->is3d ? "EmitSound" : "PlaySound", channel, engine_->ChannelPlaying(channel) ? 1 : 0,
               PlayingCopies(selected_));
}

unsigned SoundTest::PlayingCopies(int id) const {
    unsigned n = 0;
    for (unsigned k = 0; k < kCopies; ++k) {
        n += engine_->ChannelPlaying(copies_[id][k]) ? 1u : 0u;
    }
    return n;
}

void SoundTest::StopSelected(LogQueue &queue) {
    // Blitz's StopChannel stops one channel; the page started several, so it stops every copy that is still playing.
    unsigned stopped = 0;
    for (unsigned k = 0; k < kCopies; ++k) {
        const audio::ChannelId channel = copies_[selected_][k];
        if (engine_->ChannelPlaying(channel)) {
            engine_->StopChannel(channel);
            stale_ = channel;
            ++stopped;
        }
    }
    const unsigned left = PlayingCopies(selected_);
    std::snprintf(lastAction_, sizeof lastAction_, "StopChannel on %u cop%s (playing now %u)", stopped,
                  stopped == 1 ? "y" : "ies", left);
    queue.Push("SOUNDTEST: StopChannel on %u copies of entry %d, playing_now=%u (same tick)", stopped, selected_, left);
}

void SoundTest::StepCircle(scene::Scene &scene, LogQueue &queue) {
    if (!circling_ || circleSound_ == 0) {
        return;
    }
    angle_ += kTwoPi / (kCircleSeconds * static_cast<float>(kTicksPerSecond));
    if (angle_ > kTwoPi) {
        angle_ -= kTwoPi;
    }
    const float radius = farRing_ ? kFarRadius : kNearRadius;
    const core::b3d::Vec3 &cam = scene.WorldTransform(camera_).v;
    scene.PositionEntity(circler_, cam.x + std::cos(angle_) * radius, cam.y, cam.z + std::sin(angle_) * radius, true);
    // game.bb:5169-5175: If Not ChannelPlaying(SoundChannel) Then SoundChannel = EmitSound(...)
    if (!engine_->ChannelPlaying(circleChannel_)) {
        circleChannel_ = sounds_->EmitSound(circleSound_, scene, circler_);
        ++circleEmits_;
        queue.Push("SOUNDTEST: circle emitter started channel=%d (emit %u, ring %s)", circleChannel_, circleEmits_,
                   farRing_ ? "far" : "near");
    }
}

void SoundTest::ToggleMusic(LogQueue &queue) {
    if (musicSound_ == 0) {
        return;
    }
    if (engine_->ChannelPlaying(musicChannel_)) {
        if (musicMode_ != 2) {
            musicMode_ = 2;
            musicTimer_ = 0; // FloorTimer counts up (game.bb:2937)
            queue.Push("SOUNDTEST: music fade out over %d ticks (game.bb:2937)", kMusicFallTicks);
        }
        return;
    }
    musicChannel_ = engine_->PlaySound(musicSound_);
    engine_->ChannelVolume(musicChannel_, 0.0f); // game.bb:713 ChannelVolume MusicChannel, 0.00
    musicMode_ = 1;
    musicTimer_ = kMusicRiseTicks; // MusicTimer = 100
    queue.Push("SOUNDTEST: music %s channel=%d, fade in over %d ticks (game.bb:1030)",
               engine_->Bank().Info(musicSound_)->name, musicChannel_, kMusicRiseTicks);
}

void SoundTest::StepMusic(LogQueue &queue) {
    if (musicMode_ == 1) {
        if (musicTimer_ > 0) { // game.bb:1030
            musicTimer_ = std::max(musicTimer_ - 1, 0);
            engine_->ChannelVolume(musicChannel_, 1.0f - static_cast<float>(musicTimer_) / 100.0f);
        } else {
            musicMode_ = 0;
        }
    } else if (musicMode_ == 2) {
        ++musicTimer_;
        if (musicTimer_ <= kMusicFallTicks) { // game.bb:2937
            engine_->ChannelVolume(musicChannel_, static_cast<float>(kMusicFallTicks - musicTimer_) / 30.0f);
        }
        if (musicTimer_ == kMusicFallTicks + 1) { // game.bb:2947
            engine_->StopChannel(musicChannel_);
            queue.Push("SOUNDTEST: music stopped, playing=%d", engine_->ChannelPlaying(musicChannel_) ? 1 : 0);
            musicMode_ = 0;
        }
    }
    if (musicMode_ != 0 && !engine_->ChannelPlaying(musicChannel_)) {
        musicMode_ = 0; // the track ended by itself
    }
}

void SoundTest::StaleProbe(LogQueue &queue) {
    const std::uint32_t before = engine_->Stats().staleCalls;
    const bool playing = engine_->ChannelPlaying(stale_);
    engine_->StopChannel(stale_);
    engine_->ChannelVolume(stale_, 1.0f);
    const bool zero = engine_->ChannelPlaying(0);
    engine_->StopChannel(0);
    engine_->ChannelVolume(0, 1.0f);
    const std::uint32_t after = engine_->Stats().staleCalls;
    std::snprintf(lastAction_, sizeof lastAction_, "stale handle %d: ChannelPlaying=%d, handle 0: %d, stale calls +%u",
                  stale_, playing ? 1 : 0, zero ? 1 : 0, after - before);
    queue.Push(
        "SOUNDTEST: stale handle %d ChannelPlaying=%d StopChannel+ChannelVolume harmless; handle 0 ChannelPlaying=%d "
        "(stale calls +%u)",
        stale_, playing ? 1 : 0, zero ? 1 : 0, after - before);
}

void SoundTest::LogSecond(LogQueue &queue) {
    const audio::EngineStats s = engine_->Stats();
    queue.Push("SOUNDTEST: t=%us voices=%u/%u live=%u queue_hw=%u overflows=%u pos_dropped=%u refused=%u noslot=%u "
               "mixer_cb=%u(+%u) max_gap_ms=%u late=%u drains=%u paused=%d",
               ticks_ / kTicksPerSecond, s.activeVoices, s.voices, s.liveChannels, s.queue.highWater, s.queue.overflows,
               s.queue.positionsDropped, s.refused, s.noSlot, s.mixerCallbacks,
               s.mixerCallbacks - lastStats_.mixerCallbacks, s.mixerMaxGapUs / 1000, s.mixerLateGaps, s.drains,
               s.paused ? 1 : 0);
    lastStats_ = s;
}

void SoundTest::SetOpen(bool open, LogQueue &queue) {
    if (open == open_) {
        return;
    }
    open_ = open; // without audio the page still opens, so that the owner sees why there is no sound
    queue.Push("SOUNDTEST: page %s", open_ ? "opened" : "closed");
}

void SoundTest::Tick(TestInput &in, scene::Scene &scene, LogQueue &queue) {
    ++ticks_;
    if (engine_ == nullptr) {
        return;
    }
    if (!pinLogged_) {
        const audio::EngineStats s = engine_->Stats();
        if (s.mixerThread != 0 && s.mixerMask != 0) {
            queue.Push("SOUNDTEST: mixer thread 0x%08x affinity mask 0x%08x pinned_to_core2=%d (S-4)",
                       static_cast<unsigned>(s.mixerThread), static_cast<unsigned>(s.mixerMask), s.mixerPinned ? 1 : 0);
            pinLogged_ = true;
        }
    }

    if (open_) {
        const std::uint32_t p = in.pressed;
        const bool l = in.lHeld, r = in.rHeld;
        if ((p & kButtonUp) != 0) {
            Select(-1);
        }
        if ((p & kButtonDown) != 0 && !r) {
            Select(1);
        }
        if ((p & kButtonLeft) != 0 && !r) {
            Select(-8);
        }
        if ((p & kButtonRight) != 0 && !r) {
            Select(8);
        }
        if ((p & (kButtonLeft | kButtonRight)) != 0 && r) {
            {
                const audio::SoundId sound = static_cast<audio::SoundId>(selected_);
                const float step = (p & kButtonRight) != 0 ? 0.2f : -0.2f;
                const float current = static_cast<float>(engine_->Bank().Info(sound)->defaultVolume255) / 255.0f;
                const float next = std::max(0.0f, std::min(1.0f, current + step));
                engine_->SoundVolume(sound, next);
                // Integers and a bounded name only: every field has a known maximum, so the line always fits
                // lastAction_ (a %f of a double has none, which GCC reports as -Wformat-truncation).
                std::snprintf(lastAction_, sizeof lastAction_, "SoundVolume %.63s %u/255 (next plays only)",
                              engine_->Bank().Info(sound)->name,
                              static_cast<unsigned>(engine_->Bank().Info(sound)->defaultVolume255));
                queue.Push("SOUNDTEST: SoundVolume %s %.2f -> default %u/255", engine_->Bank().Info(sound)->name,
                           static_cast<double>(next), engine_->Bank().Info(sound)->defaultVolume255);
            }
        }
        if ((p & kButtonDown) != 0 && r) {
            gamePaused_ = !gamePaused_;
            engine_->SetGamePaused(gamePaused_);
            std::snprintf(lastAction_, sizeof lastAction_, "SetGamePaused %d", gamePaused_ ? 1 : 0);
            queue.Push("SOUNDTEST: SetGamePaused %d (the call the game's pause screen will use)", gamePaused_ ? 1 : 0);
        }
        if ((p & kButtonCross) != 0) {
            PlaySelected(scene, r, queue);
        }
        if ((p & kButtonCircle) != 0) {
            StopSelected(queue);
        }
        if ((p & kButtonSquare) != 0 && l) {
            ToggleMusic(queue);
        } else if ((p & kButtonSquare) != 0) {
            circling_ = !circling_;
            if (!circling_) {
                engine_->StopChannel(circleChannel_);
            }
            queue.Push("SOUNDTEST: circle emitter %s", circling_ ? "on" : "off");
        }
        if ((p & kButtonTriangle) != 0) {
            farRing_ = !farRing_;
            queue.Push("SOUNDTEST: ring %s (%.0f units)", farRing_ ? "far" : "near",
                       static_cast<double>(farRing_ ? kFarRadius : kNearRadius));
        }
        if ((p & kButtonSelect) != 0) {
            StaleProbe(queue);
        }
        in.pressed &= kButtonStart;
        in.lHeld = in.rHeld = false;
    }

    StepCircle(scene, queue);
    StepMusic(queue);
    if (open_ && ticks_ % kTicksPerSecond == 0) {
        LogSecond(queue);
    }
}

void SoundTest::EndTick(scene::Scene &scene) {
    if (engine_ == nullptr) {
        hud_.open = open_;
        hud_.lines = open_ ? 1 : 0;
        hud_.colour[0] = kRed;
        std::snprintf(hud_.text[0], kSoundHudLineBytes,
                      "AUDIO IS NOT RUNNING: read boot.log (AUDIO: FAIL ...). The debug menu closes it.");
        return;
    }
    sounds_->RenderWorld(scene);
    engine_->EndTick();
    BuildHud(scene);
}

void SoundTest::BuildHud(scene::Scene &scene) {
    hud_.open = open_;
    hud_.lines = 0;
    if (!open_) {
        return;
    }
    auto line = [&](Colour colour, const char *format, auto... args) {
        if (hud_.lines < kSoundHudLines) {
            std::snprintf(hud_.text[hud_.lines], kSoundHudLineBytes, format, args...);
            hud_.colour[hud_.lines] = colour;
            ++hud_.lines;
        }
    };
    auto plain = [&](Colour colour, const char *text) { line(colour, "%s", text); };
    const audio::SoundBank &bank = engine_->Bank();
    const audio::BankStats &bs = bank.Stats();
    line(kYellow, "SOUND TEST (L+R+Square closes)  %u sounds: %u pcm %.1f MiB, %u ogg %.1f MiB, %u streamed %.1f MiB (card), 2d %u 3d %u",
         bs.sounds, bs.pcm, static_cast<double>(bs.pcmBytes) / 1048576.0, bs.ogg, static_cast<double>(bs.oggBytes) / 1048576.0, bs.streams,
         static_cast<double>(bs.streamBytes) / 1048576.0, bs.sounds2d, bs.sounds3d);
    const int count = static_cast<int>(bank.Count());
    int first =
        std::max(1, std::min(selected_ - static_cast<int>(kListRows) / 2, count - static_cast<int>(kListRows) + 1));
    for (int row = 0; row < static_cast<int>(kListRows) && first + row <= count; ++row) {
        const int id = first + row;
        const audio::SoundInfo *info = bank.Info(static_cast<audio::SoundId>(id));
        char length[24];
        if (info->pcm) {
            // seconds with two decimals from integers (a %f of a double has no known maximum width)
            const std::uint32_t whole = info->frames / info->rate;
            const std::uint32_t hundredths =
                static_cast<std::uint32_t>(static_cast<std::uint64_t>(info->frames % info->rate) * 100u / info->rate);
            std::snprintf(length, sizeof length, "%2u.%02us", whole, hundredths);
        } else {
            std::snprintf(length, sizeof length, "%s", info->stream ? "stream" : "   ogg");
        }
        const unsigned copies = PlayingCopies(id);
        const bool playing = copies != 0;
        char tag[32] = "";
        if (playing) {
            std::snprintf(tag, sizeof tag, " PLAYING x%u", copies);
        }
        line(playing ? kGreen : (id == selected_ ? kYellow : kWhite), "%c%3d %-34.34s %s %s %u>%u %uHz %4uKiB%s",
             id == selected_ ? '>' : ' ', id, info->name, info->pcm ? "pcm" : (info->stream ? "str" : "ogg"), length, info->sourceChannels,
             info->playChannels, info->rate, ((info->stream ? info->cardBytes : info->ramBytes) + 1023) / 1024, tag);
    }
    plain(kWhite,
          "Up/Down select  Left/Right page  Cross play (2d PlaySound / 3d EmitSound)  Circle StopChannel (all copies)");
    plain(kWhite, "R+Cross LoopSound+play  Square circle emitter  Triangle ring  L+Square music fade  Select stale");
    plain(kWhite, "R+Left/Right SoundVolume  R+Down SetGamePaused  sticks move and turn the listener  Start profile");
    line(kGreen, "last: %.100s", lastAction_);
    line(kYellow, "circle %s ring %s (%.0f u) angle %.0f emits %u channel %d playing %d", circling_ ? "ON" : "off",
         farRing_ ? "far" : "near", static_cast<double>(farRing_ ? kFarRadius : kNearRadius),
         static_cast<double>(angle_ * 360.0f / kTwoPi), circleEmits_, circleChannel_,
         engine_->ChannelPlaying(circleChannel_) ? 1 : 0);
    line(kYellow, "music %s timer %d channel %d playing %d",
         musicMode_ == 1 ? "rising" : (musicMode_ == 2 ? "falling" : "idle"), musicTimer_, musicChannel_,
         engine_->ChannelPlaying(musicChannel_) ? 1 : 0);
    const audio::EngineStats s = engine_->Stats();
    line(kWhite, "live %u voices %u/%u queue hw %u/%u overflow %u pos_drop %u refused %u noslot %u stale %u",
         s.liveChannels, s.activeVoices, s.voices, s.queue.highWater, audio::CommandQueue::kCapacity, s.queue.overflows,
         s.queue.positionsDropped, s.refused, s.noSlot, s.staleCalls);
    line(kWhite, "audio thread: drains %u commands %u play_failed %u emitters %u untracked %u", s.drains, s.commands,
         s.playFailed, sounds_->Tracked(), sounds_->Untracked());
    line(s.mixerPinned ? kGreen : kRed, "mixer: callbacks %u max gap %u ms late %u thread 0x%x mask 0x%x pinned %d%s",
         s.mixerCallbacks, s.mixerMaxGapUs / 1000, s.mixerLateGaps, static_cast<unsigned>(s.mixerThread),
         static_cast<unsigned>(s.mixerMask), s.mixerPinned ? 1 : 0, s.paused ? "  PAUSED" : "");
    const core::b3d::Transform &cam = scene.WorldTransform(camera_);
    line(kWhite, "listener %.2f %.2f %.2f forward %.2f %.2f %.2f", static_cast<double>(cam.v.x),
         static_cast<double>(cam.v.y), static_cast<double>(cam.v.z), static_cast<double>(cam.m.k.x),
         static_cast<double>(cam.m.k.y), static_cast<double>(cam.m.k.z));
}

void SoundTest::Draw(const render::Font *font, const SoundHud &hud) {
    if (!hud.open || font == nullptr) {
        return;
    }
    draw2d::Reset();
    draw2d::Begin2d();
    draw2d::Fade(0, 0, 0, 0.72f);
    draw2d::SetFont(font);
    const int step = draw2d::FontHeight() + 1;
    int y = 4;
    static const int rgb[4][3] = {{255, 255, 255}, {255, 230, 80}, {130, 255, 130}, {255, 110, 110}};
    for (unsigned i = 0; i < hud.lines; ++i) {
        draw2d::Color(rgb[hud.colour[i]][0], rgb[hud.colour[i]][1], rgb[hud.colour[i]][2]);
        draw2d::Text(8, y, hud.text[i]);
        y += step;
    }
}

} // namespace debug
