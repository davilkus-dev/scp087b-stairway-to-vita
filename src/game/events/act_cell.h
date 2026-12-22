#pragma once

// ACT_CELL: M5 step 5.3. Original code: 4734-4776 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_cell.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActCellState {};

// part B: game.bb:4734-4776.
template <class S, class H>
void ActCellPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    s.DO_ANIMATION = false; // first line of the Case
    if (s.FloorTimer(PlayerFloor) == 1) {
        // DEVIATION(D-182, OB-015): the offsets were 4.5 beside StartX 8 / 0: 4.0 beside 7.5 / 0.5 keeps the 173 where
        // the original puts it, behind the middle of its barred window (here and at the breathing below).
        if (env.even) {
            s.CurrEnemy = h.CreateEnemy(StartX - 4.0f, FloorY - 0.5f, FloorZ + 3.2f, h.TexTex173());
        } else {
            s.CurrEnemy = h.CreateEnemy(StartX + 4.0f, FloorY - 0.5f, FloorZ - 3.2f, h.TexTex173());
        }
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 4742)) {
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
                if (s.FloorTimer(PlayerFloor) > 3000) { // 4751
                    s.DO_ANIMATION = true;
                    h.EntityType(e->collider, hit_map);
                    h.MoveEntity(e->collider, 0.0f, 0.0f, 0.75f);
                    h.EntityType(e->collider, hit_player);
                    e->speed = 0.02f;
                    KillPlayer(s); // 4757
                } else {
                    if (e->speed == 0.0f) { // 4759
                        h.PlaySound(snd.HorrorSFX[2]);
                    }
                    h.SetAnimTime(e->obj, 0.0f);
                    h.EntityType(e->collider, hit_map);
                    h.MoveEntity(e->collider, 0.0f, 0.0f, 1.75f);
                    h.EntityType(e->collider, hit_player);
                    s.FloorTimer(PlayerFloor) = 3000; // 4764
                }
            }
        }
        if (s.FloorTimer(PlayerFloor) % 610 == 5) { // (FloorTimer Mod 610) = 5
            if (env.even) {
                h.PositionEntity(s.SoundEmitter, StartX - 4.0f, FloorY - 0.5f, FloorZ + 3.2f);
            } else {
                h.PositionEntity(s.SoundEmitter, StartX + 4.0f, FloorY - 0.5f, FloorZ - 3.2f);
            }
            h.EmitSound(snd.BreathSFX, s.SoundEmitter);
        }
    }
}

void ActCellPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
