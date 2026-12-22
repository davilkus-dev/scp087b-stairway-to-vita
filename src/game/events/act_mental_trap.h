#pragma once

// ACT_MENTAL_TRAP: M5 step 5.3. Original code: 3046-3093 (part A).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_mental_trap.cpp, tests/test_events_53.py with a recording host against the original text of the same Case.
// Origins are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks (the original has nothing beyond Globals and FloorTimer).
struct ActMentalTrapState {
    int stared = 0; // D-195: ticks it has been seen since it appeared
    int lost = 0;   // D-195: ticks spent at a place where it lost the player
};

// part A: game.bb:3046-3093.
template <class S, class H>
void ActMentalTrapAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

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
                // DEVIATION(D-182, OB-017): the original's Int fields rounded the position to whole units; a float here
                e->playerlastx = h.EntityX(s.collider); // 3054
                e->playerlastz = h.EntityZ(s.collider); // 3055
                e->dorotation = 0;                      // 3056
            }
            s.events.mental_trap.lost = 0;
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
                // DEVIATION(D-195): rebalanced, it first only stares (the count starts at the first sight), and is
                // slower; classic 0 ticks and 0.02
                if (s.FloorTimer(i) == 2) {
                    s.events.mental_trap.stared = 0;
                }
                ++s.events.mental_trap.stared;
                e->speed =
                    s.events.mental_trap.stared > s.balance.mentalTrapStare ? s.balance.mentalTrapSpeed : 0.0f; // 3076
                s.events.mental_trap.lost = 0;
                // 3077-3078. DEVIATION(D-181, OB-020): the original's `distance# < D < 1.5` is always True, so the
                // sting plays at the first sight, at any distance. We play it when the enemy is within 1.5. The draw
                // stays at the first sight (same RNG sequence) and is held in FloorTimer: 3..5 = sting 0..2 waiting, 6
                // = played. (A test at the first sight alone would lose the sting: the enemy stands still until it is
                // seen.)
                if (s.FloorTimer(i) == 2) {
                    s.FloorTimer(i) = 3 + h.Rand(0, 2);
                }
                if (s.FloorTimer(i) > 2 && s.FloorTimer(i) < 6 && DistanceTo(s, h, *e) < 1.5f) {
                    h.PlaySound(snd.HorrorSFX[s.FloorTimer(i) - 3]);
                    s.FloorTimer(i) = 6;
                }
            } else {
                e->dorotation = 0; // 3080
                const float angle = core::blitz::Atan2(-(e->playerlastx - h.EntityX(e->collider)),
                                                       e->playerlastz - h.EntityZ(e->collider)); // 3081
                h.RotateEntity(e->collider, 0.0f, angle, 0.0f);                                  // 3082

                const float dx = e->playerlastx - h.EntityX(e->collider); // 3084
                const float dz = e->playerlastz - h.EntityZ(e->collider); // 3085
                const float distance = std::sqrt(dx * dx + dz * dz);      // 3086
                if (distance < 0.2f && s.balance.mentalTrapGiveUp > 0) {
                    // DEVIATION(D-195): rebalanced, it gives up here instead of being sent after the player again
                    if (++s.events.mental_trap.lost >= s.balance.mentalTrapGiveUp) {
                        FreeEnemy(s, h, s.CurrEnemy, 3087);
                        s.FloorTimer(i) = 0;
                        s.events.mental_trap.lost = 0;
                    }
                } else if (distance < 0.2f) { // 3087
                    s.events.mental_trap.lost = 0;
                    e->playerlastx = h.EntityX(s.collider); // 3088
                    e->playerlastz = h.EntityZ(s.collider); // 3089
                }
            }
        }
    }
}

void ActMentalTrapAll(GameContext &g, const FloorEnv &env);
} // namespace game
