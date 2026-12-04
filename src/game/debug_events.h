#pragma once

// DEBUG TOOLS of M5 step 5.4 for the owner's test on the console (not part of the game): force one of the set pieces on
// a floor, with the room the original gives it, and jump to the endings and through their milestones. The presets are
// the events of this step; the floor, the room, the timer and the neighbours are what CreateMap would have written
// (game.bb:2459-2537, 2562-2760). They go through the same scene and floor calls as the run's own build, so the event
// then runs as it would have.
//
// A preset is only forced where CreateMap could have put it (console findings 2): in its AREA (ILLUSIONS, ILLUSIONS_2
// and ENDING_2 are second-area events; the others belong to the first area), on a floor of its RANGE and parity
// (ELEVATOR and 173_2 on floors 52..90, BIGSTAIRSROOM on an even floor of 52..80, ILLUSIONS on the floors
// even(147..150)+1 and even(155..159)+1: 149, 151, 157, 159, 161, the fixed ones on their own floors), and with the
// section the original would hold there (the transition sets `sector` to Lower). Otherwise it is refused with a line in
// boot.log.

#include "game/event_floors.h"
#include "game/game_context.h"

namespace game {

constexpr int kEventPresetCount = 11;

struct EventPreset {
    const char *name; // "ELEVATOR_START" ...
    int action;       // FloorActions(f)
    int timer;        // FloorTimer(f) as CreateMap writes it (NOTHING: 2)
    Room room;        // the room the original builds for the floor ABOVE the event's (game.bb:2562-2760: Select
                      // FloorActions(i+1))
    int fixedFloor;   // the event's own floor in the original (50, 92, 126, 127, 163), or 0: a floor of its range
    bool secondArea;  // a second-area event (CreateMap 2510-2541)
};

const EventPreset &EventPresetAt(int k);

// Forces preset `k`: FloorActions / FloorTimer of its floor (and of the neighbours the original sets with it), the
// rooms, the event's state back to its start, and teleports the player to the event's floor (TeleportToFloor). Returns
// that floor, or -1 if it was refused (`GAME: debug force NAME refused: why` is logged) or a room is not in the loaded
// set. `GAME: debug force ...` is logged.
int DebugForceEvent(GameContext &g, int k);

// The run's progress through a milestone chain: a milestone may need steps before it (the monsters must exist, the
// escape must have run), each waits for what the event does in the tick in between.
struct AdvanceState {
    bool active = false;
    int floor = 0;
    int action = 0;
    int goal = 0;   // index into the event's milestone list
    int waited = 0; // ticks spent waiting for a step
};

// Selects the next milestone of the event that runs (the player's floor first, then the lowest floor with a running
// timer) after its current FloorTimer and starts it; `noKill` is set for the milestones that land in the middle of a
// chase (the player cannot be killed until the event's last step: the owner looks at the white-out and the credits, the
// chase itself is what the normal run tests). Returns the milestone's FloorTimer, or 0 if nothing was done.
int DebugAdvanceEvent(GameContext &g, AdvanceState &st, bool &noKill);

// Once per tick after UpdateFloors: carries a started milestone chain on. Clears `noKill` when the event is over.
void DebugAdvanceTick(GameContext &g, AdvanceState &st, bool &noKill);

} // namespace game
