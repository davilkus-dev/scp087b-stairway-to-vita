#pragma once

// ACT_BROKENROOM: M5 step 5.3. Original code: 3436-3450 (part A), 5172-5192 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_brokenroom.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActBrokenRoomState {};

// part A: game.bb:3436-3450.
template <class S, class H>
void ActBrokenRoomAllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1 && (s.PlayerFloor == i || s.PlayerFloor + 1 == i)) { // 3437
        if (Enemy *e = s.enemies.Get(s.CurrEnemy)) {                             // 3438 If CurrEnemy <> Null
            if (h.EntityInView(e->obj, s.camera)) {                              // 3439
                s.FloorTimer(i) = s.FloorTimer(i) + 1;                           // 3440

                if (s.FloorTimer(i) == 10) {            // 3442
                    FreeEnemy(s, h, s.CurrEnemy, 3443); // 3443-3445
                    s.FloorTimer(i) = 3;                // 3446
                }
            }
        }
    }
}

// part B: game.bb:5172-5192.
template <class S, class H>
void ActBrokenRoomPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {                         // 5173
        s.Radio = h.LoadRadio();                                  // 5174 LoadMesh("GFX\map\radio.x")
        s.SoundChannel = h.EmitSound(snd.RadioMusic, s.Radio);    // 5175
        h.ScaleEntity(s.Radio, 1.0f, 1.0f, 1.0f);                 // 5176
        h.PositionEntity(s.Radio, -1.15f, FloorY - 0.5f, -18.8f); // 5177
        h.EntityType(s.Radio, hit_map);                           // 5178
        h.RotateEntity(s.Radio, 0.0f, 60.0f, 0.0f);               // 5179
        s.FloorTimer(PlayerFloor) = 2;                            // 5180
    }
    if (s.FloorTimer(PlayerFloor) > 1) { // 5182
        s.DO_ANIMATION = false;          // 5183
        h.ChannelVolume(s.SoundChannel,
                        core::blitz::Max(0.0f, 1.0f - (Distance2(s, h, h.EntityX(s.Radio), h.EntityY(s.Radio),
                                                                 h.EntityZ(s.Radio)) /
                                                       8.0f))); // 5184

        // 5186 `Distance2(...) < 1.5 And FloorTimer = 2`: plain reads
        if (Distance2(s, h, h.EntityX(s.Radio), h.EntityY(s.Radio), h.EntityZ(s.Radio)) < 1.5f &&
            s.FloorTimer(PlayerFloor) == 2) {
            s.CurrEnemy = h.CreateEnemy(3.0f, FloorY + 0.8f, -18.5f, h.TexTex173()); // 5187
            if (Enemy *e = Obj(s, h, s.CurrEnemy, 5188)) {
                h.EntityFX(e->obj, 8); // 5188
                e->speed = 0.0f;       // 5189
            }
            s.FloorTimer(PlayerFloor) = 3; // 5190
        }
    }
}

void ActBrokenRoomAll(GameContext &g, const FloorEnv &env);
void ActBrokenRoomPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
