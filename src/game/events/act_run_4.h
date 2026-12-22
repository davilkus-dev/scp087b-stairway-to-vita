#pragma once

// ACT_RUN_4: M5 step 5.3. Original code: 3180-3230 (part A), 4574-4582 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_run_4.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRun4State {};

// part A: game.bb:3180-3230.
template <class S, class H>
void ActRun4AllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1) { // 3181
        s.DO_ANIMATION = true;
        s.FloorTimer(i) = s.FloorTimer(i) + 1;

        int first_angle;
        if (env.even) {
            first_angle = 180;
        } else {
            first_angle = 0;
        }

        if (s.FloorTimer(i) > 100) { // 3191
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3192)) {
                if (DistanceTo(s, h, *e) < 1.4f) {
                    e->dorotation = 1;
                }
                if (DistanceTo(s, h, *e) < 0.8f) {
                    s.FloorTimer(i) = 451;
                    KillPlayer(s);
                    e->speed = 0.00f;
                }
            }
        }

        if (s.FloorTimer(i) == 254) { // 3200
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3200)) {
                e->dorotation = 1;
            }
        }

        if (s.FloorTimer(i) == 130) {
            h.PlaySound(snd.HorrorSFX[0]);
        }
        if (s.FloorTimer(i) == 100) { // 3205
            if (env.even) {
                s.CurrEnemy = h.CreateEnemy(static_cast<float>(StartX) - 0.3f, FloorY + 1.2f,
                                            FloorZ + s.balance.run4Start, h.TexMental());
            } else {
                s.CurrEnemy = h.CreateEnemy(static_cast<float>(StartX) + 0.3f, FloorY + 1.2f,
                                            FloorZ - s.balance.run4Start, h.TexMental());
            }
            if (Enemy *e = Obj(s, h, s.CurrEnemy, env.even ? 3207 : 3209)) {
                e->speed = s.balance.run4Speed; // DEVIATION(D-195): 0.035 is classic
                e->dorotation = 0;
                h.RotateEntity(e->collider, 0.0f, static_cast<float>(first_angle), 0.0f);
                if (DistanceTo(s, h, *e) < 2.0f) {
                    e->dorotation = 1;
                }
            }
        } else if (s.FloorTimer(i) == 130 || s.FloorTimer(i) == 260 || s.FloorTimer(i) == 380) { // the lights come on
            h.CameraFogRange(1.0f, 15.0f);
            AmbientBrightness(h);
        } else if (s.FloorTimer(i) == 170 || s.FloorTimer(i) == 300) { // the lights go out
            h.CameraFogRange(1.0f, 2.8f);
            AmbientDim(h);
        } else if (s.FloorTimer(i) == 450) {
            h.CameraFogRange(1.0f, 2.8f);
            AmbientBrightness(h);
            FreeEnemy(s, h, s.CurrEnemy, 3223); // 3223-3225
            s.FloorTimer(i) = 0;
        }
    }
}

// part B: game.bb:4574-4582.
template <class S, class H>
void ActRun4PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 4574+1
        if (Distance2(s, h, FloorX - 1.0f, FloorY, FloorZ) < 1.0f) {
            h.PlaySound(snd.HorrorSFX[1]);
            h.PlaySound(snd.FireOff);
            s.FloorTimer(PlayerFloor) = 2;
            AmbientDim(h); // AmbientLight Max(BRIGHTNESS-50,10) x 3
        }
    }
}

void ActRun4All(GameContext &g, const FloorEnv &env);
void ActRun4Player(GameContext &g, const FloorEnv &env);
} // namespace game
