#pragma once

// ACT_UNKNOWN: M5 step 5.3. Original code: 4508-4529 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_unknown.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActUnknownState {};

// part B: game.bb:4508-4529.
template <class S, class H>
void ActUnknownPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {                                              // 4509
        if (Distance2(s, h, 5.0f, FloorY, -13.0f) < 1.0f) {                            // 4510
            s.FloorTimer(PlayerFloor) = 2;                                             // 4511
            s.CurrEnemy = h.CreateEnemy(-0.5f, FloorY - 0.5f, -11.5f, h.TexUnknown()); // 4512
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 4513)) {
                e->speed = 0.15f;                                // 4513
                e->dorotation = 0;                               // 4514 False
                h.RotateEntity(e->collider, 0.0f, 180.0f, 0.0f); // 4515
                h.EntityFX(e->obj, 8);                           // 4516
            }
            h.PlaySound(snd.HorrorSFX[5]); // 4517
        }
    }
    if (s.FloorTimer(PlayerFloor) > 1) {                           // 4520
        s.DO_ANIMATION = true;                                     // 4521
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4522
        if (s.FloorTimer(PlayerFloor) > 60) {                      // 4523
            s.FloorTimer(PlayerFloor) = 0;                         // 4524
            FreeEnemy(s, h, s.CurrEnemy, 4525);                    // 4525-4527
        }
    }
}

void ActUnknownPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
