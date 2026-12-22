#pragma once

// ACT_ATTENTION: M5 step 5.3. Original code: 3002-3045 (part A).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_attention.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks: the mental it made, which the rebalanced column takes away again (D-195).
struct ActAttentionState {
    int enemy = -1;
};

// part A: game.bb:3002-3045.
template <class S, class H>
void ActAttentionAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) == 1) {   // 3003
        if (s.PlayerFloor == i) { // 3004
            // 3005-3009: the two branches of `If Floor(i/2.0)=Ceil(i/2.0)` are the same line
            s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexMental());
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3006)) {
                e->speed = 0.013f;
            }
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3010)) {
                // DEVIATION(D-182, OB-017): the original's Int fields rounded the position to whole units; a float here
                e->playerlastx = h.EntityX(s.collider); // 3010
                e->playerlastz = h.EntityZ(s.collider); // 3011
                e->dorotation = 0;                      // 3012
            }
            s.events.attention.enemy = s.CurrEnemy;
            s.FloorTimer(i) = 2; // 3013
        }
    }
    // DEVIATION(D-195): rebalanced, the mental leaves after a while and the way is free (0, classic: never). The
    // FloorTimer, 2 for ever in the original, counts the time.
    if (s.FloorTimer(i) > 1 && s.balance.attentionStay > 0) {
        s.FloorTimer(i) = s.FloorTimer(i) + 1;
        if (s.FloorTimer(i) >= s.balance.attentionStay) {
            if (s.enemies.Alive(s.events.attention.enemy)) {
                FreeEnemy(s, h, s.events.attention.enemy, 3019);
            }
            s.FloorTimer(i) = 0;
        }
    }
    if (s.FloorTimer(i) > 1) {                  // 3016
        if (s.PlayerFloor > i) {                // 3017
            if (s.enemies.Alive(s.CurrEnemy)) { // 3018
                FreeEnemy(s, h, s.CurrEnemy, 3019);
            }
            s.FloorTimer(i) = 0; // 3023
        }
        if (s.enemies.Alive(s.CurrEnemy)) { // 3025
            Enemy *e = s.enemies.Get(s.CurrEnemy);
            if (DistanceTo(s, h, *e) < 0.7f) { // 3026
                KillPlayer(s);                 // 3027
            }
            if (h.EntityVisible(e->obj, s.camera)) { // 3029
                e->dorotation = 1;
            } else {
                e->dorotation = 0; // 3032
                const float angle = core::blitz::Atan2(-(e->playerlastx - h.EntityX(e->collider)),
                                                       e->playerlastz - h.EntityZ(e->collider)); // 3033
                h.RotateEntity(e->collider, 0.0f, angle, 0.0f);                                  // 3034

                const float dx = e->playerlastx - h.EntityX(e->collider); // 3036
                const float dz = e->playerlastz - h.EntityZ(e->collider); // 3037
                const float distance = std::sqrt(dx * dx + dz * dz);      // 3038
                if (distance < 0.2f) {                                    // 3039
                    e->playerlastx = h.EntityX(s.collider);               // 3040
                    e->playerlastz = h.EntityZ(s.collider);               // 3041
                }
            }
        }
    }
}

void ActAttentionAll(GameContext &g, const FloorEnv &env);
} // namespace game
