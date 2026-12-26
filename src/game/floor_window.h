#pragma once

// The active floor window of plan section 9 (M3 step 3.4, D-136): the floors the player's floor keeps "alive" (in the
// render list now, in the collision broad phase from M4). Plain C++, no allocation.
//
//   wanted range  = [player - kFloorsAbove, player + kFloorsBelow]   (floor numbers grow downwards: floor n is at y =
//   -2n) a floor that enters the wanted range is activated at once; a floor is deactivated only when it is more than
//   kHysteresis floors outside it.
// So the window is [lo, hi] and each end moves like this:
//   lo > wanted lo      -> lo = wanted lo          (extend immediately)
//   lo < wanted lo - 1  -> lo = wanted lo - 1      (shrink, keeping one floor of slack)
//   (and the same for hi).
// Standing on a landing, the player's floor flips between two numbers without any floor changing state. A teleport
// (TeleportToFloor, game.bb:5537) moves both ends in the one update, because an end outside the wanted range simply
// jumps to it. The first update centres the window with no slack.

namespace game {

constexpr int kFloorsAbove = 3; // plan 9: player floor - 3
constexpr int kFloorsBelow = 6; //          player floor + 6 (more below: the player mostly descends)
constexpr int kFloorHysteresis = 1;

class FloorWindow {
  public:
    void Update(int playerFloor, int above = kFloorsAbove, int below = kFloorsBelow) {
        const int wantLo = playerFloor - above, wantHi = playerFloor + below;
        if (!valid_) {
            lo_ = wantLo;
            hi_ = wantHi;
            valid_ = true;
            return;
        }
        if (lo_ > wantLo) {
            lo_ = wantLo;
        } else if (lo_ < wantLo - kFloorHysteresis) {
            lo_ = wantLo - kFloorHysteresis;
        }
        if (hi_ < wantHi) {
            hi_ = wantHi;
        } else if (hi_ > wantHi + kFloorHysteresis) {
            hi_ = wantHi + kFloorHysteresis;
        }
    }
    bool Valid() const { return valid_; }
    void Restore(int lo, int hi) { // D-197 (the saved run): what Lo() and Hi() gave
        lo_ = lo;
        hi_ = hi;
        valid_ = true;
    }
    int Lo() const { return lo_; }
    int Hi() const { return hi_; }
    bool Contains(int floornum) const { return valid_ && floornum >= lo_ && floornum <= hi_; }

  private:
    bool valid_ = false;
    int lo_ = 0, hi_ = 0;
};

} // namespace game
