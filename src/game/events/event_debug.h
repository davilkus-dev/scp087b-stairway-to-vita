#pragma once

// DEBUG tools of M5 step 5.3 (RUN mode, Select + R + the D-pad): force one of the small floor events on the floor below
// the player, so that the owner can try each one without searching a map for it. Plain C++ over the MapPlan, no scene:
// tests/test_events_53.py compiles it with generation.cpp and checks the table against what CreateMap makes.
//
// What CreateMap does for an event (game.bb:2293-2535 and the room Select at 2561-2611 / 2698-2740): it writes
// FloorActions(f) and FloorTimer(f) of the event's floor f, and the ROOM of the floor ABOVE it (f-1) is picked by
// `Select FloorActions(i+1)`, so the player walks through that room on his way down to the event. The tool does the
// same: the event on f = PlayerFloor + 2, the room of PlayerFloor + 1 (if the original has one for this event), and the
// player is teleported to PlayerFloor + 1 (TeleportToFloor), one flight above the event, where the original has him
// arrive.

#include "game/generation.h"

namespace game {

struct DebugEvent {
    const char *name; // "RUN_2"
    int act;          // ACT_RUN_2
    int timer;        // FloorTimer(f) as CreateMap sets it (RADIO2..4: Rand(150), FLASH: Rand(1,3): 1 here)
    Room room;        // the room of floor f-1, Room::None: the event has none (the floor keeps its own)
};

constexpr int kDebugEventCount = 38;
const DebugEvent &DebugEventAt(int index); // index 0 .. kDebugEventCount - 1, wraps

struct ForcedEvent {
    bool ok = false;
    const char *why = ""; // when !ok
    bool wrongArea = false; // when !ok: the player is in the other area
    int eventFloor = 0;   // f
    int landingFloor = 0; // where the player is put (f - 1; floor 1 for PROCEED)
    bool roomChanged = false;
    Room oldRoom = Room::None, newRoom = Room::None;
};

// Where CreateMap can put an event (game.bb:2293-2535): the parity of its floor and the area. The Cases place things
// with coordinates written for that parity (ACT_BLUR creates the eyekiller at (1.55, FloorY+0.8, -15.45) on both
// branches), so an event on the other parity is built outside its room. Other ranges of CreateMap (e.g. floors 52..90)
// are not enforced: no Case reads the floor number except through its parity and FloorY.
enum class Parity { Any, Even, Odd };
struct EventRule {
    Parity parity;
    bool secondArea; // floors 141..170 (second area) instead of 8..135 (first area)
};
EventRule RuleOf(int act);

// The floors of a forced event for a player on `playerFloor`, without a map: ok unless the player is in the other area
// (PROCEED, the opening radio call, lives on floor 1 and takes any).
ForcedEvent PlaceForcedEvent(int playerFloor, int index);

// Writes the event into `plan` for a player on `playerFloor`: FloorActions / FloorTimer of f, FloorActions / FloorTimer
// of f-1 cleared (that floor's own event would not match the room), the room of f-1. The caller rebuilds the floors
// when `roomChanged` and teleports to `landingFloor`. PROCEED (the opening radio call) lives on floor 1 only.
ForcedEvent ForceEventOnPlan(MapPlan &plan, int playerFloor, int index);

} // namespace game
