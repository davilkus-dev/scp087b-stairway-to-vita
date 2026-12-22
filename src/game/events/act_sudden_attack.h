#pragma once

// ACT_SUDDEN_ATTACK: M5 step 5.3. Original code: 3564-3589 (part A).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_sudden_attack.cpp, tests/test_events_53.py with a recording host against the original text of the same Case.
// Origins are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActSuddenAttackState {};

// part A: game.bb:3564-3589.
template <class S, class H>
void ActSuddenAttackAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 0 && s.PlayerFloor == i) { // 3565
        s.FloorTimer(i) = s.FloorTimer(i) + 1;       // 3566

        if (s.FloorTimer(i) == 180) {                                                    // 3568
            if (env.even) {                                                              // 3569
                s.CurrEnemy = h.CreateEnemy(7.5f, FloorY - 1.0f, -10.5f, h.TexMental()); // 3570
            } else {
                s.CurrEnemy = h.CreateEnemy(0.5f, FloorY - 1.0f, 3.5f, h.TexMental()); // 3572
            }
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3570)) {
                e->speed = 0.013f;
            }

            h.PlaySound(snd.HorrorSFX[1]); // 3575

            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3577)) {
                if (DistanceTo(s, h, *e) > 3.0f) { // 3577
                    e->speed = 0.02f;              // 3578
                }
            }
        }

        if (s.FloorTimer(i) == 350) {                 // 3582
            s.FloorTimer(i) = 0;                      // 3583
            FreeEnemy(s, h, s.CurrEnemy, 3584, true); // 3584-3586 FreeEntity obj, FreeEntity collider
        }
    }
}

void ActSuddenAttackAll(GameContext &g, const FloorEnv &env);
} // namespace game
