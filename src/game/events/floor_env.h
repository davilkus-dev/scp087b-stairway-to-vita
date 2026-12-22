#pragma once

// The locals that UpdateFloors computes before it dispatches on FloorActions (game.bb:2891-2903 for part A, 4386-4394
// for part B), handed to every event handler. M5 step 5.1.
//
// Part A runs `For i = 0 To flooramount-1` and, for a floor with FloorTimer(i) > 0, sets (2891-2903):
//   FloorX# = 4;  FloorY# = -1-(i-1)*2;  even floor: FloorZ = -6.75, StartX = 7.5, EndX = 0.5   odd: -0.25, 0.5, 7.5
// Part B does the same for PlayerFloor (4386-4394) with FloorZ = -6.5 / -0.5 instead.
// DEVIATION(D-182, OB-015): `StartX` and `EndX` are not declared in UpdateFloors (only `Local FloorX#, FloorY#,
// FloorZ#` is), so the original has them as INTEGER variables: `StartX = 7.5` stores 8 and `EndX = 0.5` stores 0, which
// are the end walls of the hallway. Here they are the written floats, the middle of its two ends. Where a literal
// offset beside them had been placed by eye against 8 / 0, the event carries the offset corrected by 0.5 (marked). The
// handlers read these exact values; never recompute them from the floor number.

namespace game {

struct GameContext;

struct FloorEnv {
    int floor = 0;       // `i` in part A, `PlayerFloor` in part B
    float floorX = 4.0f; // FloorX#
    float floorY = 0.0f; // FloorY#
    float floorZ = 0.0f; // FloorZ#
    float startX = 0.0f; // StartX: 7.5 or 0.5
    float endX = 0.0f;   // EndX: 0.5 or 7.5
    bool even = true;    // Floor(i/2.0) = Ceil(i/2.0)
};

// Part A prologue, game.bb:2891-2903.
FloorEnv MakeFloorEnvAll(int i);
// Part B prologue, game.bb:4386-4394.
FloorEnv MakeFloorEnvPlayer(int playerFloor);

} // namespace game
