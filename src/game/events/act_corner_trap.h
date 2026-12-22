#pragma once

// ACT_CORNER_TRAP: M5 step 5.3. Original code: 5081-5110 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_corner_trap.cpp, tests/test_events_53.py with a recording host against the original text of the same Case.
// Origins are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActCornerTrapState {};

// part B: game.bb:5081-5110.
template <class S, class H>
void ActCornerTrapPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) >= 1) {     // 5082
        if (s.FloorTimer(PlayerFloor) == 2) { // 5084
            s.DO_ANIMATION = true;            // 5085
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 5086)) {
                if (DistanceTo(s, h, *e) < 0.8f) {            // 5086
                    FreeEnemy(s, h, s.CurrEnemy, 5087);       // 5087-5089
                    s.FloorTimer(PlayerFloor) = 0;            // 5090
                    h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]); // 5091
                }
            }
        } else {            // 5093
            if (env.even) { // 5094
                // 5095: a chain of Ands over plain reads of the collider
                const float cx = h.EntityX(s.collider), cz = h.EntityZ(s.collider);
                if (cx < 5.7f && cx > 5.0f && cz > -10.2f && cz < -9.6f) {
                    s.CurrEnemy = h.CreateEnemy(2.0f, FloorY - 0.5f, -11.5f, h.TexTex173()); // 5096
                    if (Enemy *e = Obj(s, h, s.CurrEnemy, 5097)) {
                        e->speed = 0.05f;      // 5097
                        h.EntityFX(e->obj, 8); // 5098
                    }
                    s.FloorTimer(PlayerFloor) = 2; // 5099
                }
            } else {
                // 5102
                const float cx = h.EntityX(s.collider), cz = h.EntityZ(s.collider);
                if (cx < 2.8f && cx > 2.2f && cz > 2.6f && cz < 2.9f) {
                    s.CurrEnemy = h.CreateEnemy(5.5f, FloorY - 0.5f, 4.4f, h.TexTex173()); // 5103
                    if (Enemy *e = Obj(s, h, s.CurrEnemy, 5104)) {
                        e->speed = 0.05f;      // 5104
                        h.EntityFX(e->obj, 8); // 5105
                    }
                    s.FloorTimer(PlayerFloor) = 2; // 5106
                }
            }
        }
    }
}

void ActCornerTrapPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
