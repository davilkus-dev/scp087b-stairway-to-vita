#pragma once

// The Host of intro_loop.h over the run (M5 step 5.4): the 2D commands of the original build the frame (`Cls`,
// `DrawImage`) and `Flip` commits it to the run's ScreenState, which the render thread draws (game/run_overlay.cpp);
// the sounds go to the audio hook-up; `Delay` and `Flip` only add to the time the run lets pass before the next call.
// Header only, no GL. Simulation thread.

#include "engine/draw2d/layout.h"
#include "game/game_audio.h"
#include "game/screen_state.h"

namespace game {

class IntroHost {
  public:
    IntroHost(GameAudio &audio, ScreenState &screen, bool &keyLatch)
        : audio_(audio), screen_(screen), keyLatch_(keyLatch) {}

    int delayMs = 0; // the Delays this call asked for
    int flips = 0;   // the Flips (each waits for a vertical blank, PassTiming)

    void Cls() {
        pending_ = ScreenState{};
        pending_.kind = ScreenKind::Black;
    }
    void DrawDone(int, int) { pending_.kind = ScreenKind::Done; }
    void DrawIntroImage(int index, int, int) {
        pending_.kind = ScreenKind::Intro;
        pending_.image = static_cast<std::uint8_t>(index);
    }
    void Flip() {
        ++flips;
        screen_ = pending_;
    }
    void Delay(int ms) { delayMs += ms; }
    // The sizes of the pictures as the packs hold them: scpdone.jpg / scp.jpg 640 x 480 (the shared logo, D-140), the
    // intro pictures 960 x 540 (docs/ASSETS.md)
    int DoneWidth() const { return 640; }
    int DoneHeight() const { return 480; }
    int IntroWidth(int) const { return 960; }
    int IntroHeight(int) const { return 540; }
    int GraphicsWidth() const { return draw2d::kGraphicsWidth; }
    int GraphicsHeight() const { return draw2d::kGraphicsHeight; }
    // KeyHit(57): the presses since the last call (the run latches the enter button's edge)
    bool KeyHit57() {
        const bool hit = keyLatch_;
        keyLatch_ = false;
        return hit;
    }
    audio::ChannelId PlaySound(audio::SoundId sound) { return audio_.PlaySound(sound); }
    bool ChannelPlaying(audio::ChannelId channel) { return audio_.ChannelPlaying(channel); }

  private:
    GameAudio &audio_;
    ScreenState &screen_;
    bool &keyLatch_;
    ScreenState pending_;
};

} // namespace game
