#pragma once

// ACT_TRAP: M5 step 5.3. Original code: 3501-3518 (part A), 4967-4986 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_trap.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActTrapState {};

// part A: game.bb:3501-3518.
template <class S, class H>
void ActTrapAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 2) {                 // 3502
        s.DO_ANIMATION = true;                 // 3503
        s.FloorTimer(i) = s.FloorTimer(i) + 1; // 3504

        if (Enemy *e = Obj(s, h, s.CurrEnemy, 3506)) {
            if (DistanceTo(s, h, *e) < 0.8f) { // 3506
                KillPlayer(s);                 // 3507
            }
        }
        if (s.FloorTimer(i) == 60) {            // 3509
            h.FreeEntity(s.CurrObject);         // 3510
            h.PlaySound(snd.StoneSFX);          // 3511
        } else if (s.FloorTimer(i) == 1000) {   // 3512
            FreeEnemy(s, h, s.CurrEnemy, 3513); // 3513-3515
            s.FloorTimer(i) = 0;                // 3516
        }
    }
}

// part B: game.bb:4967-4986.
template <class S, class H>
void ActTrapPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {              // 4968
        s.CurrObject = h.CreateObject();               // 4969
        h.ScaleEntity(s.CurrObject, 0.5f, 1.0f, 0.5f); // 4970
        // 4971-4975 DEVIATION(D-182, OB-015): the original writes EndX + 0.5 (even) and - 0.5 (odd) beside EndX 0 / 8;
        // the block stays there, at EndX 0.5 / 7.5 (with the offsets it would leave a gap).
        h.PositionEntity(s.CurrObject, EndX, FloorY, FloorZ);
        h.EntityTexture(s.CurrObject, h.TexBrickwall());                                                   // 4976
        h.EntityType(s.CurrObject, hit_map);                                                               // 4977
        s.FloorTimer(PlayerFloor) = 2;                                                                     // 4978
    } else if (s.FloorTimer(PlayerFloor) == 2) {                                                           // 4979
        if (Distance2(s, h, FloorX, FloorY, FloorZ) < 1.0f) {                                              // 4980
            s.CurrEnemy = h.CreateEnemy(static_cast<float>(StartX), FloorY - 0.5f, FloorZ, h.TexMental()); // 4981
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 4982)) {
                e->speed = 0.01f;
            }
            h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]); // 4983
            s.FloorTimer(PlayerFloor) = 3;            // 4984
        }
    }
}

void ActTrapAll(GameContext &g, const FloorEnv &env);
void ActTrapPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
