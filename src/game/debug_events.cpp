#include "game/debug_events.h"

#include "game/act.h"
#include "game/events/event_state.h"
#include "game/resources.h"
#include "game/teleport.h"

namespace game {
namespace {

// game.bb:2459-2537 (the actions, the timers) and 2562-2760 (the rooms). The room is the one the original builds at the
// floor ABOVE the event's: `Select FloorActions(i+1)` builds floor i.
const EventPreset kPresets[kEventPresetCount] = {
    {"ELEVATOR_START", ACT_ELEVATOR_START, 1, Room::MapElevator, 92},    // 2487, 2620
    {"ELEVATOR", ACT_ELEVATOR, 1, Room::Elevator, 0},                    // 2464, 2594
    {"ELEVATOR_END", ACT_ELEVATOR_END, 1, Room::MapElevatorEnd, 126},    // 2490, 2622
    {"173_2", ACT_173_2, 1, Room::Map22, 0},                             // 2469, 2576, 2602
    {"BIGSTAIRSROOM", ACT_BIGSTAIRSROOM, 1, Room::Map16, 0},             // 2506, 2600
    {"TRANSITION", ACT_TRANSITION, 1, Room::MapTransition, 50},          // 2484, 2614
    {"ILLUSIONS", ACT_ILLUSIONS, 1, Room::Map3A2, 0},                    // 2518, 2705
    {"ILLUSIONS_2", ACT_ILLUSIONS_2, 1, Room::Map4A2, 0},                // 2526, 2707
    {"ENDING (first area)", ACT_ENDING, 1, Room::MapEnding, 127},        // 2494, 2608
    {"ENDING_2 (second area)", ACT_ENDING_2, 1, Room::MapEndingA2, 163}, // 2530, 2713
    {"NOTHING", ACT_NOTHING, 2, Room::MapNothing, 0},                    // 2496, 2610
};

// Replaces the room of floor `index` (the mesh and its sign) with `room`, as CreateFloor would have built it.
bool ReplaceRoom(GameContext &g, int index, Room room) {
    FloorRoom fr;
    if (!LookupFloorRoom(g.res, room, fr)) {
        return false;
    }
    const scene::EntityId old = g.floors.EntityOf(index);
    if (old != scene::kNoEntity) {
        g.world.SetPickWhenHidden(old, false);
        g.audio.EntityFreed(g.scene, old);
        const scene::EntityId sign = g.floors.SignOf(index);
        if (sign != scene::kNoEntity) {
            g.audio.EntityFreed(g.scene, sign);
        }
        g.floors.RemoveFloor(g.scene, index);
    }
    const FloorPlan &fp = g.s.plan.floors[index];
    if (!g.floors.AddFloor(g.scene, fr, index, fp.hasSign ? fp.sign : nullptr)) {
        return false;
    }
    g.world.SetPickWhenHidden(g.floors.EntityOf(index), true); // picks see the floors the window hides (D-139 item 6)
    g.s.plan.floors[index].room = room;
    return true;
}

void SetEvent(GameState &s, int floor, int action, int timer) {
    s.FloorActions(floor) = action;
    s.FloorTimer(floor) = timer;
}

// The milestone lists: the FloorTimer values a tester wants to be at, after the event has set itself up (the init of
// each event runs at its first FloorTimer values: ENDING at 2, ENDING_2 at 1, ELEVATOR_START at 1 and 2).
struct Milestones {
    int action;
    int minTimer; // the init has run once FloorTimer is at least this
    int count;
    int values[12];
};
const Milestones kMilestones[] = {
    {ACT_ELEVATOR_START, 3, 2, {1899, 1999}},       // the arrival of the elevator, the end
    {ACT_ELEVATOR, 3, 5, {79, 199, 299, 399, 469}}, // the dark, the monster, still, the light, the end
    {ACT_173_2, 3, 2, {61, 199}},                   // the button has moved, the door is open
    {ACT_BIGSTAIRSROOM, 3, 2, {59, 499}},           // the button has moved, the monster is removed
    {ACT_TRANSITION, 2, 2, {299, 459}},             // the monster stops shaking the screen, the button is pressed
    {ACT_ENDING,
     2,
     8,
     {260, 300, 500, 600, 3499, 3799, 4979, 5019}},    // monsters, buttons, white fog, white-out, the second area
    {ACT_ENDING_2, 3, 5, {99, 299, 2019, 2919, 5499}}, // chase, the walk, the credits
};

} // namespace

const EventPreset &EventPresetAt(int k) {
    return kPresets[(k % kEventPresetCount + kEventPresetCount) % kEventPresetCount];
}

int DebugForceEvent(GameContext &g, int k) {
    const EventPreset &p = EventPresetAt(k);
    GameState &s = g.s;
    int f = p.fixedFloor != 0 ? p.fixedFloor : s.PlayerFloor + 1;
    if (f < 2) {
        f = 2;
    }
    if (f + 2 > kFloorAmount - 1) {
        f = kFloorAmount - 3;
    }
    bool ok = ReplaceRoom(g, f - 1, p.room); // the room of the event's floor is built at the floor above
    if (p.action == ACT_ENDING || p.action == ACT_ENDING_2) {
        // 2495-2499, 2531-2535: two empty rooms below it, FloorActions NOTHING with timer 2
        SetEvent(s, f + 1, ACT_NOTHING, 2);
        SetEvent(s, f + 2, ACT_NOTHING, 2);
        ok = ReplaceRoom(g, f, Room::MapNothing) && ok;
        ok = ReplaceRoom(g, f + 1, Room::MapNothing) && ok;
    }
    if (p.action == ACT_ELEVATOR_START) {
        SetEvent(s, 126, ACT_ELEVATOR_END, 1); // 2490: the ride ends on floor 126
        ok = ReplaceRoom(g, 125, Room::MapElevatorEnd) && ok;
    }
    // the state the event keeps: back to the start
    s.events.ending = ActEndingState{};
    s.events.ending_2 = ActEnding2State{};
    s.EnemyMental = s.EnemyRedmist = s.CurrEnemy = -1;
    SetEvent(s, f, p.action, p.timer);
    if (p.action == ACT_ENDING) {
        s.GAME_END = false;
    }
    TeleportToFloor(g, f);
    g.log.Write("GAME: debug force %s on floor %d (FloorActions %d, FloorTimer %d, room %s at floor %d)%s", p.name, f,
                p.action, p.timer, RoomName(p.room), f - 1, ok ? "" : " FAIL: a room is not in the loaded set");
    return ok ? f : -1;
}

int DebugAdvanceEvent(GameContext &g) {
    GameState &s = g.s;
    // the event of this step that runs: the player's floor first, then the lowest floor with a running timer
    int floor = -1;
    const Milestones *m = nullptr;
    auto find = [&](int i) {
        if (i < 0 || i > kFloorAmount || s.FloorTimer(i) <= 0) {
            return;
        }
        for (const Milestones &c : kMilestones) {
            if (c.action == s.FloorActions(i)) {
                floor = i;
                m = &c;
                return;
            }
        }
    };
    find(s.PlayerFloor);
    for (int i = 0; i < kFloorAmount && floor < 0; ++i) {
        find(i);
    }
    if (m == nullptr) {
        g.log.Write("GAME: debug advance: no running event of step 5.4 on the player's floor or elsewhere");
        return 0;
    }
    const int now = s.FloorTimer(floor);
    if (now < m->minTimer) {
        g.log.Write("GAME: debug advance: %s on floor %d has not set itself up yet (FloorTimer %d, wait for %d)",
                    ActName(m->action), floor, now, m->minTimer);
        return 0;
    }
    for (int n = 0; n < m->count; ++n) {
        if (m->values[n] > now) {
            s.FloorTimer(floor) = m->values[n];
            g.log.Write("GAME: debug advance %s on floor %d: FloorTimer %d -> %d", ActName(m->action), floor, now,
                        m->values[n]);
            return m->values[n];
        }
    }
    g.log.Write("GAME: debug advance: %s on floor %d is past its last milestone (FloorTimer %d)", ActName(m->action),
                floor, now);
    return 0;
}

} // namespace game
