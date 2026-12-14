#pragma once
// The blur of the pause screen (post-port, owner request 2026-12-12, D-171). PRESENTATION ONLY (D-126): nothing here
// touches a game variable, a random number or the order of a tick. The two things it decides are what the renderer
// is told (`UpdateBlur` power, and how to sample the history), never what the game does.
//
// What the original does (game.bb:887-934, 1285-1302, dreamfilter.bb): every pass of the pause loop calls
// `UpdateBlur(0.97)` and sets `BlurTimer = 250`; after the resume the blur block passes `0.7 + BlurTimer/1000` for 250
// ticks (0.95 falling to 0.7, about 4 s), then 0.4.
//   - While paused: the history is blended over the frozen world at 0.97 and copied back every pass. With an exact
//     1:1 sampling, as the port does in play, that is a fixed point (a still picture blended with itself): nothing
//     builds up. The PC build-up comes from Blitz3D sampling the history with bilinear filtering half a texel off
//     (D3D7 has no half-pixel correction, `camera.cpp` / `gxscene.cpp`), so every pass blurs and shifts the picture a
//     little (D-171 item 2). A full half texel was far too strong on the Vita (owner, 2026-12-14: the whole picture
//     smeared to the right, "much more than a little bit"), so the port samples a FRACTION of that, in the pause only:
//     `Scene::SetBlurTexelOffset(kTexelOffset)`.
//   - The owner's wishes: the build-up must not go on for ever (cap: `kBuildUpPasses` passes, then the picture is
//     held) and the resume must recover almost at once (`kRecoveryTicks`, instead of the 250-tick tail).
//
// `BlurTimer` itself stays exactly as the original sets and counts it: the enemies read it (`game.bb:1975`). Only the
// POWER handed to the renderer in the 250-tick tail is replaced, and only while the tail is still the pause's own: as
// soon as anything else has touched `BlurTimer` (an event, the match, a death) the original's power is used again.
#include <cstdint>

namespace game {

class PauseBlur {
  public:
    static constexpr int kBuildUpPasses = 100;       // 2.0 s of pause passes (50 per second); then the picture is held
    static constexpr int kRecoveryTicks = 9;         // 0.15 s at 60 ticks per second
    // The sub-texel offset of the pause's history sampling, in texels (3/16): after the 100 passes of the cap a sharp edge is
    // about 12 px wide (10-90 %) and has moved about 4 px down and to the right (tests/test_pause_blur.py, 1-D model with the
    // GPU's 8-bit blend). History: 1/2 was a smear (33 px wide, 11 px moved; owner, 2026-12-14); 1/8 (8 px, 2 px) was "much
    // better" but wanted "a bit more noticeable, not much" (owner, 2026-12-14), hence 3/16. Between 1/8 and 1/4 (16 px, 5 px) is
    // the owner's to tune.
    static constexpr float kTexelOffset = 0.1875f;
    static constexpr float kPausePower = 0.97f;      // game.bb:891
    static constexpr float kRestPower = 0.4f;        // game.bb:1300: the blur of normal play
    static constexpr float kPauseBlurTimer = 250.0f; // game.bb:892

    void Reset() { *this = PauseBlur{}; }

    // --- the pause loop (Run::Impl::PauseStep) ---------------------------------------------------------------------
    // One pass of `While IsPaused`. Returns true when this pass is one of the first `kBuildUpPasses` of this pause
    // and must call `UpdateBlur(0.97)`; after that the pass leaves the history alone and the renderer keeps drawing
    // the held picture with the last power.
    bool BuildUpPass() {
        if (!paused_) {
            paused_ = true;
            passes_ = 0;
        }
        if (passes_ < kBuildUpPasses) {
            ++passes_;
            return true;
        }
        return false;
    }
    // The pause loop ends (resume or quit): the tail of `BlurTimer = 250` starts and the recovery with it.
    void EndPause() {
        paused_ = false;
        tailActive_ = true;
        tailTimer_ = kPauseBlurTimer;
        tailTick_ = 0;
    }

    // --- the blur block after the resume (game.bb:1285-1302; Run::Impl::AfterKill) -----------------------------------
    // Called right before the block runs: is the power of this tick still the pause's own tail? True while nothing
    // but the block's own countdown has changed `BlurTimer` since the pause left it, and not in the death blur.
    bool TailThisTick(float blurTimer, int killTimer) {
        if (tailActive_ && (killTimer > 0 || blurTimer != tailTimer_)) {
            tailActive_ = false; // something else owns the blur now (the original's power applies again)
        }
        return tailActive_;
    }
    // The power for the renderer in a tail tick: the ramp from the pause's 0.97 down to the rest blur.
    float TailPower() const { return RampPower(tailTick_ + 1); }
    // Called right after the block ran, with `BlurTimer` as the block left it.
    void BlockDone(bool wasTail, float blurTimer) {
        if (!wasTail) {
            return;
        }
        ++tailTick_;
        tailTimer_ = blurTimer;
        if (blurTimer <= 0.0f) {
            tailActive_ = false; // the original's own tail is over, UpdateBlur(0.4) follows
        }
    }

    // Power of the k-th tick after the resume (k = 1 ..): a straight line from just under 0.97 to 0.4 in
    // `kRecoveryTicks` ticks, 0.4 from then on. After the whole ramp the pause's picture weighs about 1.6 %.
    static float RampPower(int k) {
        if (k >= kRecoveryTicks) {
            return kRestPower;
        }
        return kRestPower + (kPausePower - kRestPower) * static_cast<float>(kRecoveryTicks - k) /
                                static_cast<float>(kRecoveryTicks);
    }

    bool Paused() const { return paused_; }
    int Passes() const { return passes_; }
    bool TailActive() const { return tailActive_; }

  private:
    bool paused_ = false;
    int passes_ = 0;
    bool tailActive_ = false;
    float tailTimer_ = 0.0f; // the value `BlurTimer` has if nothing but the block's countdown touched it
    int tailTick_ = 0;       // blocks run so far in this tail
};

} // namespace game
