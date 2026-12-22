#pragma once

// ACT_LIGHTS: M5 step 5.3. Original code: 3094-3118 (part A), 4530-4538 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_lights.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActLightsState {};

// part A: game.bb:3094-3118.
template <class S, class H>
void ActLightsAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1) {                 // 3095
        s.DO_ANIMATION = true;                 // 3096
        s.FloorTimer(i) = s.FloorTimer(i) + 1; // 3097
        h.ChannelVolume(s.MusicChannel, 0.5f); // 3098

        if (s.FloorTimer(i) > 100) { // 3100
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3101)) {
                if (DistanceTo(s, h, *e) < 0.8f) { // 3101
                    KillPlayer(s);                 // 3102
                }
            }
        }

        if (s.FloorTimer(i) == 100) { // 3106
            // DEVIATION(D-195): rebalanced, it stands at the other end of the hall when the player is close to EndX
            const bool farEnd =
                s.balance.lightsFarEnd > 0.0f && Distance2(s, h, EndX, FloorY - 0.5f, FloorZ) < s.balance.lightsFarEnd;
            s.CurrEnemy = h.CreateEnemy(farEnd ? StartX : EndX, FloorY - 0.5f, FloorZ, h.TexMental());
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3106)) {
                e->speed = 0.013f;
            }
        }
        if (s.FloorTimer(i) == 210) { // 3107
            h.PlaySound(snd.FireOn);
        }
        if (s.FloorTimer(i) == 250) { // 3108
            AmbientBrightness(h);
        }
        if (s.FloorTimer(i) == 320) { // 3109
            h.PlaySound(snd.HorrorSFX[2]);
        }
        if (s.FloorTimer(i) == 500) {              // 3110
            h.ChannelVolume(s.MusicChannel, 1.0f); // 3111
            FreeEnemy(s, h, s.CurrEnemy, 3112);    // 3112-3114
            s.FloorTimer(i) = 0;                   // 3116
        }
    }
}

// part B: game.bb:4530-4538.
template <class S, class H>
void ActLightsPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {                                                          // 4531
        if (Distance2(s, h, FloorX, FloorY, FloorZ) < 1.0f) {                                      // 4532
            h.PlaySound(snd.HorrorSFX[1]);                                                         // 4533
            h.PlaySound(snd.FireOff);                                                              // 4534
            s.FloorTimer(PlayerFloor) = 2;                                                         // 4535
            const float dark = core::blitz::Max(static_cast<float>(h.Brightness()) * 0.25f, 0.0f); // 4536
            h.AmbientLight(dark, dark, dark);
        }
    }
}

void ActLightsAll(GameContext &g, const FloorEnv &env);
void ActLightsPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
