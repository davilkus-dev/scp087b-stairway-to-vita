#pragma once

// ACT_LIGHT: M5 step 5.3. Original code: 3119-3130 (part A).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_light.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActLightState {};

// part A: game.bb:3119-3130.
template <class S, class H>
void ActLightAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (Distance2(s, h, FloorX, FloorY, FloorZ) < 3.0f && s.FloorTimer(i) == 1) { // 3120 (And: plain reads)
        s.FloorTimer(i) = 2;                                                      // 3121
    }
    if (s.FloorTimer(i) > 1) {                 // 3123
        s.FloorTimer(i) = s.FloorTimer(i) + 1; // 3124

        h.UpdateBlur(0.95f);          // 3126
        if (s.FloorTimer(i) == 100) { // 3127
            h.AmbientLight(0.0f, 0.0f, 0.0f);
            h.PlaySound(snd.FireOff);
            s.BlurTimer = 200.0f;
        }
        if (s.FloorTimer(i) == 290) { // 3128
            h.PlaySound(snd.FireOn);
        }
        if (s.FloorTimer(i) == 340) { // 3129
            AmbientBrightness(h);
            s.FloorTimer(i) = 0;
        }
    }
}

void ActLightAll(GameContext &g, const FloorEnv &env);
} // namespace game
