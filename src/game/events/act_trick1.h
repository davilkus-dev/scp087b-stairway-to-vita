#pragma once

// ACT_TRICK1: M5 step 5.3. Original code: 4878-4901 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_trick1.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActTrick1State {};

// part B: game.bb:4878-4901.
template <class S, class H>
void ActTrick1PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const int StartX = env.startX, EndX = env.endX; // Int variables: 8 and 0 or 0 and 8

    // ORIGINAL-BUG(OB-022): the trigger spheres below (radius 0.25 at FloorY-0.5) leave a disc of radius 0.11 in the
    // plane
    if (s.FloorTimer(PlayerFloor) == 1) {
        if (env.even) { // parillinen
            if (Distance2(s, h, static_cast<float>(StartX) - 1.5f, FloorY - 0.5f, FloorZ - 5.0f) < 0.25f) {
                s.CurrEnemy =
                    h.CreateEnemy(static_cast<float>(StartX) - 1.5f, FloorY - 0.5f, FloorZ - 2.0f, h.TexTex173());
                if (Enemy *e = Obj(s, h, s.CurrEnemy, 4883)) {
                    e->speed = 0.01f;
                    h.EntityFX(e->obj, 8);
                }
                s.FloorTimer(PlayerFloor) = 2;
                h.PlaySound(snd.HorrorSFX[2]);
            }
        } else { // pariton
            if (Distance2(s, h, static_cast<float>(StartX) + 1.5f, FloorY - 0.5f, FloorZ + 5.0f) < 0.25f) {
                s.CurrEnemy =
                    h.CreateEnemy(static_cast<float>(StartX) + 1.5f, FloorY - 0.5f, FloorZ + 2.0f, h.TexTex173());
                if (Enemy *e = Obj(s, h, s.CurrEnemy, 4891)) {
                    e->speed = 0.01f;
                    h.EntityFX(e->obj, 8);
                }
                s.FloorTimer(PlayerFloor) = 2;
                h.PlaySound(snd.HorrorSFX[2]);
            }
        }
    } else {
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 4898)) {
            if (DistanceTo(s, h, *e) < 0.8f) {
                KillPlayer(s);
            }
        }
    }
}

void ActTrick1Player(GameContext &g, const FloorEnv &env);
} // namespace game
