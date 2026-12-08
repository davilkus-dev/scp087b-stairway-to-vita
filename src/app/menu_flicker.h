#pragma once

// The main menu background's flashlight flicker (M7, D-159). Plain C++ (no GL, no platform): the render thread asks it, once per
// drawn frame, how bright the background picture is at that moment, and multiplies the picture by the answer (the 2D program's
// tint; the menu text is drawn afterwards with its own colours, so it never flickers).
//
// The look (the owner's brief, 2026-12-08: "slight, random, alive; never fully dark"): the light is steady most of the time; every
// 1.2 to 5 seconds one of three things happens, chosen at random:
//   * a quick dip (65 %): 50-110 ms at 78-90 % brightness;
//   * a double dip (25 %): two such dips 70 ms apart;
//   * a longer dim (10 %): 350-900 ms at 72-82 %, faded in over 80 ms and out over 150 ms, with a small 30 ms jitter (+-3 %).
// The brightness never goes below kMinimum (0.70). Time-based (microseconds), so it looks the same at 60 and at 30 frames per second
// (Battery saver); a gap of more than a second (the app was paused) restarts the schedule instead of replaying it. The random numbers
// are a 32-bit xorshift: no allocation, no shared state, nothing to do with the game's Rand (D-126 does not apply to the menus' look).

#include <cstdint>

namespace app {

class MenuFlicker {
  public:
    static constexpr float kMinimum = 0.70f;

    explicit MenuFlicker(std::uint32_t seed = 0x087B087Bu) : rng_(seed != 0 ? seed : 1u) {}

    // Brightness of the background at `nowMicros` (a monotonic clock), in [kMinimum, 1].
    float Sample(std::uint64_t nowMicros);

  private:
    enum class Kind : std::uint8_t { None, Dip, DoubleDip, Dim };

    std::uint32_t Next();
    float Uniform(float lo, float hi); // [lo, hi)
    void Schedule(std::uint64_t from);
    void Begin(std::uint64_t at);

    std::uint32_t rng_;
    bool started_ = false;
    std::uint64_t last_ = 0;      // the previous Sample's time
    std::uint64_t next_ = 0;      // when the next event starts
    std::uint64_t eventStart_ = 0;
    std::uint64_t eventLength_ = 0; // microseconds
    Kind kind_ = Kind::None;
    float depth_ = 0.0f;          // brightness lost at the event's deepest point
    std::uint64_t jitterSlot_ = ~0ull;
    float jitter_ = 0.0f;
};

} // namespace app
