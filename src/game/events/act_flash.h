#pragma once

// ACT_FLASH: M5 step 5.3. Original code: 4466-4495 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_flash.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActFlashState {};

// part B: game.bb:4466-4495.
template <class S, class H>
void ActFlashPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = false;                                                          // 4467
    if (s.FloorTimer(PlayerFloor) == 1) {                                            // 4468
        if (Distance2(s, h, EndX, FloorY, FloorZ) < 1.5f) {                          // 4469
            s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexMental()); // 4470
            h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]);                                // 4471
            s.FloorTimer(PlayerFloor) = 5;                                           // 4472
        }
    } else if (s.FloorTimer(PlayerFloor) == 2) {                                       // 4474
        if (Distance2(s, h, FloorX, FloorY, FloorZ) < 1.5f) {                          // 4475
            s.CurrEnemy = h.CreateEnemy(FloorX, FloorY - 0.5f, FloorZ, h.TexMental()); // 4476
            h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]);                                  // 4477
            s.FloorTimer(PlayerFloor) = 5;                                             // 4478
        }
    } else if (s.FloorTimer(PlayerFloor) == 3) {                                       // 4480
        if (Distance2(s, h, StartX, FloorY, FloorZ) < 1.5f) {                          // 4481
            s.CurrEnemy = h.CreateEnemy(StartX, FloorY - 0.5f, FloorZ, h.TexMental()); // 4482
            h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]);                                  // 4483
            s.FloorTimer(PlayerFloor) = 5;                                             // 4484
        }
    } else {                                                       // 4486
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4487
        if (s.FloorTimer(PlayerFloor) > 40) {                      // 4488
            FreeEnemy(s, h, s.CurrEnemy, 4489);                    // 4489-4491
            s.FloorTimer(PlayerFloor) = 0;                         // 4493
        }
    }
}

void ActFlashPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
