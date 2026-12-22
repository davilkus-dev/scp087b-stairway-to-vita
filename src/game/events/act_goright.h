#pragma once

// ACT_GORIGHT: M5 step 5.3. Original code: 4673-4733 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_goright.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks: the pair of the "right" side, which the rebalanced column takes away (D-195).
struct ActGoRightState {
    int mental = -1, redmist = -1;
};

// part B: game.bb:4673-4733.
template <class S, class H>
void ActGoRightPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = true;                     // 4674
    if (s.FloorTimer(PlayerFloor) > 0) {       // 4675
        if (s.FloorTimer(PlayerFloor) == 90) { // 4677
            h.PlaySound(snd.GoRightSFX[0]);
        }
        if (s.FloorTimer(PlayerFloor) == 600) { // 4678
            h.PlaySound(snd.GoRightSFX[1]);
        }
        if (s.FloorTimer(PlayerFloor) == 1100) { // 4679
            h.PlaySound(snd.GoRightSFX[2]);
        }

        if (Distance2(s, h, 6.4f, h.EntityY(s.collider), -11.5f) < 2.0f && s.FloorTimer(PlayerFloor) < 2000) { // 4681
            s.EnemyRedmist = h.CreateEnemy(6.5f, FloorY - 0.5f, -12.5f, h.TexTex173());                        // 4682
            if (Enemy *r = Obj(s, h, s.EnemyRedmist, 4683)) {
                r->speed = s.balance.goRightSpeed; // DEVIATION(D-195): 0.015 is classic
            }
            s.CurrEnemy = h.CreateEnemy(7.5f, FloorY, -3.5f, h.TexMental()); // 4684
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 4685)) {
                e->speed = s.balance.goRightSpeed; // DEVIATION(D-195): 0.015 is classic
            }
            h.PlaySound(snd.HorrorSFX[0]); // 4686
            s.events.goright.mental = s.CurrEnemy;
            s.events.goright.redmist = s.EnemyRedmist;
            s.FloorTimer(PlayerFloor) = 4000; // 4688
        }

        if (s.FloorTimer(PlayerFloor) == 2000) {                                        // 4691
            s.EnemyRedmist = h.CreateEnemy(6.5f, FloorY - 0.5f, -12.5f, h.TexTex173()); // 4692
            if (Enemy *r = Obj(s, h, s.EnemyRedmist, 4693)) {
                r->speed = s.balance.goRightSpeed; // DEVIATION(D-195): 0.015 is classic
            }
            s.CurrEnemy = h.CreateEnemy(7.5f, FloorY, -3.5f, h.TexMental()); // 4694
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 4695)) {
                e->speed = s.balance.goRightSpeed; // DEVIATION(D-195): 0.015 is classic
            }
            h.PlaySound(snd.HorrorSFX[1]); // 4696
        }

        if (s.FloorTimer(PlayerFloor) == 2400) {       // 4699
            FreeEnemy(s, h, s.CurrEnemy, 4700);        // 4700-4702
            if (s.enemies.Alive(s.EnemyRedmist)) {     // 4704
                FreeEnemy(s, h, s.EnemyRedmist, 4705); // 4705-4707
            }
            s.FloorTimer(PlayerFloor) = -1; // 4709
        }

        // DEVIATION(D-195): rebalanced, the pair that the "right" side calls leaves after a while (0, classic: never)
        if (s.balance.goRightStay > 0 && s.FloorTimer(PlayerFloor) == 4000 + s.balance.goRightStay) {
            if (s.enemies.Alive(s.events.goright.mental)) {
                FreeEnemy(s, h, s.events.goright.mental, 4700);
            }
            if (s.enemies.Alive(s.events.goright.redmist)) {
                FreeEnemy(s, h, s.events.goright.redmist, 4705);
            }
            s.FloorTimer(PlayerFloor) = -1;
        }

        // 4712: `And` chain of plain reads
        if (s.FloorTimer(PlayerFloor) >= 2000 && s.FloorTimer(PlayerFloor) < 4000 && s.enemies.Alive(s.EnemyRedmist)) {
            if (DistanceTo(s, h, *s.enemies.Get(s.EnemyRedmist)) < 0.9f) { // 4713
                FreeEnemy(s, h, s.EnemyRedmist, 4714);                     // 4714-4716
            }
        }

        if (Enemy *e = s.enemies.Get(s.CurrEnemy)) { // 4720
            if (DistanceTo(s, h, *e) < 0.8f) {       // 4721
                KillPlayer(s);                       // 4722
            }
        }
        if (Enemy *r = s.enemies.Get(s.EnemyRedmist)) { // 4725
            if (DistanceTo(s, h, *r) < 0.8f) {          // 4726
                KillPlayer(s);                          // 4727
            }
        }

        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4732
    }
}

void ActGoRightPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
