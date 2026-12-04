#pragma once

// ACT_MENTAL_TRAP: M5 step 5.3. Original code: 3046-3093 (part A).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_mental_trap.cpp, tests/test_events_53.py with a recording host against the original text of the same Case.
// Origins are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActMentalTrapState {};

// part A: game.bb:3046-3093.
template <class S, class H>
void ActMentalTrapAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const int StartX = env.startX, EndX = env.endX; // Int variables: 8 and 0 or 0 and 8

    if (s.FloorTimer(i) == 1) {                                                          // 3047
        if (s.PlayerFloor == i) {                                                        // 3048
            if (env.even) {                                                              // 3049
                s.CurrEnemy = h.CreateEnemy(0.5f, FloorY - 0.5f, -10.0f, h.TexMental()); // 3050
            } else {
                s.CurrEnemy = h.CreateEnemy(7.3f, FloorY - 0.5f, 2.7f, h.TexMental()); // 3052
            }
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3050)) {
                e->speed = 0.0f;
            }
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3054)) {
                // ORIGINAL-BUG(OB-017): Int fields, whole units
                e->playerlastx = core::blitz::ToInt(h.EntityX(s.collider)); // 3054
                e->playerlastz = core::blitz::ToInt(h.EntityZ(s.collider)); // 3055
                e->dorotation = 0;                                          // 3056
            }
            s.FloorTimer(i) = 2; // 3057
        }
    }
    if (s.FloorTimer(i) > 1) {                  // 3060
        s.DO_ANIMATION = true;                  // 3061
        if (s.PlayerFloor > i) {                // 3062
            if (s.enemies.Alive(s.CurrEnemy)) { // 3063
                FreeEnemy(s, h, s.CurrEnemy, 3064);
            }
            s.FloorTimer(i) = 0; // 3068
        }
        if (s.enemies.Alive(s.CurrEnemy)) { // 3070
            Enemy *e = s.enemies.Get(s.CurrEnemy);
            if (DistanceTo(s, h, *e) < 0.7f) { // 3071
                KillPlayer(s);                 // 3072
            }
            if (h.EntityVisible(e->obj, s.camera)) { // 3074
                e->dorotation = 1;                   // 3075
                e->speed = 0.02f;                    // 3076
                // 3077 `If (floortimer(i) = 2 And distance# < Distance2(...) < 1.5) Then
                // PlaySound(HorrorSFX(Rand(0,2)))`. ORIGINAL-BUG(OB-020): `distance# < D < 1.5` compares the Int 0 / 1
                // of the first test with 1.5, so the second operand of And is always True and the sound plays whenever
                // FloorTimer(i) = 2 (the author meant `distance# < D And D < 1.5`). Distance2 has no side effect, so it
                // is not evaluated.
                if (s.FloorTimer(i) == 2) {
                    h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]);
                }
                s.FloorTimer(i) = 3; // 3078
            } else {
                e->dorotation = 0; // 3080
                const float angle =
                    core::blitz::Atan2(-(static_cast<float>(e->playerlastx) - h.EntityX(e->collider)),
                                       static_cast<float>(e->playerlastz) - h.EntityZ(e->collider)); // 3081
                h.RotateEntity(e->collider, 0.0f, angle, 0.0f);                                      // 3082

                const float dx = static_cast<float>(e->playerlastx) - h.EntityX(e->collider); // 3084
                const float dz = static_cast<float>(e->playerlastz) - h.EntityZ(e->collider); // 3085
                const float distance = std::sqrt(dx * dx + dz * dz);                          // 3086
                if (distance < 0.2f) {                                                        // 3087
                    e->playerlastx = core::blitz::ToInt(h.EntityX(s.collider));               // 3088
                    e->playerlastz = core::blitz::ToInt(h.EntityZ(s.collider));               // 3089
                }
            }
        }
    }
}

void ActMentalTrapAll(GameContext &g, const FloorEnv &env);
} // namespace game
