#include "game/events/event_debug.h"

#include "game/act.h"

namespace game {
namespace {

// The 38 events of step 5.3 in the order of the owner's list. Rooms: generation.cpp (game.bb:2561-2611, 2698-2740),
// which tests/test_events_53.py checks against what CreateMap makes; the timers likewise.
constexpr DebugEvent kEvents[kDebugEventCount] = {
    {"PROCEED", ACT_PROCEED, 1, Room::None},
    {"RADIO2", ACT_RADIO2, 1, Room::None},
    {"RADIO3", ACT_RADIO3, 1, Room::None},
    {"RADIO4", ACT_RADIO4, 1, Room::None},
    {"SPIDER", ACT_SPIDER, 1, Room::None},
    {"RANDOM_SOUND", ACT_RANDOM_SOUND, 1, Room::None},
    {"FLASH", ACT_FLASH, 1, Room::None},
    {"TURNAROUND", ACT_TURNAROUND, 1, Room::None},
    {"UNKNOWN", ACT_UNKNOWN, 1, Room::Map23},
    {"LIGHTS", ACT_LIGHTS, 1, Room::Map},
    {"LIGHT", ACT_LIGHT, 1, Room::Map2}, // Map2, Map4 or Map13 (two Rand(0,2) draws): the first
    {"STEPS", ACT_STEPS, 1, Room::None},
    {"BREATH", ACT_BREATH, 1, Room::None},
    {"RUN", ACT_RUN, 1, Room::Map},
    {"RUN_2", ACT_RUN_2, 1, Room::Map26},
    {"RUN_3", ACT_RUN_3, 1, Room::Map26},
    {"RUN_4", ACT_RUN_4, 1, Room::Map},
    {"173", ACT_173, 1, Room::Map2},
    {"GORIGHT", ACT_GORIGHT, 1, Room::Map4},
    {"CELL", ACT_CELL, 1, Room::Map1},
    {"CELL_2", ACT_CELL_2, 1, Room::Map14},
    {"LOCK", ACT_LOCK, 1, Room::Map},
    {"TRICK1", ACT_TRICK1, 1, Room::Map5},
    {"TRICK2", ACT_TRICK2, 1, Room::Map4},
    {"TRICK3", ACT_TRICK3, 1, Room::Map2A2}, // second area (floors 140 and below it): start that section
    {"TRAP", ACT_TRAP, 1, Room::Map},        // CreateMap never assigns it in the solo game
    {"ROAR", ACT_ROAR, 1, Room::None},
    {"WAIT", ACT_WAIT, 1, Room::Map11},
    {"BEHIND", ACT_BEHIND, 1, Room::Map13},
    {"CHARGE173", ACT_CHARGE173, 1, Room::Map},
    {"CORNER_TRAP", ACT_CORNER_TRAP, 1, Room::Map2},
    {"BLUR", ACT_BLUR, 1, Room::Map17},
    {"BROKENROOM", ACT_BROKENROOM, 1, Room::Map20},
    {"MAZE", ACT_MAZE, 1, Room::MapMaze},
    {"HALLWAYTRAP", ACT_HALLWAYTRAP, 1, Room::MapA2}, // second area
    {"ATTENTION", ACT_ATTENTION, 1, Room::Map12},
    {"MENTAL_TRAP", ACT_MENTAL_TRAP, 1, Room::Map28},
    {"SUDDEN_ATTACK", ACT_SUDDEN_ATTACK, 1, Room::Map3},
};

} // namespace

EventRule RuleOf(int act) {
    switch (act) {
    case ACT_SPIDER:     // 2395: Rand(52/2,90/2)*2
    case ACT_UNKNOWN:    // 2441
    case ACT_BROKENROOM: // 2448
    case ACT_GORIGHT:    // 2455
    case ACT_BLUR:       // 2475: `temp Mod 2 = 1` repeats
        return {Parity::Even, false};
    case ACT_HALLWAYTRAP: // 2513: even(Rand(142,146))
        return {Parity::Even, true};
    case ACT_TRICK3: // 2521: even(Rand(151,154))+1
        return {Parity::Odd, true};
    default:
        return {Parity::Any, false};
    }
}

const DebugEvent &DebugEventAt(int index) {
    const int n = ((index % kDebugEventCount) + kDebugEventCount) % kDebugEventCount;
    return kEvents[n];
}

ForcedEvent PlaceForcedEvent(int playerFloor, int index) {
    ForcedEvent out;
    const DebugEvent &ev = DebugEventAt(index);
    const EventRule rule = RuleOf(ev.act);
    // The nearest floor below the player that CreateMap could give this event: PlayerFloor + 2 or + 3 for the parity.
    int f = playerFloor + 2;
    if ((rule.parity == Parity::Even && f % 2 != 0) || (rule.parity == Parity::Odd && f % 2 == 0)) {
        ++f;
    }
    int landing = f - 1;
    if (ev.act == ACT_PROCEED) {
        f = 1; // `FloorTimer(1)` of the opening: it counts down while the player is on floor 1
        landing = 1;
    }
    out.eventFloor = f;
    out.landingFloor = landing;
    const bool playerInSecond = playerFloor >= 139;
    if (ev.act != ACT_PROCEED && rule.secondArea != playerInSecond) {
        out.wrongArea = true;
        out.why = rule.secondArea ? "is a second-area event: start that section first (debug menu, RUN page: Start "
                                    "section, then Restart the run now)"
                                  : "is a first-area event: it is not forced in the second area";
        return out;
    }
    out.ok = true;
    return out;
}

ForcedEvent ForceEventOnPlan(MapPlan &plan, int playerFloor, int index) {
    ForcedEvent out = PlaceForcedEvent(playerFloor, index);
    if (!out.ok) {
        return out;
    }
    const DebugEvent &ev = DebugEventAt(index);
    const int f = out.eventFloor, landing = out.landingFloor;
    if (f < 1 || f > kFloorAmount || landing < 0 || plan.floors[landing].room == Room::None ||
        plan.floors[f].room == Room::None) {
        out.ok = false;
        out.why = "has no floor of the right parity below the player";
        return out;
    }
    if (ev.act != ACT_PROCEED) {
        plan.floorActions[landing] = 0; // that floor's own event would not match the room made for this one
        plan.floorTimer[landing] = 0;
    }
    plan.floorActions[f] = ev.act;
    plan.floorTimer[f] = ev.timer;
    out.oldRoom = plan.floors[landing].room;
    out.newRoom = out.oldRoom;
    if (ev.room != Room::None && ev.act != ACT_PROCEED && plan.floors[landing].room != ev.room) {
        plan.floors[landing].room = ev.room;
        out.newRoom = ev.room;
        out.roomChanged = true;
    }
    return out;
}

} // namespace game
