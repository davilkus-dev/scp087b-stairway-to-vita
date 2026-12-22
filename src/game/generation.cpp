#include "game/generation.h"

#include "core/blitz_math.h"

#include <cstdio>
#include <cstring>

namespace game {
namespace {

using core::blitz::Random;

const char *const kRoomNames[] = {
    "",
    "gfx/map0.x",
    "gfx/map.x",
    "gfx/map1.x",
    "gfx/map2.x",
    "gfx/map3.x",
    "gfx/map4.x",
    "gfx/map5.x",
    "gfx/map6.x",
    "gfx/map7.x",
    "gfx/map8.x",
    "gfx/map11.x",
    "gfx/map12.x",
    "gfx/map13.x",
    "gfx/map14.x",
    "gfx/map15.x",
    "gfx/map16.x",
    "gfx/map17.x",
    "gfx/map18.x",
    "gfx/map19.x",
    "gfx/map20.x",
    "gfx/map21.x",
    "gfx/map22.x",
    "gfx/map23.x",
    "gfx/map26.x",
    "gfx/map27.x",
    "gfx/map28.x",
    "gfx/act_maze.x",
    "gfx/elevator.x",
    "gfx/mapending.x",
    "gfx/mapnothing.x",
    "gfx/map_a1_transition.x",
    "gfx/map_elevator.x",
    "gfx/map_elevator_end.x",
    "gfx/endingscene.b3d",
    "gfx/map0_a2.x",
    "gfx/map_a2.x",
    "gfx/map1_a2.x",
    "gfx/map2_a2.x",
    "gfx/map3_a2.x",
    "gfx/map4_a2.x",
    "gfx/map5_a2.x",
    "gfx/map6_a2.x",
    "gfx/mapending_a2.x",
};
static_assert(sizeof(kRoomNames) / sizeof(kRoomNames[0]) == static_cast<std::size_t>(Room::kCount),
              "one name per Room");

// The state of one CreateMap run: the plan, the generator, and `MapString` (appended per floor of the first area).
struct Builder {
    Random &rng;
    MapPlan &plan;
    int mapStringLength = 0;

    int &Action(int i) { return plan.floorActions[i]; }
    int &Timer(int i) { return plan.floorTimer[i]; }

    // FloorActions(temp) = act : FloorTimer(temp) = timer
    void Set(int floor, int act, int timer) {
        Action(floor) = act;
        Timer(floor) = timer;
    }

    // game.bb:2042-2119 CreateFloor(mesh, floornum), the part that draws random numbers: the text of the sign
    // (2056-2096). `mapCode` is what CreateMap appends to MapString after the call (nullptr: nothing, second area).
    void CreateFloor(Room room, int floornum, const char *mapCode) {
        // OB-044 begin (tests/test_bigstairs_pit.py compiles the file without this block and compares the maps)
        // DEVIATION(D-195, OB-044; both balances): the pit of map12 reaches 4 units down. Two floors above the room of
        // ACT_BIGSTAIRSROOM (the room of floor n belongs to FloorActions(n + 1), so that one is floor n + 2) it lies in
        // the raised corridor of the big stairs and closes the way: a plain room (map, "99") is made there instead.
        // No random number is drawn for it, so everything else of every map is as before. If that map12 was ACT_ATTENTION's
        // own room, its event never starts (owner, 2026-12-22): in a plain hall its monster would close the way instead. Only
        // the timer is cleared: CreateGlimpses draws for floors without an action.
        if (room == Room::Map12 && floornum + 3 < kFloorSlots && Action(floornum + 3) == ACT_BIGSTAIRSROOM) {
            room = Room::Map;
            if (mapCode != nullptr) {
                mapCode = "99";
            }
            if (Action(floornum + 1) == ACT_ATTENTION) {
                Timer(floornum + 1) = 0;
            }
        }
        // OB-044 end
        FloorPlan &floor = plan.floors[floornum];
        floor.room = room;
        if (mapCode != nullptr) {
            plan.mapString[mapStringLength++] = mapCode[0];
            plan.mapString[mapStringLength++] = mapCode[1];
            plan.mapString[mapStringLength] = '\0';
        }
        if (floornum == 0 || floornum == kSecondAreaFirstFloor) { // 2056
            return;
        }
        char number[kSignTextCapacity] = {};
        int length = 0;
        auto setNumber = [&](const char *text) {
            length = static_cast<int>(std::strlen(text));
            std::memcpy(number, text, static_cast<std::size_t>(length) + 1);
        };
        auto setNumberInt = [&](int value) { // `number = (floornum+1)`: an Int assigned to a String variable
            length = std::snprintf(number, sizeof number, "%d", value);
        };
        if (floornum > 40) { // 2060
            switch (rng.Rand(700)) {
            case 1:
                setNumber("!");
                break;
            case 2:
                setNumberInt(rng.Rand(1200, 2400));
                break;
            case 3:
                setNumber("662");
                break;
            case 4:
                setNumber("LEFT");
                break;
            case 5:
                setNumber("D AT ");
                break;
            case 6:
                setNumber("stop");
                break;
            case 7:
                setNumber("CA T ON");
                break;
            case 8:
                setNumber("pro l m");
                break;
            case 9:
                setNumber("b hin  y  ");
                break;
            case 10:
                setNumber(" ");
                break;
            case 11:
                setNumber("ifrfk");
                break;
            default:
                setNumberInt(floornum + 1);
                break;
            }
        } else {
            setNumberInt(floornum + 1); // 2086
        }
        // 2091: If (floornum > 70 And Rand(6) = 1) Or (floornum > 100 And Rand(3) = 1). No short circuit: both Rand
        // calls happen for every floor with a sign, the left one first (the two sides of the Or have the same register
        // need, so the codegen keeps the order: compiler/codegen_x86/tile.cpp Tile::eval).
        const int leftAnd = static_cast<int>(floornum > 70) & static_cast<int>(rng.Rand(6) == 1);
        const int rightAnd = static_cast<int>(floornum > 100) & static_cast<int>(rng.Rand(3) == 1);
        if ((leftAnd | rightAnd) != 0) {
            number[0] = '\0';
            length = 0;
            // `For n = 1 To Rand(4)`: the compiler puts the bound INTO the loop condition (stmtnode.cpp:329-355), so
            // Rand(4) is drawn before every pass and once more to leave: draws go Rand(4), char, Rand(4), char, ...
            // (the docs said "once"; the compiler and tests/test_generation.py say otherwise).
            for (int n = 1; n <= rng.Rand(4); ++n) {
                number[length++] = static_cast<char>(rng.Rand(33, 122)); // number = number + Chr(Rand(33,122))
                number[length] = '\0';
            }
        }
        floor.hasSign = true;
        floor.signLength = static_cast<std::uint8_t>(length);
        std::memcpy(floor.sign, number, static_cast<std::size_t>(length) + 1);
    }

    // The room of floor i of the first area (game.bb:2556-2692).
    void FirstAreaFloor(int i);
    void SecondAreaFloor(int i);
};

void Builder::FirstAreaFloor(int i) {
    if (i == 0) { // 2556
        CreateFloor(Room::Map0, i, "00");
        return;
    }
    if (i < 7) { // 2558: i < 7 And FloorTestMode = False (FloorTestMode is the constant False, 2270)
        CreateFloor(Room::Map, i, "99");
        return;
    }
    switch (Action(i + 1)) { // 2561
    case ACT_LIGHT:
        if (rng.Rand(0, 2) == 0) {
            CreateFloor(Room::Map2, i, "02");
        } else if (rng.Rand(0, 2) == 0) {
            CreateFloor(Room::Map4, i, "04");
        } else {
            CreateFloor(Room::Map13, i, "13");
        }
        break;
    case ACT_GORIGHT:
        CreateFloor(Room::Map4, i, "04");
        break;
    case ACT_SUDDEN_ATTACK:
        CreateFloor(Room::Map3, i, "03");
        break;
    case ACT_173:
        CreateFloor(Room::Map2, i, "02");
        break;
    case ACT_173_2:
        CreateFloor(Room::Map22, i, "22");
        break;
    case ACT_CELL:
        CreateFloor(Room::Map1, i, "01");
        break;
    case ACT_CELL_2:
        CreateFloor(Room::Map14, i, "14");
        break;
    case ACT_CORNER_TRAP:
        CreateFloor(Room::Map2, i, "02");
        break;
    case ACT_TRICK1:
        CreateFloor(Room::Map5, i, "05");
        break;
    case ACT_TRICK2:
        CreateFloor(Room::Map4, i, "04");
        break;
    case ACT_RUN:
    case ACT_RUN_4:
    case ACT_WALK:
    case ACT_LIGHTS:
    case ACT_TRAP:
    case ACT_LOCK:
    case ACT_CHARGE173:
        CreateFloor(Room::Map, i, "99");
        break;
    case ACT_WAIT:
        CreateFloor(Room::Map11, i, "11");
        break;
    case ACT_BEHIND:
        CreateFloor(Room::Map13, i, "13");
        break;
    case ACT_ELEVATOR:
        CreateFloor(Room::Elevator, i, "80");
        break;
    case ACT_BLUR:
        CreateFloor(Room::Map17, i, "17");
        break;
    case ACT_BROKENROOM:
        CreateFloor(Room::Map20, i, "20");
        break;
    case ACT_BIGSTAIRSROOM:
        CreateFloor(Room::Map16, i, "16");
        break;
    case ACT_MENTAL_TRAP:
        CreateFloor(Room::Map28, i, "28");
        break;
    case ACT_MAZE:
        CreateFloor(Room::MapMaze, i, "81");
        break;
    case ACT_ENDING:
        CreateFloor(Room::MapEnding, i, "82");
        break;
    case ACT_NOTHING:
        CreateFloor(Room::MapNothing, i, "83");
        break;
    case ACT_RUN_2:
    case ACT_RUN_3:
        CreateFloor(Room::Map26, i, "26");
        break;
    case ACT_TRANSITION:
        CreateFloor(Room::MapTransition, i, "84");
        break;
    case ACT_ATTENTION:
        CreateFloor(Room::Map12, i, "12");
        break;
    case ACT_UNKNOWN:
        CreateFloor(Room::Map23, i, "23");
        break;
    case ACT_ELEVATOR_START:
        CreateFloor(Room::MapElevator, i, "80");
        break;
    case ACT_ELEVATOR_END:
        CreateFloor(Room::MapElevatorEnd, i, "85");
        break;
    case 0:
    case ACT_FLASH:
        switch (rng.Rand(0, 30)) { // 2619
        case 1:
        case 2:
            CreateFloor(Room::Map, i, "99");
            break;
        case 3:
        case 4:
            CreateFloor(Room::Map2, i, "02");
            break;
        case 5:
        case 6:
            CreateFloor(Room::Map3, i, "03");
            break;
        case 7:
            CreateFloor(Room::Map4, i, "04");
            break;
        case 8:
            CreateFloor(Room::Map5, i, "05");
            break;
        case 9:
            CreateFloor(Room::Map6, i, "06");
            break;
        case 10:
        case 11:
            CreateFloor(Room::Map7, i, "07");
            break;
        case 12:
            if (i > 50) {
                CreateFloor(Room::Map8, i, "08");
            } else {
                CreateFloor(Room::Map, i, "99");
            }
            break;
        case 13: // map9 previously
        case 14: // map10 previously
        case 15:
            CreateFloor(Room::Map, i, "99");
            break;
        case 16:
            CreateFloor(Room::Map12, i, "12");
            break;
        case 17:
            CreateFloor(Room::Map14, i, "14");
            break;
        case 18:
            if (i < 50) {
                CreateFloor(Room::Map15, i, "15");
            } else {
                CreateFloor(Room::Map, i, "99");
            }
            break;
        case 19:
            CreateFloor(Room::Map18, i, "18");
            break;
        case 20:
            if (i > 50) {
                CreateFloor(Room::Map19, i, "19");
            } else {
                CreateFloor(Room::Map, i, "99");
            }
            break;
        case 21:
            if (i > 50) {
                CreateFloor(Room::Map21, i, "21");
            } else {
                CreateFloor(Room::Map, i, "99");
            }
            break;
        case 22:
            if (i > 50) {
                CreateFloor(Room::Map26, i, "26");
            } else {
                CreateFloor(Room::Map, i, "99");
            }
            break;
        case 23:
            if (i > 50) {
                CreateFloor(Room::Map27, i, "27");
            } else {
                CreateFloor(Room::Map, i, "99");
            }
            break;
        default:
            CreateFloor(Room::Map, i, "99");
            break;
        }
        break;
    default:
        CreateFloor(Room::Map, i, "99");
        break;
    }
}

// game.bb:2698-2740 (the second area, only for GAME_SOLO). No MapString here.
void Builder::SecondAreaFloor(int i) {
    if (i == kSecondAreaFirstFloor) {
        CreateFloor(Room::Map0A2, i, nullptr);
        return;
    }
    switch (Action(i + 1)) {
    case ACT_ILLUSIONS:
        CreateFloor(Room::Map3A2, i, nullptr);
        break;
    case ACT_ILLUSIONS_2:
        CreateFloor(Room::Map4A2, i, nullptr);
        break;
    case ACT_HALLWAYTRAP:
        CreateFloor(Room::MapA2, i, nullptr);
        break;
    case ACT_TRICK3:
        CreateFloor(Room::Map2A2, i, nullptr);
        break;
    case ACT_ENDING_2:
        CreateFloor(Room::MapEndingA2, i, nullptr);
        break;
    case ACT_NOTHING:
        CreateFloor(Room::MapNothing, i, nullptr);
        break;
    case 0:
        switch (rng.Rand(0, 8)) {
        case 1:
            CreateFloor(Room::MapA2, i, nullptr);
            break;
        case 2:
            CreateFloor(Room::Map1A2, i, nullptr);
            break;
        case 3:
            CreateFloor(Room::Map5A2, i, nullptr);
            break;
        case 4:
            CreateFloor(Room::Map6A2, i, nullptr);
            break;
        default:
            CreateFloor(Room::MapA2, i, nullptr);
            break;
        }
        break;
    default: // no Case: the original makes no floor here
        break;
    }
}

} // namespace

const char *RoomName(Room room) {
    const auto index = static_cast<std::size_t>(room);
    return index < static_cast<std::size_t>(Room::kCount) ? kRoomNames[index] : "";
}

void CreateMap(Random &rng, Section section, MapPlan &plan) {
    plan = MapPlan{};
    Builder b{rng, plan};
    int temp = 0;

    // --- Upper sector (game.bb:2290-2385)
    b.Set(1, ACT_PROCEED, 1);

    temp = rng.Rand(3, 4);
    b.Action(temp) = ACT_RADIO2;
    b.Timer(temp) = rng.Rand(150);

    temp = rng.Rand(5, 6);
    b.Action(temp) = ACT_RADIO3;
    b.Timer(temp) = rng.Rand(150);

    b.Set(7, ACT_LOCK, 1);

    if (rng.Rand(6) == 1) {
        temp = rng.Rand(8, 9);
        b.Action(temp) = ACT_RADIO4;
        b.Timer(temp) = rng.Rand(150);
    }

    if (rng.Rand(5) == 1) {
        temp = rng.Rand(10, 11);
        b.Set(temp, ACT_BREATH, 1);
    }

    if (rng.Rand(5) == 1) {
        temp = rng.Rand(12, 13);
        b.Set(temp, ACT_STEPS, 1);
    }

    temp = rng.Rand(15, 50);
    b.Set(temp, ACT_LIGHT, 1);

    if (rng.Rand(10) < 10) {
        temp = rng.Rand(8, 14);
        b.Action(temp) = ACT_FLASH;
        b.Timer(temp) = rng.Rand(1, 3);
    }

    temp = rng.Rand(14, 19);
    b.Set(temp, ACT_LIGHTS, 1);

    switch (rng.Rand(4)) {
    case 1:
        temp = rng.Rand(20, 23);
        b.Set(temp, ACT_TRICK1, 1);
        break;
    case 2:
        temp = rng.Rand(20, 23);
        b.Set(temp, ACT_TRICK2, 1);
        break;
    default:
        break;
    }

    if (rng.Rand(5) == 1) {
        temp = rng.Rand(20, 24);
        b.Set(temp, ACT_CELL, 1);
    }

    if (rng.Rand(7) < 7) {
        temp = rng.Rand(25, 30);
        b.Action(temp) = ACT_RUN + rng.Rand(0, 3);
        b.Timer(temp) = 1;
    }

    temp = rng.Rand(31, 35);
    b.Set(temp, ACT_173, 1);

    temp = rng.Rand(37, 42);
    b.Set(temp, ACT_WAIT, 1);

    if (rng.Rand(3) == 1) {
        temp = rng.Rand(46, 52);
        b.Set(temp, ACT_FLASH, 1);
    } else {
        temp = rng.Rand(46, 52);
        b.Set(temp, ACT_BEHIND, 1);
    }

    temp = rng.Rand(43, 47);
    b.Action(temp) = ACT_RUN + rng.Rand(0, 3);
    b.Timer(temp) = 1;

    // --- Lower sector (game.bb:2386-2481)
    if (rng.Rand(0, 100) < 30) {
        temp = rng.Rand(52 / 2, 90 / 2) * 2;
        b.Set(temp, ACT_SPIDER, 1);
    }
    if (rng.Rand(0, 100) < 30) {
        temp = rng.Rand(52 / 2, 90 / 2) * 2;
        b.Set(temp, ACT_UNKNOWN, 1);
    }
    if (rng.Rand(0, 100) < 50) {
        temp = rng.Rand(40, 90);
        b.Set(temp, ACT_CORNER_TRAP, 1);
    }
    if (rng.Rand(0, 100) < 50) {
        temp = rng.Rand(40, 90);
        b.Set(temp, ACT_MENTAL_TRAP, 1);
    }
    if (rng.Rand(0, 100) < 40) {
        temp = rng.Rand(40, 90);
        b.Set(temp, ACT_CELL_2, 1);
    }
    if (rng.Rand(0, 100) < 30) {
        temp = rng.Rand(52, 90);
        b.Set(temp, ACT_ATTENTION, 1);
    }
    if (rng.Rand(0, 100) < 15) {
        temp = rng.Rand(52, 90);
        b.Set(temp, ACT_TURNAROUND, 1);
    }

    temp = rng.Rand(52, 90);
    b.Set(temp, ACT_RANDOM_SOUND, 1);
    temp = rng.Rand(52, 90);
    b.Set(temp, ACT_CHARGE173, 1);
    temp = rng.Rand(52, 90);
    b.Action(temp) = ACT_RUN + rng.Rand(0, 3);
    b.Timer(temp) = 1;
    temp = rng.Rand(52, 90);
    b.Set(temp, ACT_ROAR, 1);
    temp = rng.Rand(52, 90);
    b.Set(temp, ACT_FLASH, 1);
    if (rng.Rand(0, 100) < 40) {
        temp = rng.Rand(52 / 2, 90 / 2) * 2;
        b.Set(temp, ACT_BROKENROOM, 1);
    }

    if (rng.Rand(0, 100) < 50) {
        temp = rng.Rand(52 / 2, 90 / 2) * 2;
        b.Set(temp, ACT_GORIGHT, 1);
    }
    if (rng.Rand(0, 100) < 70) {
        temp = rng.Rand(52, 90);
        b.Set(temp, ACT_SUDDEN_ATTACK, 1);
    }
    if (rng.Rand(0, 100) < 90) {
        temp = rng.Rand(52, 90);
        b.Set(temp, ACT_MAZE, 1);
    }
    if (rng.Rand(0, 100) < 80) {
        temp = rng.Rand(52, 90);
        b.Set(temp, ACT_ELEVATOR, 1);
    }
    if (rng.Rand(0, 100) < 90) {
        temp = rng.Rand(52, 90);
        b.Set(temp, ACT_173_2, 1);
    }

    if (rng.Rand(0, 100) < 80) {
        temp = 0;
        while (temp == 0 || temp % 2 == 1) {
            temp = rng.Rand(52, 80);
        }
        b.Set(temp, ACT_BLUR, 1);
    }

    // --- Important events (game.bb:2482-2509)
    b.Set(50, ACT_TRANSITION, 1);
    b.Set(92, ACT_ELEVATOR_START, 1);
    b.Set(126, ACT_ELEVATOR_END, 1);

    temp = 127;
    b.Set(temp, ACT_ENDING, 1);
    b.Set(temp + 1, ACT_NOTHING, 2);
    b.Set(temp + 2, ACT_NOTHING, 2);

    temp = 51;
    // While temp = 0 Or temp Mod 2 = 1 Or FloorActions(temp-2) = ACT_BLUR: all three operands are always evaluated
    // (none has a side effect; temp - 2 stays inside the array).
    while ((temp == 0) | (temp % 2 == 1) | (b.Action(temp - 2) == ACT_BLUR)) {
        temp = rng.Rand(52, 80);
    }
    b.Set(temp, ACT_BIGSTAIRSROOM, 1);

    // --- Second area (game.bb:2510-2541)
    temp = core::blitz::Even(rng.Rand(142, 146));
    b.Set(temp, ACT_HALLWAYTRAP, 1);

    temp = core::blitz::Even(rng.Rand(147, 150)) + 1;
    b.Action(temp) = ACT_ILLUSIONS + rng.Rand(0, 1);
    b.Timer(temp) = 1;

    temp = core::blitz::Even(rng.Rand(151, 154)) + 1;
    b.Set(temp, ACT_TRICK3, 1);

    temp = core::blitz::Even(rng.Rand(155, 159)) + 1;
    b.Action(temp) = ACT_ILLUSIONS + rng.Rand(0, 1);
    b.Timer(temp) = 1;

    temp = core::blitz::Even(162) + 1;
    b.Set(temp, ACT_ENDING_2, 1);
    b.Set(temp + 1, ACT_NOTHING, 2);
    b.Set(temp + 2, ACT_NOTHING, 2);
    b.Timer(200) = 2;
    b.Timer(199) = 2;

    // --- Where the run starts (game.bb:2543-2552)
    int firstfloor = 0;
    if (IsLowerSector(section)) { // If sector = "Lower" Then firstfloor = 49 : FloorTimer(50) = 0
        firstfloor = 49;
        b.Timer(50) = 0;
    }
    if (IsSecondArea(section)) {
        firstfloor = kSecondAreaFirstFloor;
    }
    if (firstfloor > 0) {
        for (int i = 0; i <= firstfloor; ++i) {
            b.Action(i) = 0;
            b.Timer(i) = 0;
        }
    }

    // --- The floors (game.bb:2554-2745)
    for (int i = firstfloor; i <= kFloorAmount - 1; ++i) { // For i = Firstfloor To floors-1
        if (i > kLastFirstAreaFloor) {
            break;
        }
        b.FirstAreaFloor(i);
    }
    for (int i = kSecondAreaFirstFloor; i <= kFloorAmount - 1; ++i) { // For i = 140 To floors-1
        if (i > kLastSecondAreaFloor) {
            break;
        }
        b.SecondAreaFloor(i);
    }
    b.CreateFloor(Room::MapEndingScene, kEndingSceneFloor, nullptr); // 2742
}

void CreateGlimpses(Random &rng, Section section, MapPlan &plan) {
    if (IsSecondArea(section)) { // 2160
        return;
    }
    for (int i = kGlimpseFirstFloor; i <= kGlimpseLastFloor; ++i) {
        if (plan.floorActions[i] != 0) {
            continue;
        }
        const float floorY = static_cast<float>(-(i - 1) * 2) - 1.0f; // FloorY# = -(i-1)*2-1.0
        float floorZ;
        float startX, endX;
        // Floor(i/2.0) = Ceil(i/2.0): an even floor. DEVIATION(D-182, OB-015): StartX / EndX are floats here (the
        // original leaves them undeclared, so integers); Rand still takes them as Ints, 8 and 0 (nearest even).
        if (i % 2 == 0) {
            floorZ = -6.75f;
            startX = 7.5f;
            endX = 0.5f;
        } else {
            floorZ = -0.25f;
            startX = 0.5f;
            endX = 7.5f;
        }
        // CreateGlimpse(Floor(Rand(StartX,EndX))+0.5, FloorY, Floor(Rand(FloorZ,FloorZ+5.0))+0.5,
        // GlimpseTextures(Rand(0,3))). The arguments are NOT drawn left to right: a call's arguments are a right-nested
        // SEQ chain and the x86 back end evaluates the right child first when its register need is larger
        // (compiler/codegen_x86/tile.cpp:92-135, exprnode.cpp:83-110). With the needs [2, 1, 2, 2] of this call the
        // order is argument 2 (z), 3 (texture), 1 (FloorY, no draw), 0 (x): tests/bb_interp.py `order_log`,
        // `generation_twin.py --explain-order`.
        GlimpsePlan g;
        const int rz = rng.Rand(core::blitz::ToInt(floorZ), core::blitz::ToInt(floorZ + 5.0f));
        g.texture = static_cast<std::uint8_t>(rng.Rand(0, 3));
        const int rx = rng.Rand(core::blitz::ToInt(startX), core::blitz::ToInt(endX));
        // DEVIATION(D-182, OB-015): Rand(0, 8) can give 8, so the original stands a glimpse at x = 8.5, outside the
        // room (0..8); the last column is 7.5 here. The draw, and with it the sequence and every other glimpse, is the
        // original's.
        g.x = core::blitz::Min(core::blitz::Floor(static_cast<float>(rx)) + 0.5f, 7.5f);
        g.y = floorY;
        g.z = core::blitz::Floor(static_cast<float>(rz)) + 0.5f;
        plan.glimpses[plan.glimpseCount++] = g;
    }
}

namespace {
// A float as printf("%.9g") prints it: the dump's float format (the twin uses the same).
int PrintFloat(char *out, int capacity, float value) {
    return std::snprintf(out, static_cast<std::size_t>(capacity), "%.9g", static_cast<double>(value));
}
} // namespace

int GenerationDump(const DumpHeader &h, Section section, const MapPlan &plan, char *out, int capacity) {
    int pos = 0;
    auto put = [&](const char *format, auto... args) {
        const int room = pos < capacity ? capacity - pos : 0;
        const int n = std::snprintf(out + (pos < capacity ? pos : 0), static_cast<std::size_t>(room), format, args...);
        pos += n;
    };
    put("seed=%d section=%s\n", h.seed, SectionName(section));
    put("ambient_timer=%d\n", h.ambientTimer);
    put("match_timer=%d\n", h.matchTimer);
    put("rng_after_map=%d\n", h.rngAfterMap);
    put("rng_after_glimpses=%d\n", h.rngAfterGlimpses);
    put("rng_final=%d\n", h.rngFinal);
    for (int i = 0; i <= kFloorAmount; ++i) {
        put("act %d %d %d\n", i, plan.floorActions[i], plan.floorTimer[i]);
    }
    for (int i = 0; i <= kFloorAmount; ++i) {
        const FloorPlan &f = plan.floors[i];
        if (f.room == Room::None) {
            continue;
        }
        put("floor %d %s ", i, RoomName(f.room));
        if (!f.hasSign) {
            put("%s\n", "-");
        } else {
            for (int k = 0; k < f.signLength; ++k) {
                put("%02x", static_cast<unsigned>(static_cast<unsigned char>(f.sign[k])));
            }
            put("%s", "\n");
        }
    }
    for (int k = 0; k < plan.glimpseCount; ++k) {
        const GlimpsePlan &g = plan.glimpses[k];
        char xs[32], ys[32], zs[32];
        PrintFloat(xs, sizeof xs, g.x);
        PrintFloat(ys, sizeof ys, g.y);
        PrintFloat(zs, sizeof zs, g.z);
        put("glimpse %s %s %s %d\n", xs, ys, zs, static_cast<int>(g.texture));
    }
    put("mapstring %s\n", plan.mapString);
    if (capacity > 0) {
        out[pos < capacity ? pos : capacity - 1] = '\0';
    }
    return pos;
}

} // namespace game
