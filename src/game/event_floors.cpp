#include "game/event_floors.h"

#include "core/blitz_math.h"
#include "game/act.h"
#include "game/generation.h"

namespace game {
namespace {

// The floors CreateMap gives each event (game.bb:2293-2535). The fixed events are on their own floor.
bool InRange(int f, int lo, int hi) {
    return f >= lo && f <= hi;
}

bool IllusionFloor(int f) { // 2512-2528: even(Rand(147,150)) + 1 and even(Rand(155,159)) + 1
    for (int r = 147; r <= 150; ++r) {
        if (core::blitz::Even(r) + 1 == f) {
            return true;
        }
    }
    for (int r = 155; r <= 159; ++r) {
        if (core::blitz::Even(r) + 1 == f) {
            return true;
        }
    }
    return false;
}

} // namespace

bool EventFloorLegal(int action, int f) {
    switch (action) {
    case ACT_ELEVATOR_START:
        return f == 92; // 2487
    case ACT_ELEVATOR_END:
        return f == 126; // 2490
    case ACT_TRANSITION:
        return f == 50; // 2484
    case ACT_ENDING:
        return f == 127; // 2494
    case ACT_ENDING_2:
        return f == 163; // 2530: even(162) + 1
    case ACT_ELEVATOR:   // 2464: Rand(52,90)
    case ACT_173_2:      // 2469: Rand(52,90)
        return InRange(f, 52, 90);
    case ACT_BIGSTAIRSROOM: // 2506: an even floor of Rand(52,80)
        return InRange(f, 52, 80) && f % 2 == 0;
    case ACT_ILLUSIONS:
    case ACT_ILLUSIONS_2:
        return IllusionFloor(f);
    case ACT_NOTHING:
        return f == 128 || f == 129 || f == 164 || f == 165; // 2495-2499, 2531-2535
    default:
        return false;
    }
}

int NextLegalEventFloor(int action, int from) {
    for (int f = from < 1 ? 1 : from; f <= kFloorAmount - 3; ++f) {
        if (EventFloorLegal(action, f)) {
            return f;
        }
    }
    return -1;
}

} // namespace game
