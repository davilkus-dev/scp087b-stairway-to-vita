#pragma once
// The three example brightnesses of the display-gamma calibration screen (post-port batch 2, D-170) and the black cover that
// makes them. Plain C++17: tests/test_calibration.py compiles it for the host and checks the equation below for every gamma
// of the slider and every grey value.
//
// The picture is drawn at FULL brightness through the post_final program, so it holds v ^ (1 / g) (v in 0..1, g the display
// gamma). The wanted brightness t of the example is (t * v) ^ (1 / g) = t ^ (1 / g) * v ^ (1 / g): the picture times a constant,
// which a black cover of alpha 1 - t ^ (1 / g) leaves exactly. So the stored picture never has to hold the near-black values
// that the player is asked to judge (DXT1 would band them), and the levels are right at every gamma.

#include <cmath>

namespace app {

// The brightness of the three pictures as a fraction of the full Smiler, left to right. At gamma 1.00 the brightest pixels of the
// left picture are 15 of 255, of the middle 31, of the right 61. The left one is "barely visible" on a screen that shows the first
// shades of grey; the slider moves it from invisible (0.80: 7) to plainly visible (1.60: 44). ESTIMATED by calculation, not judged
// on a Vita: these are the numbers the owner tunes.
constexpr float kCalibrationLevels[3] = {0.06f, 0.12f, 0.24f};

// Alpha 0..255 of the black cover over example picture `level`, for the display gamma `gammaX100` / 100.
inline int CalibrationCoverAlpha(float level, int gammaX100) {
    const float inverse = 100.0f / static_cast<float>(gammaX100 < 1 ? 1 : gammaX100);
    const int alpha = static_cast<int>(std::lround(255.0f * (1.0f - std::pow(level, inverse))));
    return alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha);
}

} // namespace app
