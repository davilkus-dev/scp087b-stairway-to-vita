#include "game/debug_events.h"

#include "core/blitz_math.h"
#include "game/act.h"
#include "game/enemies.h"
#include "game/event_floors.h"
#include "game/events/event_state.h"
#include "game/resources.h"
#include "game/teleport.h"

namespace game {
namespace {

// game.bb:2459-2537 (the actions, the timers) and 2562-2760 (the rooms). The room is the one the original builds at the
// floor ABOVE the event's: `Select FloorActions(i+1)` builds floor i.
const EventPreset kPresets[kEventPresetCount] = {
    {"ELEVATOR_START", ACT_ELEVATOR_START, 1, Room::MapElevator, 92, false},   // 2487, 2620
    {"ELEVATOR", ACT_ELEVATOR, 1, Room::Elevator, 0, false},                   // 2464, 2594
    {"ELEVATOR_END", ACT_ELEVATOR_END, 1, Room::MapElevatorEnd, 126, false},   // 2490, 2622
    {"173_2", ACT_173_2, 1, Room::Map22, 0, false},                            // 2469, 2576, 2602
    {"BIGSTAIRSROOM", ACT_BIGSTAIRSROOM, 1, Room::Map16, 0, false},            // 2506, 2600
    {"TRANSITION", ACT_TRANSITION, 1, Room::MapTransition, 50, false},         // 2484, 2614
    {"ILLUSIONS", ACT_ILLUSIONS, 1, Room::Map3A2, 0, true},                    // 2518, 2705
    {"ILLUSIONS_2", ACT_ILLUSIONS_2, 1, Room::Map4A2, 0, true},                // 2526, 2707
    {"ENDING (first area)", ACT_ENDING, 1, Room::MapEnding, 127, false},       // 2494, 2608
    {"ENDING_2 (second area)", ACT_ENDING_2, 1, Room::MapEndingA2, 163, true}, // 2530, 2713
    {"NOTHING", ACT_NOTHING, 2, Room::MapNothing, 0, false},                   // 2496, 2610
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

bool IsStep54Action(int action) {
    return action == ACT_ELEVATOR_START || action == ACT_ELEVATOR || action == ACT_173_2 ||
           action == ACT_BIGSTAIRSROOM || action == ACT_TRANSITION || action == ACT_ILLUSIONS ||
           action == ACT_ILLUSIONS_2 || action == ACT_ENDING || action == ACT_ENDING_2;
}

// ---- the milestones
// --------------------------------------------------------------------------------------------------

enum class Goal {
    Monsters,   // ENDING 260: the monsters appear (the chase begins)
    Button5,    // ENDING 3500: the fifth button pressed, the fog begins
    Whiteout,   // ENDING 3799: the next tick is the white-out
    SecondFall, // ENDING 4979: the player falls to the second area next tick
    SecondEnd,  // ENDING 5019: the second area begins next tick
    Wall,       // ENDING_2 260: both buttons pressed, the wall is gone
    Escape,     // ENDING_2: the player is at the door (0, FloorY-4, 14), the escape begins
    Teleport,   // ENDING_2 2019: the teleport to floor 200 (the end scene) is next
    Walk,       // ENDING_2 2919: the walk begins next tick
    Credits,    // ELEVATOR_START .. : 5499: the credits begin next tick
    Plain       // any other event: the plain FloorTimer value
};

struct Milestone {
    int action;
    const char *what;
    Goal goal;
    int timer; // the FloorTimer the goal sets
};

const Milestone kMilestones[] = {
    {ACT_ELEVATOR_START, "the shaft arrives", Goal::Plain, 1899},
    {ACT_ELEVATOR_START, "the end", Goal::Plain, 1999},
    {ACT_ELEVATOR, "the dark", Goal::Plain, 79},
    {ACT_ELEVATOR, "the monster", Goal::Plain, 199},
    {ACT_ELEVATOR, "still", Goal::Plain, 299},
    {ACT_ELEVATOR, "the light", Goal::Plain, 399},
    {ACT_ELEVATOR, "the end", Goal::Plain, 469},
    {ACT_173_2, "the button has moved", Goal::Plain, 61},
    {ACT_173_2, "the door is open", Goal::Plain, 199},
    {ACT_BIGSTAIRSROOM, "the button has moved", Goal::Plain, 59},
    {ACT_BIGSTAIRSROOM, "the monster is removed", Goal::Plain, 499},
    {ACT_TRANSITION, "the monster stops shaking the screen", Goal::Plain, 299},
    {ACT_TRANSITION, "the button is pressed", Goal::Plain, 459},
    {ACT_ENDING, "the monsters appear (the chase)", Goal::Monsters, 260},
    {ACT_ENDING, "button 5 pressed, the fog begins (cannot be killed)", Goal::Button5, 3500},
    {ACT_ENDING, "the tick before the white-out (cannot be killed)", Goal::Whiteout, 3799},
    {ACT_ENDING, "the fall to the second area (cannot be killed)", Goal::SecondFall, 4979},
    {ACT_ENDING, "the second area begins", Goal::SecondEnd, 5019},
    {ACT_ENDING_2, "both buttons pressed, the wall is gone", Goal::Wall, 260},
    {ACT_ENDING_2, "the escape begins (cannot be killed)", Goal::Escape, 300},
    {ACT_ENDING_2, "the teleport to the end scene (cannot be killed)", Goal::Teleport, 2019},
    {ACT_ENDING_2, "the walk (cannot be killed)", Goal::Walk, 2919},
    {ACT_ENDING_2, "the credits begin next tick (cannot be killed)", Goal::Credits, 5499},
};

const Milestone &Nth(int action, int n) { // the n-th milestone of `action`
    int seen = 0;
    for (const Milestone &m : kMilestones) {
        if (m.action == action) {
            if (seen == n) {
                return m;
            }
            ++seen;
        }
    }
    return kMilestones[0];
}

int CountOf(int action) {
    int n = 0;
    for (const Milestone &m : kMilestones) {
        n += m.action == action ? 1 : 0;
    }
    return n;
}

bool HaveMonsters(const GameState &s) {
    return s.enemies.Get(s.EnemyMental) != nullptr && s.enemies.Get(s.EnemyRedmist) != nullptr;
}

// ENDING_2: the player at (0, FloorY-4.0, 14.0), where the original's escape test looks (game.bb:4203).
void PlaceAtTheDoor(GameContext &g, int floor) {
    const float floorY = static_cast<float>(-1 - (floor - 1) * 2);
    g.scene.EntityType(g.s.collider, hit_map);
    g.scene.PositionEntity(g.s.collider, 0.0f, floorY - 4.0f, 14.0f);
    g.scene.EntityType(g.s.collider, hit_player);
    g.s.DropSpeed = 0.0f;
}

} // namespace

const EventPreset &EventPresetAt(int k) {
    return kPresets[(k % kEventPresetCount + kEventPresetCount) % kEventPresetCount];
}

int DebugForceEvent(GameContext &g, int k) {
    const EventPreset &p = EventPresetAt(k);
    GameState &s = g.s;
    const bool inSecond = IsSecondArea(s.section);
    auto refuse = [&](const char *why) {
        g.log.Write("GAME: debug force %s refused: %s (section %s, player floor %d)", p.name, why,
                    SectionName(s.section), s.PlayerFloor);
        return -1;
    };
    if (p.secondArea && !inSecond) {
        return refuse("is a second-area event: start the second section first (debug menu, RUN page: Start section, "
                      "then Restart the run now)");
    }
    if (!p.secondArea && inSecond) {
        return refuse("is a first-area event: it is not forced in the second section (debug menu, RUN page: Start "
                      "section, then Restart the run now)");
    }
    // the floor: the event's own, or the first one below the player that CreateMap could give it
    int f = p.fixedFloor != 0 ? p.fixedFloor : NextLegalEventFloor(p.action, s.PlayerFloor + 1);
    if (f < 0 || !EventFloorLegal(p.action, f) || f + 2 > kFloorAmount - 1) {
        return refuse("has no floor of CreateMap's range below the player (ELEVATOR, 173_2: 52..90, BIGSTAIRSROOM: "
                      "even 52..80, ILLUSIONS: 149, 151, 157, 159, 161)");
    }
    if (s.plan.floors[f].room == Room::None) {
        return refuse("the floor is not part of this run's map");
    }
    // The events that ran before: a step-5.4 event of another floor that is still running would read the enemy
    // variables this force resets (`ACT_173_2 3394`): it is over.
    for (int i = 0; i < kFloorAmount; ++i) {
        if (i != f && IsStep54Action(s.FloorActions(i)) && s.FloorTimer(i) > 1) {
            s.FloorTimer(i) = 0;
        }
    }
    // The section the original would hold there: passing the transition (floor 50) sets `sector` to Lower (3646).
    if (!p.secondArea && f > 50 && s.section == Section::Upper) {
        s.section = Section::Lower;
        g.log.Write("GAME: debug force: the section is now Lower (as the transition of game.bb:3646 sets it)");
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

int DebugAdvanceEvent(GameContext &g, AdvanceState &st, bool &noKill) {
    GameState &s = g.s;
    if (st.active) {
        g.log.Write("GAME: debug advance: the last milestone (%s) is still being reached (FloorTimer %d)",
                    Nth(st.action, st.goal).what, s.FloorTimer(st.floor));
        return 0;
    }
    // the event of this step that runs: the player's floor first, then the lowest floor with a running timer
    int floor = -1;
    auto find = [&](int i) {
        if (i < 0 || i > kFloorAmount || s.FloorTimer(i) <= 0 || floor >= 0) {
            return;
        }
        for (const Milestone &m : kMilestones) {
            if (m.action == s.FloorActions(i)) {
                floor = i;
                return;
            }
        }
    };
    find(s.PlayerFloor);
    for (int i = 0; i < kFloorAmount && floor < 0; ++i) {
        find(i);
    }
    if (floor < 0) {
        g.log.Write("GAME: debug advance: no running event of step 5.4 on the player's floor or elsewhere");
        return 0;
    }
    const int action = s.FloorActions(floor);
    const int now = s.FloorTimer(floor);
    int minTimer = 3; // the init of each event has run once FloorTimer is at least this
    if (action == ACT_ENDING || action == ACT_TRANSITION) {
        minTimer = 2;
    }
    if (now < minTimer) {
        g.log.Write("GAME: debug advance: %s on floor %d has not set itself up yet (FloorTimer %d, wait for %d)",
                    ActName(action), floor, now, minTimer);
        return 0;
    }
    const int count = CountOf(action);
    for (int n = 0; n < count; ++n) {
        const Milestone &m = Nth(action, n);
        // a milestone is "next" while the event has not passed it: the plain ones by FloorTimer, the chains by the goal
        // they name (a chain's goal can be at a smaller FloorTimer than where the event is, once it has run the step)
        if (m.timer > now) {
            st.active = true;
            st.floor = floor;
            st.action = action;
            st.goal = n;
            st.waited = 0;
            g.log.Write("GAME: debug advance %s on floor %d: next milestone '%s' (FloorTimer %d -> %d)",
                        ActName(action), floor, m.what, now, m.timer);
            DebugAdvanceTick(g, st, noKill); // the first step at once
            return m.timer;
        }
    }
    g.log.Write("GAME: debug advance: %s on floor %d is past its last milestone (FloorTimer %d)", ActName(action),
                floor, now);
    return 0;
}

void DebugAdvanceTick(GameContext &g, AdvanceState &st, bool &noKill) {
    GameState &s = g.s;
    if (noKill) {
        // the event is over (timer 0), or the player is no longer in the run it was started in
        bool over = st.floor <= 0 || s.FloorTimer(st.floor) <= 0 || s.FloorActions(st.floor) != st.action;
        if (over && !st.active) {
            noKill = false;
            g.log.Write("GAME: debug advance: the event is over, the player can be killed again");
        }
    }
    if (!st.active) {
        return;
    }
    int &FT = s.FloorTimer(st.floor);
    const Milestone &m = Nth(st.action, st.goal);
    auto finish = [&](int timer) {
        const int was = FT;
        if (timer > FT) {
            FT = timer;
        }
        g.log.Write("GAME: debug advance %s on floor %d: '%s' reached (FloorTimer %d -> %d)", ActName(st.action),
                    st.floor, m.what, was, FT);
        st.active = false;
    };
    auto waiting = [&]() {
        if (++st.waited > 900) { // 15 s: something the chain waits for did not happen
            g.log.Write(
                "GAME: debug advance %s on floor %d: '%s' was not reached in 900 ticks (FloorTimer %d); given up",
                ActName(st.action), st.floor, m.what, FT);
            st.active = false;
        }
    };
    if (FT <= 0) {
        g.log.Write("GAME: debug advance %s on floor %d: the event ended (FloorTimer 0)", ActName(st.action), st.floor);
        st.active = false;
        return;
    }
    switch (m.goal) {
    case Goal::Plain:
        finish(m.timer);
        break;
    case Goal::Monsters:
        finish(m.timer);
        break;
    case Goal::Button5:
    case Goal::Whiteout:
    case Goal::SecondFall:
    case Goal::SecondEnd:
        // the chain needs the monsters (the handler reads them from 3500 to 5020): 260 makes them
        if (!HaveMonsters(s)) {
            if (FT < 260) {
                FT = 260;
            }
            waiting();
            break;
        }
        noKill = true;
        if (Enemy *mental = s.enemies.Get(s.EnemyMental)) {
            mental->speed = 0.0f; // button 5 stops it (3510)
        }
        finish(m.timer);
        break;
    case Goal::Wall:
        finish(m.timer);
        break;
    case Goal::Escape:
    case Goal::Teleport:
    case Goal::Walk:
    case Goal::Credits: {
        // ENDING_2: escape (FT 300 with the player at the door), then 1000..2019 run by themselves; 2020 teleports to
        // floor 200 and 2920 creates the monsters of the walk
        noKill = true;
        if (FT < 260) {
            FT = 260; // the wall (260) first: the init and both buttons are skipped, the chain starts after it
            waiting();
            break;
        }
        if (FT < 1000) {
            if (FT != 300) {
                FT = 300; // 260 -> 300 is the handler's own step; here it is the escape's precondition
            }
            PlaceAtTheDoor(g, st.floor);
            if (m.goal == Goal::Escape) {
                finish(300);
                break;
            }
            waiting(); // the handler's escape test runs next tick: FT -> 1000
            break;
        }
        if (m.goal == Goal::Escape) {
            finish(FT);
            break;
        }
        if (FT < 2021 && m.goal != Goal::Teleport) { // 2020 is the tick of the teleport itself, 2021 the one after it
            if (FT < 2019) {
                FT = 2019; // 1000..2019 run by themselves, 17 s; the teleport of 2020 comes next tick
            }
            waiting();
            break;
        }
        if (m.goal == Goal::Teleport) {
            finish(2019);
            break;
        }
        if (FT < 2921 && m.goal == Goal::Credits) { // the walk's start (2920) makes the monsters
            if (FT < 2919) {
                FT = 2919;
            }
            waiting();
            break;
        }
        if (m.goal == Goal::Walk) {
            finish(2919);
            break;
        }
        finish(5499);
        break;
    }
    }
}

} // namespace game
