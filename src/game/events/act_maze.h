#pragma once

// ACT_MAZE: M5 step 5.3. Original code: 5193-5229 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_maze.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActMazeState {};

// part B: game.bb:5193-5229.
template <class S, class H>
void ActMazePlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = true;                                                            // 5194
    if (s.FloorTimer(PlayerFloor) == 1) {                                             // 5195
        if (env.even) {                                                               // 5196
            s.CurrEnemy = h.CreateEnemy(10.5f, FloorY - 0.5f, -17.5f, h.TexMental()); // 5197
        } else {
            s.CurrEnemy = h.CreateEnemy(-2.5f, FloorY - 0.5f, 11.5f, h.TexMental()); // 5199
        }
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5201)) {
            e->speed = 0.02f; // 5201
        }
        s.FloorTimer(PlayerFloor) = 2; // 5202
    }
    // 5204: `FloorTimer = 2 And EntityInView(CurrEnemy\collider, camera) And Distance2(...) < 3.0`: And does not
    // short-circuit and all three are plain reads, so the enemy is looked at on every tick
    if (Enemy *e = Obj(s, h, s.CurrEnemy, 5204)) {
        const bool inView = h.EntityInView(e->collider, s.camera);
        if (s.FloorTimer(PlayerFloor) == 2 && inView && DistanceTo(s, h, *e) < 3.0f) {
            h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)]); // 5205
            s.FloorTimer(PlayerFloor) = 3;            // 5206
        }
    }

    if (env.even) {                                                 // 5209
        if (Distance2(s, h, 10.5f, FloorY - 0.5f, -17.5f) < 1.0f) { // 5210
            s.FloorTimer(PlayerFloor) = 0;                          // 5211
            FreeEnemy(s, h, s.CurrEnemy, 5212);                     // 5212-5214
        }
    } else {
        if (Distance2(s, h, -2.5f, FloorY - 0.5f, 11.5f) < 1.0f) { // 5217
            s.FloorTimer(PlayerFloor) = 0;                         // 5218
            FreeEnemy(s, h, s.CurrEnemy, 5219);                    // 5219-5221
        }
    }

    if (Enemy *e = s.enemies.Get(s.CurrEnemy)) { // 5225 If CurrEnemy<>Null
        if (DistanceTo(s, h, *e) < 0.8f) {       // 5226
            KillPlayer(s);                       // 5227
        }
    }
}

void ActMazePlayer(GameContext &g, const FloorEnv &env);
} // namespace game
