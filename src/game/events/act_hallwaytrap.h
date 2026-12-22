#pragma once

// ACT_HALLWAYTRAP: M5 step 5.3. Original code: 5302-5335 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_hallwaytrap.cpp, tests/test_events_53.py with a recording host against the original text of the same Case.
// Origins are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActHallwayTrapState {};

// part B: game.bb:5302-5335.
template <class S, class H>
void ActHallwayTrapPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = true;                                                                  // 5303
    if (s.FloorTimer(PlayerFloor) == 1 && Distance2(s, h, 4.5f, FloorY, -7.5f) < 1.0f) {    // 5304
        h.PlaySound(snd.HorrorSFX[4]);                                                      // 5305
        s.EnemyClothwander = h.CreateEnemy(7.5f, FloorY - 0.5f, -7.5f, h.TexClothwander()); // 5306
        if (Enemy *c = Obj(s, h, s.EnemyClothwander, 5307)) {
            c->speed = s.balance.hallwayTrapSpeed; // DEVIATION(D-195): 0.012 is classic
        }
        s.EnemyClothwander2 = h.CreateEnemy(0.5f, FloorY - 0.5f, -7.5f, h.TexClothwander()); // 5308
        if (Enemy *c = Obj(s, h, s.EnemyClothwander2, 5309)) {
            c->speed = s.balance.hallwayTrapSpeed; // DEVIATION(D-195): 0.012 is classic
        }

        s.FloorTimer(PlayerFloor) = 2; // 5311
    }
    if (s.FloorTimer(PlayerFloor) > 1) { // 5313
        if (Enemy *c = Obj(s, h, s.EnemyClothwander, 5314)) {
            if (DistanceTo(s, h, *c) < 0.8f) { // 5314
                KillPlayer(s);                 // 5315 max(1,KillTimer)
                s.FloorTimer(PlayerFloor) = 2; // 5316
            }
        }
        if (Enemy *c = Obj(s, h, s.EnemyClothwander2, 5318)) {
            if (DistanceTo(s, h, *c) < 0.8f) { // 5318
                KillPlayer(s);                 // 5319
                s.FloorTimer(PlayerFloor) = 2; // 5320
            }
        }
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 5322
    }
    if (s.FloorTimer(PlayerFloor) == s.balance.hallwayTrapEnd) { // 5324, DEVIATION(D-195): 200 is classic
        // 5325-5331: obj and collider of both enemies are freed first, then both are deleted
        FreeEnemy(s, h, s.EnemyClothwander, 5325, true);
        FreeEnemy(s, h, s.EnemyClothwander2, 5327, true);
        s.FloorTimer(PlayerFloor) = 0; // 5333
    }
}

void ActHallwayTrapPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
