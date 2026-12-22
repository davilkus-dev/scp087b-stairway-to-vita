#pragma once

// ACT_173: M5 step 5.3. Original code: 3343-3389 (part A), 4601-4611 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_173.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct Act173State {};

// part A: game.bb:3343-3389.
template <class S, class H>
void Act173AllT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int i = env.floor; // `For i = 0 To flooramount-1`
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(i) > 1) {                 // 3344
        s.DO_ANIMATION = true;                 // 3345
        s.FloorTimer(i) = s.FloorTimer(i) + 1; // 3346

        if (Enemy *r = Obj(s, h, s.EnemyRedmist, 3348)) {
            const bool visible = h.EntityVisible(r->collider, s.camera); // 3348 (And: plain reads on both sides)
            if (visible && s.FloorTimer(i) > 150) {
                if (h.EntityInView(r->collider, s.camera)) { // 3349
                    r->speed = 0.0f;                         // 3350
                    if (s.FloorTimer(i) < 10000) {           // 3352
                        h.PlaySound(snd.HorrorSFX[2]);
                        s.FloorTimer(i) = 10001;
                    }
                } else {
                    r->speed = 0.05f; // 3354
                }
                if (DistanceTo(s, h, *r) < 0.8f) { // 3356
                    KillPlayer(s);                 // 3357
                    s.FloorTimer(i) = 0;           // 3359
                }
                // DEVIATION(D-195): the original's 2.3 is the classic column
                if (DistanceTo(s, h, *r) < s.balance.rushDistance173) { // 3361
                    r->speed = 0.1f;                                    // 3362
                }
            } else {
                r->speed = 0.0f; // 3365
            }
        }

        if (Enemy *r = Obj(s, h, s.EnemyRedmist, 3368)) {
            const float dist = DistanceTo(s, h, *r); // 3368

            if (dist < 13.0f && s.PlayerFloor < i + 1) { // 3370 (And: plain reads)
                // DEVIATION(D-181, OB-011): the original emits the 2D copies (DontlookSFX, DontlookSFXReverb) and
                // never plays the 3D ones loaded for this (585-586); we emit the 3D copies.
                if (!h.ChannelPlaying(s.SoundChannel)) { // 3371
                    s.SoundChannel = h.EmitSound(snd.SoundSFX, r->collider);
                }
                if (!h.ChannelPlaying(s.SoundChannelReverb)) { // 3372
                    s.SoundChannelReverb = h.EmitSound(snd.SoundSFXReverb, r->obj);
                }
                h.ChannelVolume(s.SoundChannel, core::blitz::Max(0.0f, 25.0f / (dist * dist)));       // 3373
                h.ChannelVolume(s.SoundChannelReverb, core::blitz::Max(0.2f, 0.01f * (dist * dist))); // 3374
                if (dist > 8.0f) {                                                                    // 3375
                    h.ChannelVolume(s.SoundChannelReverb,
                                    core::blitz::Max(0.0f, 0.01f * (dist * dist) - ((dist / 8.0f) - 1.0f))); // 3376
                }
            }
        }

        if (s.PlayerFloor > i) {                       // 3380
            if (s.enemies.Alive(s.EnemyRedmist)) {     // 3381
                FreeEnemy(s, h, s.EnemyRedmist, 3382); // 3382-3385
            }
            s.FloorTimer(i) = 0; // 3387
        }
    }
}

// part B: game.bb:4601-4611.
template <class S, class H>
void Act173PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 4602
        // DEVIATION(D-182, OB-015): the original writes StartX -/+ 1.8 beside StartX 8 / 0. 1.3 beside 7.5 / 0.5 keeps
        // the 173 where the original has it; 0.5 further out no player could pass it outside its 2.3 radius (3361).
        if (env.even) { // 4603 parillinen
            s.EnemyRedmist =
                h.CreateEnemy(static_cast<float>(StartX) - 1.3f, FloorY - 0.5f, FloorZ - 6.0f, h.TexTex173()); // 4604
        } else {
            s.EnemyRedmist =
                h.CreateEnemy(static_cast<float>(StartX) + 1.3f, FloorY - 0.5f, FloorZ + 6.0f, h.TexTex173()); // 4606
        }
        if (Enemy *r = Obj(s, h, s.EnemyRedmist, 4608)) {
            h.EntityFX(r->obj, 8); // 4608
            r->speed = 0.0f;       // 4609
        }
        s.FloorTimer(PlayerFloor) = 2; // 4610
    }
}

void Act173All(GameContext &g, const FloorEnv &env);
void Act173Player(GameContext &g, const FloorEnv &env);
} // namespace game
