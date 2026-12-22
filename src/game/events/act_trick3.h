#pragma once

// ACT_TRICK3: M5 step 5.3. Original code: 4926-4966 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_trick3.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActTrick3State {};

// part B: game.bb:4926-4966.
template <class S, class H>
void ActTrick3PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {
        s.door = h.CreateObject();
        h.PositionEntity(s.door, 3.001f, FloorY, 1.5f);
        h.EntityTexture(s.door, h.TexBrickwallA2());
        h.EntityType(s.door, hit_map);
        h.ScaleEntity(s.door, 1.0f, 1.0f, 1.0f);
        s.FloorTimer(PlayerFloor) = 2;
    }
    if (s.FloorTimer(PlayerFloor) == 2) {
        if (Distance2(s, h, 1.5f, FloorY - 0.5f, 3.8f) < 0.5f) {
            s.EnemyClothwander = h.CreateEnemy(1.0f, FloorY - 0.5f, s.balance.trick3Z, h.TexClothwander()); // D-195
            if (Enemy *c = Obj(s, h, s.EnemyClothwander, 4938)) {
                c->speed = 0.01f;
            }
            h.PlaySound(snd.HorrorSFX[2]);
            s.FloorTimer(PlayerFloor) = 3;
        }
        // The second test is evaluated after the first block, on the same tick; the two places are 2 units apart.
        if (Distance2(s, h, -0.5f, FloorY - 0.5f, 3.8f) < 0.5f) {
            s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;
            s.EnemyClothwander = h.CreateEnemy(-0.7f, FloorY - 0.5f, s.balance.trick3Z, h.TexClothwander()); // D-195
            if (Enemy *c = Obj(s, h, s.EnemyClothwander, 4945)) {
                c->speed = 0.01f;
            }
            h.PlaySound(snd.HorrorSFX[2]);
            s.FloorTimer(PlayerFloor) = 3;
        }
    }

    if (s.FloorTimer(PlayerFloor) > 2) {
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;

        if (Enemy *c = Obj(s, h, s.EnemyClothwander, 4954)) {
            if (DistanceTo(s, h, *c) < 0.8f) {
                KillPlayer(s);
            }
        }

        if (s.FloorTimer(PlayerFloor) == s.balance.trick3End) { // DEVIATION(D-195): 200 is classic
            FreeEnemy(s, h, s.EnemyClothwander, 4959, true);    // FreeEntity obj, FreeEntity collider
            h.PositionEntity(s.door, 0.0f, 20.0f, 0.0f);
            s.FloorTimer(PlayerFloor) = 0;
        }
    }
}

void ActTrick3Player(GameContext &g, const FloorEnv &env);
} // namespace game
