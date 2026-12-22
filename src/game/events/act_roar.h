#pragma once

// ACT_ROAR: M5 step 5.3. Original code: 4987-5002 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_roar.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRoarState {};

// part B: game.bb:4987-5002.
template <class S, class H>
void ActRoarPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {                                    // 4988
        if (Distance2(s, h, EndX, FloorY, FloorZ) < 6.0f) {                  // 4989
            h.PositionEntity(s.SoundEmitter, FloorX, FloorY - 3.0f, FloorZ); // 4990
            h.EmitSound(snd.RoarSFX, s.SoundEmitter);                        // 4991
            s.FloorTimer(PlayerFloor) = 51;                                  // 4992
        }
    } else {                                                       // 4994
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4995
        if (s.FloorTimer(PlayerFloor) < 370) {                     // 4996
            // 4997 TranslateEntity(collider, Rnd(-0.005,0.005) x3): y, z, x are drawn in this order (PORTING_GUIDE 2b)
            const float ty = h.Rnd(-0.005f, 0.005f);
            const float tz = h.Rnd(-0.005f, 0.005f);
            const float tx = h.Rnd(-0.005f, 0.005f);
            h.TranslateEntity(s.collider, tx, ty, tz);
            // 4998 TurnEntity(camera, Rnd(-1,1) x3): yaw, roll, pitch
            const float yaw = h.Rnd(-1.0f, 1.0f);
            const float roll = h.Rnd(-1.0f, 1.0f);
            const float pitch = h.Rnd(-1.0f, 1.0f);
            h.TurnEntity(s.camera, pitch, yaw, roll);
        } else {
            s.FloorTimer(PlayerFloor) = 0; // 5000
        }
    }
}

void ActRoarPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
