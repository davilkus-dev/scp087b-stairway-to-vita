#pragma once

// What the renderer remembers of the feedback blur between frames (dreamfilter.bb, D-137), and the one rule of when
// the history picture may be drawn. Plain C++ (no GL), so that tests/test_blur_history.py runs it on the host.
//
// The history is the renderer's own target and lives as long as the app. The original's lives as long as the program,
// which is ONE run: quitting a game ends it, and the next launch starts with a black image (CreateBlurImage,
// game.bb:481). The port starts many runs in one launch, so a new run has to drop the picture of the last one
// (Scene::DropBlurHistory, Snapshot::blurDrops). Without that the first frames of a run showed the last run's picture
// over the black start, with the strength of its last frame (0.97 after a quit from the pause screen): a bright flash
// before the light comes up (D-186, OPEN_ITEMS A18).

#include <cstdint>

namespace scene {

class BlurHistory {
  public:
    // Once per drawn frame, BEFORE the history is drawn. True if the snapshot asks for the history to be dropped and
    // this is the first frame that sees it: nothing of the old picture is drawn until the next copy has replaced it.
    bool TakeDrop(std::uint32_t drops) {
        if (drops == seenDrops_) {
            return false;
        }
        seenDrops_ = drops;
        power_ = 0.0f;
        return true;
    }
    // The power to draw the history with: that of the last UpdateBlur the history was copied for (0 after a drop).
    // 1 at the start of the app: an entity's alpha starts at 1.
    float Power() const { return power_; }
    // After the draw: true if UpdateBlur was called since the last drawn frame, so the frame must now be copied into
    // the history; `nextPower` is then taken for the following frames.
    bool TakeUpdate(std::uint32_t updates, float nextPower) {
        if (updates == seenUpdates_) {
            return false;
        }
        seenUpdates_ = updates;
        power_ = nextPower;
        ++copies_;
        return true;
    }
    std::uint32_t Copies() const { return copies_; } // since the app started; 0: the history is still black

  private:
    float power_ = 1.0f;
    std::uint32_t seenUpdates_ = 0;
    std::uint32_t seenDrops_ = 0;
    std::uint32_t copies_ = 0;
};

} // namespace scene
