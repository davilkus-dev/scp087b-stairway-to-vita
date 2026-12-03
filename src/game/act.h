#pragma once

// The event ids of game.bb:507-514 (Const ACT_*). FloorActions(floor) holds one of these, FloorTimer(floor) its state
// (0 = inactive). M5 step 5.1. Plain C++, no dependencies. Ids 5, 10 and 14 are not defined; ACT_KALLE is unused.

namespace game {

enum Act : int {
    ACT_NONE = 0, // FloorActions(i) = 0: nothing assigned
    ACT_STEPS = 1,
    ACT_LIGHTS = 2,
    ACT_FLASH = 3,
    ACT_WALK = 4,  // multiplayer spook, never assigned in solo
    ACT_KALLE = 6, // unused
    ACT_BREATH = 7,
    ACT_PROCEED = 8,
    ACT_TRAP = 9,
    ACT_173 = 11,
    ACT_CELL = 12,
    ACT_LOCK = 13,
    ACT_RADIO2 = 15,
    ACT_RADIO3 = 16,
    ACT_RADIO4 = 17,
    ACT_TRICK1 = 18,
    ACT_TRICK2 = 19,
    ACT_ROAR = 20,
    ACT_DARKNESS = 21, // multiplayer spook, never assigned in solo
    ACT_WAIT = 22,
    ACT_BEHIND = 23,
    ACT_CHARGE173 = 24,
    ACT_ENDING = 25,
    ACT_LIGHT = 26,
    ACT_ELEVATOR = 27,
    ACT_BLUR = 28,
    ACT_BROKENROOM = 29,
    ACT_173_2 = 30,
    ACT_BIGSTAIRSROOM = 31,
    ACT_MAZE = 32,
    ACT_NOTHING = 33,
    ACT_RUN = 34,
    ACT_RUN_2 = 35,
    ACT_RUN_3 = 36,
    ACT_RUN_4 = 37,
    ACT_ILLUSIONS = 38,
    ACT_ILLUSIONS_2 = 39,
    ACT_HALLWAYTRAP = 40,
    ACT_TRICK3 = 41,
    ACT_ENDING_2 = 42,
    ACT_TRANSITION = 43,
    ACT_ATTENTION = 44,
    ACT_ELEVATOR_START = 45,
    ACT_ELEVATOR_END = 46,
    ACT_FLASH_2 = 47, // multiplayer spook, never assigned in solo
    ACT_CELL_2 = 48,
    ACT_CORNER_TRAP = 49,
    ACT_MENTAL_TRAP = 50,
    ACT_TURNAROUND = 51,
    ACT_UNKNOWN = 52,
    ACT_SPIDER = 53,
    ACT_SUDDEN_ATTACK = 54,
    ACT_GORIGHT = 55,
    ACT_RANDOM_SOUND = 56,
    kActCount = 57, // ids 0..56
};

// The name of an event for the debug HUD ("ELEVATOR_START"); "?" for an id that does not exist.
const char *ActName(int act);

} // namespace game
