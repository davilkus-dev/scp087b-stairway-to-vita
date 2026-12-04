#pragma once

// Where CreateMap can put the events of M5 step 5.4 (game.bb:2293-2535): the floor ranges and parities, for the debug
// force of game/debug_events.h. Plain C++, no scene. tests/test_events_54.py compares it with CreateMap over many
// seeds.

namespace game {

// Can CreateMap put `action` on floor `f`? (the area is a matter of the section, checked apart)
bool EventFloorLegal(int action, int f);
// The first floor at or below `from` that CreateMap could give `action`, or -1.
int NextLegalEventFloor(int action, int from);

} // namespace game
