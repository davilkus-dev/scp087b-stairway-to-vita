#pragma once

// DEBUG ONLY (M3 step 3.4): the fixed test layout of the stacked floors. CreateMap's real choice of rooms (its Rand
// calls and FloorActions, game.bb:2543-2740) is M5; here every floor gets a room from a fixed list so that the
// placement, culling and window code see all the room meshes of the first area. No random numbers.
//
//   floor 0          map0                                   game.bb:2557
//   floors 1..6      map                                    game.bb:2558-2559 (i < 7 and FloorTestMode = False)
//   floors 7..60     the other first-area rooms in LoadMesh order, repeating after the last one
//   floor 200        endingScene                            game.bb:2742
// The list is every mesh CreateMap loads for the first area (game.bb:2221-2257) except map0 and endingScene, in that
// order (35 meshes: map, map1..map23, ending.x, map26..map28, act_maze, elevator, mapending, mapnothing,
// map_a1_transition, map_elevator, map_elevator_end), so floors 7..41 use each once and 42..60 repeat the first 19.

namespace debug {

constexpr int kLayoutLastFloor = 60;
constexpr int kEndingFloor = 200;
constexpr int kLayoutFloorCount = kLayoutLastFloor + 2; // floors 0..60 and the ending floor

constexpr const char *kFirstAreaRooms[] = {
    "gfx/map.x.m",
    "gfx/map1.x.m",
    "gfx/map2.x.m",
    "gfx/map3.x.m",
    "gfx/map4.x.m",
    "gfx/map5.x.m",
    "gfx/map6.x.m",
    "gfx/map7.x.m",
    "gfx/map8.x.m",
    "gfx/map9.x.m",
    "gfx/map10.x.m",
    "gfx/map11.x.m",
    "gfx/map12.x.m",
    "gfx/map13.x.m",
    "gfx/map14.x.m",
    "gfx/map15.x.m",
    "gfx/map16.x.m",
    "gfx/map17.x.m",
    "gfx/map18.x.m",
    "gfx/map19.x.m",
    "gfx/map20.x.m",
    "gfx/map21.x.m",
    "gfx/map22.x.m",
    "gfx/map23.x.m",
    "gfx/ending.x.m",
    "gfx/map26.x.m",
    "gfx/map27.x.m",
    "gfx/map28.x.m",
    "gfx/act_maze.x.m",
    "gfx/elevator.x.m",
    "gfx/mapending.x.m",
    "gfx/mapnothing.x.m",
    "gfx/map_a1_transition.x.m",
    "gfx/map_elevator.x.m",
    "gfx/map_elevator_end.x.m",
};
constexpr int kFirstAreaRoomCount = sizeof(kFirstAreaRooms) / sizeof(kFirstAreaRooms[0]);

// The pack path of the room on `floornum`, or nullptr when the layout has no such floor.
constexpr const char *RoomForFloor(int floornum) {
    if (floornum == 0) {
        return "gfx/map0.x.m";
    }
    if (floornum == kEndingFloor) {
        return "gfx/endingscene.b3d.m";
    }
    if (floornum < 0 || floornum > kLayoutLastFloor) {
        return nullptr;
    }
    if (floornum < 7) {
        return kFirstAreaRooms[0];
    }
    return kFirstAreaRooms[(floornum - 7) % kFirstAreaRoomCount];
}

} // namespace debug
