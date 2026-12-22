#pragma once

// ACT_RANDOM_SOUND: M5 step 5.3. Original code: 4438-4465 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_random_sound.cpp, tests/test_events_53.py with a recording host against the original text of the same Case.
// Origins are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRandomSoundState {};

// part B: game.bb:4438-4465.
template <class S, class H>
void ActRandomSoundPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) > 0) {        // 4439
        if (s.FloorTimer(PlayerFloor) == 180) { // 4441
            // 4442-4452: the ElseIf conditions are evaluated in turn, so Rand(0,4) is drawn once per failed test
            if (h.Rand(0, 4) == 1) {
                h.PlaySound(snd.PDExplosionSFX);
            } else if (h.Rand(0, 4) == 1) {
                h.PlaySound(snd.MetalSFX);
                s.FloorTimer(PlayerFloor) = 1000;
            } else if (h.Rand(0, 4) == 1) {
                h.PlaySound(snd.YouAreBraveSFX);
            } else {
                h.PlaySound(snd.BehindSFX);
                s.BlurTimer = 200.0f;
            }
        }

        if (s.FloorTimer(PlayerFloor) >= 1000) { // 4455
            // 4456 TranslateEntity(collider, Rnd, Rnd, Rnd): the x86 back end draws the second argument first, the
            // third second and the first last (PORTING_GUIDE 2b), like the nine TurnEntity sites
            const float ty = h.Rnd(-0.005f, 0.005f);
            const float tz = h.Rnd(-0.005f, 0.005f);
            const float tx = h.Rnd(-0.005f, 0.005f);
            h.TranslateEntity(s.collider, tx, ty, tz);
            // 4457 TurnEntity(camera, Rnd(-1,1), Rnd(-1,1), Rnd(-1,1)): yaw, roll, pitch
            const float yaw = h.Rnd(-1.0f, 1.0f);
            const float roll = h.Rnd(-1.0f, 1.0f);
            const float pitch = h.Rnd(-1.0f, 1.0f);
            h.TurnEntity(s.camera, pitch, yaw, roll);

            if (s.FloorTimer(PlayerFloor) == 1080) { // 4459
                s.FloorTimer(PlayerFloor) = -1;
            }
        } else if (s.FloorTimer(PlayerFloor) == 180) { // 4460
            s.FloorTimer(PlayerFloor) = -1;
        }

        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4464
    }
}

void ActRandomSoundPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
