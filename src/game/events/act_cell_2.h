#pragma once

// ACT_CELL_2: M5 step 5.3. Original code: 4777-4812 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_cell_2.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActCell2State {};

// part B: game.bb:4777-4812.
template <class S, class H>
void ActCell2PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = false; // first line of the Case
    if (s.FloorTimer(PlayerFloor) == 1) {
        if (env.even) {
            s.CurrEnemy = h.CreateEnemy(5.0f, FloorY - 0.5f, -10.5f, h.TexTex173()); // 4781
        } else {
            s.CurrEnemy = h.CreateEnemy(3.0f, FloorY - 0.5f, 3.5f, h.TexTex173()); // 4783
        }
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 4785)) {
            h.EntityFX(e->obj, 8);
            e->speed = 0.0f;
        }
        s.FloorTimer(PlayerFloor) = 2;
    } else {
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;
        if (Enemy *e = s.enemies.Get(s.CurrEnemy)) { // If CurrEnemy <> Null
            // `Abs(EntityX(camera)-EntityX(CurrEnemy\collider))<0.05 And Rand(300)=1`: And does not short-circuit, so
            // Rand(300) is drawn on every tick that gets here
            const bool sameX = std::fabs(h.EntityX(s.camera) - h.EntityX(e->collider)) < 0.05f;
            const bool lucky = h.Rand(300, 1) == 1;
            if (sameX && lucky) {
                if (s.FloorTimer(PlayerFloor) < 3000) { // 4794
                    if (e->speed == 0.0f) {             // 4795
                        h.PlaySound(snd.HorrorSFX[2]);
                    }
                    h.SetAnimTime(e->obj, 0.0f);
                    h.EntityType(e->collider, hit_map);
                    h.MoveEntity(e->collider, 0.0f, 0.0f, 1.25f);
                    h.EntityType(e->collider, hit_player);
                    s.FloorTimer(PlayerFloor) = 3000; // 4800
                }
            }
        }
        if (s.FloorTimer(PlayerFloor) % 610 == 5) { // (FloorTimer Mod 610) = 5
            if (env.even) {
                h.PositionEntity(s.SoundEmitter, static_cast<float>(StartX) - 4.5f, FloorY - 0.5f, FloorZ + 3.2f);
            } else {
                h.PositionEntity(s.SoundEmitter, static_cast<float>(StartX) + 4.5f, FloorY - 0.5f, FloorZ - 3.2f);
            }
            h.EmitSound(snd.BreathSFX, s.SoundEmitter);
        }
    }
}

void ActCell2Player(GameContext &g, const FloorEnv &env);
} // namespace game
