#pragma once

// ACT_CHARGE173: M5 step 5.3. Original code: 5061-5080 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_charge173.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActCharge173State {};

// part B: game.bb:5061-5080.
template <class S, class H>
void ActCharge173PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = true;                                                           // 5062
    if (s.FloorTimer(PlayerFloor) == 1) {                                            // 5063
        if (Distance2(s, h, FloorX, FloorY, FloorZ) < 2.0f) {                        // 5064
            s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexTex173()); // 5065
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 5066)) {
                e->speed = 0.1f;       // 5066
                h.EntityFX(e->obj, 8); // 5067
            }
            h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]); // 5068
            s.FloorTimer(PlayerFloor) = 2;            // 5069
        }
    }
    if (s.FloorTimer(PlayerFloor) == 2) { // 5072
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5073)) {
            if (DistanceTo(s, h, *e) < 0.8f) {      // 5073
                FreeEnemy(s, h, s.CurrEnemy, 5074); // 5074-5076
                s.FloorTimer(PlayerFloor) = 0;      // 5078
            }
        }
    }
}

void ActCharge173Player(GameContext &g, const FloorEnv &env);
} // namespace game
