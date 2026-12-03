#pragma once

// The three starts of the original's launcher (game.bb:50-51 `area$`, `sector$`; plan 15.2, D-119): the first area's
// upper sector (floor 1, with the intro), the first area's lower sector (after the transition, floor 50), and the
// second area (floor 140). M5 step 5.1.

namespace game {

enum class Section { Upper, Lower, Second };

constexpr int kSectionCount = 3;

// area = "The Second" (game.bb:2544, 717, 761, 816, 5402).
constexpr bool IsSecondArea(Section s) {
    return s == Section::Second;
}
// sector = "Lower" (game.bb:2543, 761, 810, 5410) -- only meaningful with area = "The First"; the second area sets
// FloorTimer(50) = 0 either way and zeroes every floor below 141, so the sector does not matter there.
constexpr bool IsLowerSector(Section s) {
    return s == Section::Lower;
}

constexpr const char *SectionName(Section s) {
    return s == Section::Upper ? "upper" : (s == Section::Lower ? "lower" : "second");
}

} // namespace game
