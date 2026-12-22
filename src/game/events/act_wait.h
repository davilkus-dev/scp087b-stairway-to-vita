#pragma once

// ACT_WAIT: M5 step 5.3. Original code: 3519-3563 (part A), 5003-5029 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_wait.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks (the original has nothing beyond Globals and FloorTimer).
struct ActWaitState {
    int lost = 0; // D-195: ticks spent at a place where the mental lost the player
};

// part A: game.bb:3519-3563.
template <class S, class H>
void ActWaitAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1) { // 3520
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 3521)) {
            if (DistanceTo(s, h, *e) < 0.7f) { // 3521
                KillPlayer(s);                 // 3522
            }

            if (h.EntityVisible(e->collider, s.camera)) { // 3526
                e->dorotation = 1;
                s.events.wait.lost = 0;
            } else {
                e->dorotation = 0;
                const float angle = core::blitz::Atan2(-(e->playerlastx - h.EntityX(e->collider)),
                                                       e->playerlastz - h.EntityZ(e->collider)); // 3530
                h.RotateEntity(e->collider, 0.0f, angle, 0.0f);                                  // 3531

                const float dx = e->playerlastx - h.EntityX(e->collider); // 3533
                const float dz = e->playerlastz - h.EntityZ(e->collider); // 3534
                const float distance = std::sqrt(dx * dx + dz * dz);      // 3535
                if (distance < 0.1f && s.balance.waitGiveUp > 0) {
                    // DEVIATION(D-195): rebalanced, it gives up here instead of being sent after the player again
                    if (++s.events.wait.lost >= s.balance.waitGiveUp) {
                        FreeEnemy(s, h, s.CurrEnemy, 3536);
                        s.FloorTimer(i) = 0;
                        s.events.wait.lost = 0;
                    }
                } else if (distance < 0.1f) { // 3536
                    s.events.wait.lost = 0;
                    // DEVIATION(D-182, OB-017): the original's Int fields rounded this to whole units; a float here
                    e->playerlastx = h.EntityX(s.collider);
                    e->playerlastz = h.EntityZ(s.collider);
                }
            }
        }
    }

    if (s.FloorTimer(i) > 0 && s.PlayerFloor > i) { // 3544
        if (s.enemies.Alive(s.CurrEnemy)) {         // 3546
            FreeEnemy(s, h, s.CurrEnemy, 3547);     // 3547-3549
        }
        s.FloorTimer(i) = 0; // 3551
    }

    // DEVIATION(D-182, OB-021): the two increments below (3555, 3562) indexed FloorTimer by PlayerFloor, not by i (part
    // B's text, where the two are the same, was copied), so from another floor they changed THAT floor's timer. They
    // count this event's timer now, and still only with the player on floor i: part B starts the mental at exactly
    // FloorTimer 70 on its own floor, so a timer that ran past it while he was away would leave the mental standing.
    if (s.FloorTimer(i) == 2) { // 3554
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 3555)) {
            if (DistanceTo(s, h, *e) < 2.0f && s.PlayerFloor == i) { // 3555
                s.FloorTimer(i) = s.FloorTimer(i) + 1;
            }
        }
    }
    if (s.FloorTimer(i) == 3) { // 3557
        h.PlaySound(snd.HorrorSFX[3]);
        h.PlaySound(snd.StoneSFX);
    }
    if (s.FloorTimer(i) > 2 && s.FloorTimer(i) < 399 && s.PlayerFloor == i) { // 3561
        s.FloorTimer(i) = s.FloorTimer(i) + 1;
    }
}

// part B: game.bb:5003-5029.
template <class S, class H>
void ActWaitPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = true; // 5004

    if (s.FloorTimer(PlayerFloor) > 2 && s.FloorTimer(PlayerFloor) < 70) { // 5006
        h.MoveEntity(s.CurrObject, 0.0f, -0.015f, 0.0f);                   // 5007
    }

    if (s.FloorTimer(PlayerFloor) == 1) {              // 5010
        s.CurrObject = h.CreateObject();               // 5011
        h.ScaleEntity(s.CurrObject, 0.5f, 0.5f, 0.1f); // 5012
        // DEVIATION(D-182, OB-015): the original writes StartX -/+ 0.5 beside StartX 8 / 0, the middle of the side
        // passage; the block and the mental stay there, at StartX 7.5 / 0.5 (with the offsets they are inside a wall).
        if (env.even) {                                                                       // 5013 parillinen
            h.PositionEntity(s.CurrObject, StartX, FloorY - 0.5f, FloorZ - 1.6f);             // 5014
            s.CurrEnemy = h.CreateEnemy(StartX, FloorY - 0.5f, FloorZ - 2.0f, h.TexMental()); // 5015
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 5016)) {
                e->speed = 0.0f;
            }
        } else {                                                                              // 5017 pariton
            h.PositionEntity(s.CurrObject, StartX, FloorY - 0.5f, FloorZ + 1.6f);             // 5018
            s.CurrEnemy = h.CreateEnemy(StartX, FloorY - 0.5f, FloorZ + 2.0f, h.TexMental()); // 5019
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 5020)) {
                e->speed = 0.0f;
            }
        }
        s.events.wait.lost = 0;
        const scene::TextureId brick = h.LoadBrickwallScaled();     // 5022-5023 LoadTexture + ScaleTexture brick,2.5,2
        h.EntityTexture(s.CurrObject, brick);                       // 5024
        h.EntityType(s.CurrObject, hit_map);                        // 5025
        s.FloorTimer(PlayerFloor) = 2;                              // 5026
    } else if (s.FloorTimer(PlayerFloor) == s.balance.waitMoveAt) { // 5027, DEVIATION(D-195): 70 is classic
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5028)) {
            e->speed = s.balance.waitSpeed; // DEVIATION(D-195): 0.022 is classic
        }
    }
}

void ActWaitAll(GameContext &g, const FloorEnv &env);
void ActWaitPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
