#pragma once

// ACT_RUN_3: M5 step 5.3. Original code: 3287-3342 (part A), 4592-4600 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_run_3.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRun3State {};

// part A: game.bb:3287-3342.
template <class S, class H>
void ActRun3AllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1) { // 3288
        s.DO_ANIMATION = true;
        s.FloorTimer(i) = s.FloorTimer(i) + 1;

        int first_angle, second_angle, third_angle;
        if (env.even) {
            first_angle = 180;
            second_angle = -90;
            third_angle = 0;
        } else {
            first_angle = 0;
            second_angle = 90;
            third_angle = -180;
        }

        if (s.FloorTimer(i) > 100) { // 3302
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3303)) {
                if (DistanceTo(s, h, *e) < 0.8f) {
                    s.FloorTimer(i) = 451;
                    KillPlayer(s);
                    s.FloorTimer(i) = s.FloorTimer(i) - 1; // 3306
                }
            }
        }

        if (s.FloorTimer(i) == 300) { // 3310
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3310)) {
                e->dorotation = 1;
            }
        }
        if (s.FloorTimer(i) == 190) { // 3311
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3311)) {
                h.RotateEntity(e->collider, 0.0f, static_cast<float>(second_angle), 0.0f);
            }
        }
        if (s.FloorTimer(i) == 260) { // 3312
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 3312)) {
                h.RotateEntity(e->collider, 0.0f, static_cast<float>(third_angle), 0.0f);
            }
        }

        if (s.FloorTimer(i) == 130) {
            h.PlaySound(snd.HorrorSFX[0]);
        }
        if (s.FloorTimer(i) == 100) { // 3317
            if (env.even) {
                s.CurrEnemy =
                    h.CreateEnemy(static_cast<float>(StartX) - 3.2f, FloorY - 0.8f, FloorZ - 2.0f, h.TexMental());
            } else {
                s.CurrEnemy =
                    h.CreateEnemy(static_cast<float>(StartX) + 3.2f, FloorY - 0.8f, FloorZ + 2.0f, h.TexMental());
            }
            if (Enemy *e = Obj(s, h, s.CurrEnemy, env.even ? 3319 : 3321)) {
                e->speed = s.balance.run3Speed; // DEVIATION(D-195): 0.035 is classic
                e->dorotation = 0;
                h.RotateEntity(e->collider, 0.0f, static_cast<float>(first_angle), 0.0f);
                if (DistanceTo(s, h, *e) < 2.0f) {
                    e->dorotation = 1;
                }
            }
        } else if (s.FloorTimer(i) == 130 || s.FloorTimer(i) == 260 || s.FloorTimer(i) == 380) {
            h.CameraFogRange(1.0f, 15.0f);
            AmbientBrightness(h);
        } else if (s.FloorTimer(i) == 170 || s.FloorTimer(i) == 300) {
            h.CameraFogRange(1.0f, 2.8f);
            AmbientDim(h);
        } else if (s.FloorTimer(i) == 450) {
            h.CameraFogRange(1.0f, 2.8f);
            AmbientBrightness(h);
            FreeEnemy(s, h, s.CurrEnemy, 3335); // 3335-3337
            s.FloorTimer(i) = 0;
        }
    }
}

// part B: game.bb:4592-4600.
template <class S, class H>
void ActRun3PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 4592+1
        // `a < 1.0 Or b < 1.0`: Or does not short-circuit, both calls are plain reads
        const bool nearA = Distance2(s, h, static_cast<float>(StartX), FloorY, FloorZ - 5.0f) < 1.0f;
        const bool nearB = Distance2(s, h, static_cast<float>(StartX), FloorY, FloorZ + 5.0f) < 1.0f;
        if (nearA || nearB) {
            h.PlaySound(snd.HorrorSFX[1]);
            h.PlaySound(snd.FireOff);
            s.FloorTimer(PlayerFloor) = 2;
            AmbientDim(h); // AmbientLight Max(BRIGHTNESS-50,10) x 3
        }
    }
}

void ActRun3All(GameContext &g, const FloorEnv &env);
void ActRun3Player(GameContext &g, const FloorEnv &env);
} // namespace game
