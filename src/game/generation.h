#pragma once

// The map generation of the original: CreateMap (game.bb:2219-2797), the sign text part of CreateFloor (2056-2096) and
// the Rand use of CreateGlimpses (2157-2182). M5 step 5.1. PLAIN C++ (no scene, no GL, no audio): it makes a MapPlan,
// the complete result of the generation (FloorActions, FloorTimer, which room goes on which floor, the text of every
// sign, the glimpses), drawing from a core::blitz::Random in EXACTLY the original's order (D-126). The scene side
// (game/run.cpp) then builds the floors from the plan with CreateFloorRoom / FloorStack.
//
// PROOF (plan 23): tests/test_generation.py compiles this file for the host and compares its dump with
// tests/generation_twin.py, which interprets the original .bb text, for hundreds of seeds and all three sections. The
// dump format is documented there; GenerationDump() writes it.
//
// Facts of the original that a quick read misses (each is checked by that test):
//  * `And` / `Or` do not short-circuit: CreateFloor calls Rand(6) AND Rand(3) for every floor that has a sign (2091).
//  * `For n = 1 To Rand(4)` draws Rand(4) before EVERY pass (the bound is part of the loop condition), not once (2093).
//  * The arguments of CreateGlimpse (2177) are drawn z, texture, x, not left to right: the x86 back end evaluates a
//  call's
//    right-nested argument chain right child first when its register need is larger (tile.cpp:92-135).
//  * `Rand(StartX, EndX)` in CreateGlimpses takes 7.5 and 0.5 as integers, 8 and 0 (nearest even, FISTP), so the
//    original's x is Floor(Rand(0, 8)) + 0.5, up to 8.5: outside the room. Here 8.5 becomes 7.5 (DEVIATION(D-182,
//    OB-015)). `Rand(FloorZ, FloorZ + 5.0)` takes the floats as integers too: (-7, -2) on even floors, (0, 5) on odd.
//  * the lower sector starts at floor 49 and the second area at 140: every floor below is zeroed (2549-2552) but the
//    glimpses of floors 8..100 are still drawn for FloorActions(i) = 0.
//  * the second area (floors 140..170) is built for every start, and floor 200 (endingScene) too.

#include "core/blitz_primitives.h"
#include "game/act.h"
#include "game/section.h"

#include <cstdint>

namespace game {

constexpr int kFloorAmount = 210;             // server.bb:25 Global flooramount = 210
constexpr int kFloorSlots = kFloorAmount + 1; // Dim FloorActions(flooramount) has 211 slots (0..210)
constexpr int kLastFirstAreaFloor = 135;      // game.bb:2555 If i > 135 Then Exit
constexpr int kSecondAreaFirstFloor = 140;    // game.bb:2544, 2701
constexpr int kLastSecondAreaFloor = 170;     // game.bb:2701 If i > 170 Then Exit
constexpr int kEndingSceneFloor = 200;        // game.bb:2742 CreateFloor(map_endingScene, 200)
constexpr int kGlimpseFirstFloor = 8;         // game.bb:2163 For i = 8 To 100
constexpr int kGlimpseLastFloor = 100;
constexpr int kMaxGlimpses = kGlimpseLastFloor - kGlimpseFirstFloor + 1; // 93
constexpr int kSignTextCapacity = 16; // the longest text is "b hin  y  " (10 characters)
constexpr int kMapStringCapacity = 2 * (kLastFirstAreaFloor + 1) + 1;

// The room meshes CreateFloor is called with (the `LoadMesh` of game.bb:2221-2268 that CreateMap uses for a floor).
enum class Room : std::uint8_t {
    None, // no CreateFloor call for this floor
    Map0,
    Map,
    Map1,
    Map2,
    Map3,
    Map4,
    Map5,
    Map6,
    Map7,
    Map8,
    Map11,
    Map12,
    Map13,
    Map14,
    Map15,
    Map16,
    Map17,
    Map18,
    Map19,
    Map20,
    Map21,
    Map22,
    Map23,
    Map26,
    Map27,
    Map28,
    MapMaze,
    Elevator,
    MapEnding,
    MapNothing,
    MapTransition,
    MapElevator,
    MapElevatorEnd,
    MapEndingScene,
    Map0A2,
    MapA2,
    Map1A2,
    Map2A2,
    Map3A2,
    Map4A2,
    Map5A2,
    Map6A2,
    MapEndingA2,
    kCount,
};

// The file name of the room as game.bb writes it, lower case, `\` turned into `/`, without the pack suffix:
// "gfx/map2.x", "gfx/endingscene.b3d". The pack entry is this + ".m" (docs/ASSETS.md). "" for Room::None.
const char *RoomName(Room room);

struct FloorPlan {
    Room room = Room::None;      // None: CreateFloor was not called for this floor
    bool hasSign = false;        // CreateFloor got past `If floornum = 0 Or floornum = 140 Then Return`
    std::uint8_t signLength = 0; // bytes of `sign` (the text `number$` at the end of CreateFloor)
    char sign[kSignTextCapacity] = {};
};

struct GlimpsePlan {
    float x = 0, y = 0, z = 0;
    std::uint8_t texture = 0; // the index k of GlimpseTextures(k), Rand(0, 3)
};

struct MapPlan {
    int floorActions[kFloorSlots] = {}; // FloorActions(i)
    int floorTimer[kFloorSlots] = {};   // FloorTimer(i)
    FloorPlan floors[kFloorSlots];
    GlimpsePlan glimpses[kMaxGlimpses];
    int glimpseCount = 0;
    char mapString[kMapStringCapacity] = {}; // MapString: two digits per floor of the first area
};

// game.bb:2219-2797 CreateMap(flooramount) with PlayState = GAME_SOLO and the area / sector of `section` (2543-2544):
// everything but the meshes, the door and the label (those are scene work: CreateDoorAndLabel, CreateFloorRoom) and the
// sign canvas (a sign is a glyph list of the text, D-138). Clears `plan` first.
void CreateMap(core::blitz::Random &rng, Section section, MapPlan &plan);

// game.bb:2157-2182 CreateGlimpses(): the Rand calls and the positions of the sprites it makes. Returns at once for the
// second area (2160). Appends to `plan.glimpses`.
void CreateGlimpses(core::blitz::Random &rng, Section section, MapPlan &plan);

// The text of the debug dump / the test contract (see tests/generation_twin.py): written into `out` (at most `capacity`
// bytes, NUL terminated); returns the length the full text needs (like snprintf). Used by the host test only.
//   seed=<seed> section=<name> / ambient_timer / match_timer / rng_after_map / rng_after_glimpses / rng_final /
//   act <i> <action> <timer> (0..210) / floor <n> <room> <hex or -> / glimpse <x> <y> <z> <tex> / mapstring <s>
struct DumpHeader {
    std::int32_t seed = 0;
    int ambientTimer = 0, matchTimer = 0;
    std::int32_t rngAfterMap = 0, rngAfterGlimpses = 0, rngFinal = 0;
};
int GenerationDump(const DumpHeader &header, Section section, const MapPlan &plan, char *out, int capacity);

} // namespace game
