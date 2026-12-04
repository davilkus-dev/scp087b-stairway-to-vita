#pragma once

// The clock of a blocking loop of the original (M5 step 5.4, docs/ARCHITECTURE.md "Sequences"): the original renders
// and `Delay`s inside one iteration; here a pass of the loop runs when its time has come and the run's tick goes on
// counting.
//
// Units of 1/3 ms: a 60 Hz tick is 50 units and a `Delay n` costs 3 * n, so both are whole numbers. A `Flip` costs 50
// units too: it waits for the next vertical blank of a 60 Hz display (16.7 ms) before the loop's own Delay starts
// (Blitz's `Flip` waits for it by default). The first pass is due at once; after a pass the clock owes its cost, and
// the next pass is due when the owed time has gone by. Passes are the original's statements; only the wait between them
// is the clock's. Plain C++, no dependencies.

namespace game {

struct PassCost {
    int delayMs = 0; // the Delays the pass called
    int flips = 0;   // the Flips it called
    bool over = false;
};

class SequenceClock {
  public:
    static constexpr int kTickUnits = 50;
    static constexpr int kUnitsPerMs = 3;
    static constexpr int kMaxPassesPerTick = 8; // a guard; a pass is never due more than twice in a tick at 16 ms

    void Start() {
        wait_ = 0;
        over_ = false;
        passes_ = 0;
    }
    int Passes() const { return passes_; }

    // One tick passes: runs the passes that are due (`pass()` runs one and returns its PassCost). True once the last
    // pass has run and its time has gone by: the code after the loop may run in this tick.
    template <class F> bool Tick(F pass) {
        wait_ -= kTickUnits;
        for (int guard = 0; !over_ && wait_ <= 0 && guard < kMaxPassesPerTick; ++guard) {
            const PassCost cost = pass();
            ++passes_;
            wait_ += kUnitsPerMs * cost.delayMs + kTickUnits * cost.flips;
            over_ = cost.over;
        }
        return over_ && wait_ <= 0;
    }

  private:
    int wait_ = 0;
    bool over_ = false;
    int passes_ = 0;
};

} // namespace game
