#pragma once

// ACT_BEHIND: M5 step 5.3. Original code: 5030-5060 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_behind.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActBehindState {};

// part B: game.bb:5030-5060.
template <class S, class H>
void ActBehindPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = true; // 5031
    // 5032: `FloorTimer = 1 And (Distance2(...) < 2.0 Or Distance2(...) < 2.0)`: And / Or never short-circuit, all
    // plain reads
    const bool nearA = Distance2(s, h, static_cast<float>(StartX) - 6.0f, FloorY - 0.5f, FloorZ - 2.0f) < 2.0f;
    const bool nearB = Distance2(s, h, static_cast<float>(StartX) + 6.0f, FloorY - 0.5f, FloorZ + 2.0f) < 2.0f;
    if (s.FloorTimer(PlayerFloor) == 1 && (nearA || nearB)) {
        if (env.even) { // 5033 parillinen
            s.CurrEnemy =
                h.CreateEnemy(static_cast<float>(StartX) - 2.5f, FloorY - 0.5f, FloorZ - 3.0f, h.TexTex173()); // 5034
        } else {
            s.CurrEnemy =
                h.CreateEnemy(static_cast<float>(StartX) + 2.5f, FloorY - 0.5f, FloorZ + 3.0f, h.TexTex173()); // 5036
        }
        h.PlaySound(snd.BehindSFX); // 5038
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5039)) {
            h.EntityFX(e->obj, 8); // 5039
            e->speed = 0.0f;       // 5040
        }
        s.FloorTimer(PlayerFloor) = 50; // 5041
    }
    if (s.FloorTimer(PlayerFloor) > 1) {                                                       // 5043
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;                             // 5044
        s.BlurTimer = core::blitz::Min(220.0f, static_cast<float>(s.FloorTimer(PlayerFloor))); // 5045
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5046)) {
            if (DistanceTo(s, h, *e) < 0.8f) { // 5046
                KillPlayer(s);                 // 5047
            }
            // 5049 And: both plain reads
            const bool inView = h.EntityInView(e->collider, s.camera);
            const bool visible = h.EntityVisible(e->collider, s.camera);
            if (inView && visible) {
                e->speed = 0.3f; // 5050
            }
        }
    }
    if (s.FloorTimer(PlayerFloor) == 600) { // 5053
        s.FloorTimer(PlayerFloor) = 0;      // 5054
        FreeEnemy(s, h, s.CurrEnemy, 5056); // 5056-5058
    }
}

void ActBehindPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
