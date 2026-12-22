#pragma once

// ACT_RUN: M5 step 5.3. Original code: 3131-3179 (part A), 4565-4573 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_run.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRunState {};

// part A: game.bb:3131-3179.
template <class S, class H>
void ActRunAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1) {                 // 3132
        s.DO_ANIMATION = true;                 // 3133
        s.FloorTimer(i) = s.FloorTimer(i) + 1; // 3134
        h.ChannelVolume(s.MusicChannel, 0.5f); // 3135

        int first_angle; // an implicit Int variable
        if (env.even) {
            first_angle = -90; // 3138
        } else {
            first_angle = 90; // 3140
        }

        if (s.FloorTimer(i) > 100) { // 3143
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3144)) {
                if (DistanceTo(s, h, *e) < 1.4f) { // 3144
                    e->dorotation = 1;
                }
                if (DistanceTo(s, h, *e) < 0.8f) { // 3145
                    s.FloorTimer(i) = 451;         // 3146
                    KillPlayer(s);                 // 3147
                    e->speed = 0.00f;              // 3148
                }
            }
        }

        if (s.FloorTimer(i) == 314) { // 3152
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3152)) {
                e->dorotation = 1;
            }
        }

        if (s.FloorTimer(i) == 130) { // 3154
            h.PlaySound(snd.HorrorSFX[0]);
        }
        if (s.FloorTimer(i) == 100) { // 3157
            // DEVIATION(D-195): rebalanced, it stands at the other end of the hall when the player is close to EndX
            // (and faces the other way), and it is slower
            const bool farEnd =
                s.balance.runFarEnd > 0.0f && Distance2(s, h, EndX, FloorY - 0.5f, FloorZ) < s.balance.runFarEnd;
            if (farEnd) {
                first_angle = -first_angle;
            }
            s.CurrEnemy = h.CreateEnemy(farEnd ? StartX : EndX, FloorY - 0.5f, FloorZ, h.TexMental()); // 3158
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3158)) {
                e->speed = s.balance.runSpeed;
                e->dorotation = 0;                                                        // 3159
                h.RotateEntity(e->collider, 0.0f, static_cast<float>(first_angle), 0.0f); // 3160
                if (DistanceTo(s, h, *e) < 2.0f) {                                        // 3161
                    e->dorotation = 1;
                }
            }
        } else if (s.FloorTimer(i) == 130 || s.FloorTimer(i) == 260 ||
                   s.FloorTimer(i) == 380) { // 3162 the lights come on
            h.CameraFogRange(1.0f, 15.0f);
            AmbientBrightness(h);
        } else if (s.FloorTimer(i) == 170 || s.FloorTimer(i) == 300) { // 3165 the lights go out
            h.CameraFogRange(1.0f, 2.8f);
            AmbientDim(h);
        } else if (s.FloorTimer(i) == 450) { // 3168
            h.ChannelVolume(s.MusicChannel, 1.0f);
            h.CameraFogRange(1.0f, 2.8f);
            AmbientBrightness(h);
            FreeEnemy(s, h, s.CurrEnemy, 3172); // 3172-3174
            s.FloorTimer(i) = 0;                // 3176
        }
    }
}

// part B: game.bb:4565-4573.
template <class S, class H>
void ActRunPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 4565+1
        if (Distance2(s, h, FloorX - 1.0f, FloorY, FloorZ) < 1.0f) {
            h.PlaySound(snd.HorrorSFX[1]);
            h.PlaySound(snd.FireOff);
            s.FloorTimer(PlayerFloor) = 2;
            AmbientDim(h); // AmbientLight Max(BRIGHTNESS-50,10) x 3
        }
    }
}

void ActRunAll(GameContext &g, const FloorEnv &env);
void ActRunPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
