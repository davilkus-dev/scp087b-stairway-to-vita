#pragma once

// DEBUG TOOLS of M5 step 5.4 for the owner's test on the console (not part of the game): force one of the set pieces on
// a floor, with the room the original gives it, and jump to the endings. The presets are the events of this step; the
// floor, the room, the timer and the neighbours are what CreateMap would have written (game.bb:2459-2537, 2562-2760).
// They go through the same scene and floor calls as the run's own build, so the event then runs as it would have.

#include "game/game_context.h"

namespace game {

constexpr int kEventPresetCount = 11;

struct EventPreset {
    const char *name; // "ELEVATOR_START" ...
    int action;       // FloorActions(f)
    int timer;        // FloorTimer(f) as CreateMap writes it (NOTHING: 2)
    Room room;        // the room the original builds for the floor ABOVE the event's (game.bb:2562-2760: Select
                      // FloorActions(i+1))
    int fixedFloor;   // the event's own floor in the original (50, 92, 126, 127, 163), or 0: the floor below the player
};

const EventPreset &EventPresetAt(int k);

// Forces preset `k`: FloorActions / FloorTimer of its floor (and of the neighbours the original sets with it), the
// rooms, the event's state back to its start, and teleports the player to the event's floor (TeleportToFloor). Returns
// that floor, or -1 if a room is not in the loaded set. `GAME: debug force ...` is logged.
int DebugForceEvent(GameContext &g, int k);

// The next value of the milestone list of the event that runs on `floor` (or, floor < 0, on the player's floor or the
// first running event of this step) after its current FloorTimer, written into FloorTimer. Returns the new value, or 0
// if nothing was done. Skips the waits of the long events so that the fade, the white-out and the credits can be seen.
int DebugAdvanceEvent(GameContext &g);

} // namespace game
