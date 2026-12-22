#pragma once

// The music of the ending-2 credits by tick (post-port C10). DEVIATION(D-178), changes D-159: the port plays the menu's
// track under the original's credits (game.bb:4294-4357, which keep their own sounds, `SFX\Music\Ending.ogg` among them,
// unchanged). Presentation only: nothing here is read by the game's logic.
//
//   silence until kStartTick; a fade-in up to the level under the radio speech (kFadeInTicks); that level until the speech
//   ends; a rise (linear in dB) to full level at kCardTick, the "Created by" card, where the track's first sung words land;
//   full level from then on, and in the main menu, which takes the same voice over.
//
// TICKS are 1/60 s since the first pass of the credits loop (FloorTimer 5500). FloorTimer is NOT a tick count: a pass
// that calls Flip takes two ticks on this port's clock (game/sequence_clock.h), so FloorTimer 5720 is at tick 336 and 8400
// at tick 2913 (tests/test_credits_music.py runs the real pass on the real clock and checks both).
// Plain C++, no dependencies.

#include <cmath>

namespace game::credits_music {

constexpr int kTicksPerSecond = 60;
constexpr int kRadioTick = 336; // PlaySound(RadioEndingSFX), FloorTimer 5720 (game.bb:4298)
constexpr int kCardTick = 2913; // FloorTimer 8400, the "Created by" card (game.bb:4328)

// assets/music/menu_endless_staircase.ogg: where the first sung words start (measured, D-178; the owner confirms by ear)
constexpr float kFirstWordsSeconds = 41.2f;
constexpr int kStartTick = kCardTick - static_cast<int>(kFirstWordsSeconds * kTicksPerSecond + 0.5f);
constexpr int kFadeInTicks = 4 * kTicksPerSecond;

// --- THE VOLUME. The owner's "louder / quieter" is this one number: how far under the radio speech the music sits
// (more dB = quieter).
constexpr float kUnderSpeechDb = 20.0f;
// measured, EBU R128 integrated loudness, both played at volume 1 with both pans at 1, as the engine plays a 2D sound and
// the music (the Music and Effects volumes of the settings then scale each)
constexpr float kSpeechLufsEn = -13.2f; // SFX/Radio/radioEnding.ogg
constexpr float kSpeechLufsRu = -18.7f; // its Russian overlay
constexpr float kSongLufs = -13.9f;     // the track from 0 to 36.7 s, the part that plays under the speech
// the speech as heard (the Russian file ends in 1.5 s of silence)
constexpr float kSpeechSecondsEn = 38.47f;
constexpr float kSpeechSecondsRu = 36.8f;

struct Cue {
    bool play = false;  // the track should be playing
    float level = 0.0f; // 0..1, on top of the Music volume
};

enum class Mark { None, Start, Ducked, Rise, Normal };

// the tick the speech ends and the rise begins
constexpr int RiseTick(bool russian) {
    return kRadioTick + static_cast<int>((russian ? kSpeechSecondsRu : kSpeechSecondsEn) * kTicksPerSecond + 0.5f);
}
// the gain under the speech, in dB (negative) and as a factor
constexpr float DuckDb(bool russian) {
    return (russian ? kSpeechLufsRu : kSpeechLufsEn) - kUnderSpeechDb - kSongLufs;
}
inline float DuckGain(bool russian) {
    return std::pow(10.0f, DuckDb(russian) / 20.0f);
}

inline Cue CueAt(int tick, bool russian) {
    Cue cue;
    if (tick < kStartTick) {
        return cue;
    }
    cue.play = true;
    const int rise = RiseTick(russian);
    if (tick < rise) {
        const float in = static_cast<float>(tick - kStartTick) / kFadeInTicks;
        cue.level = DuckGain(russian) * (in < 1.0f ? in : 1.0f);
    } else if (tick < kCardTick) {
        const float left = static_cast<float>(kCardTick - tick) / static_cast<float>(kCardTick - rise);
        cue.level = std::pow(10.0f, DuckDb(russian) * left / 20.0f);
    } else {
        cue.level = 1.0f;
    }
    return cue;
}

constexpr Mark MarkAt(int tick, bool russian) {
    return tick == kStartTick                  ? Mark::Start
           : tick == kStartTick + kFadeInTicks ? Mark::Ducked
           : tick == RiseTick(russian)         ? Mark::Rise
           : tick == kCardTick                 ? Mark::Normal
                                               : Mark::None;
}

static_assert(kStartTick > 0 && kStartTick + kFadeInTicks < kRadioTick + 30 * kTicksPerSecond, "the fade-in ends under the speech");
static_assert(RiseTick(false) < kCardTick && RiseTick(true) < kCardTick, "the speech ends before the card");

} // namespace game::credits_music
