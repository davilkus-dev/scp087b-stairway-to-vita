#pragma once

// ACT_ELEVATOR_START (game.bb:2906-3001, part A) and ACT_ELEVATOR (5230-5301, part B) as function templates over a Host
// (events/event_common.h). M5 step 5.4. Every statement carries its game.bb line; the order of the statements is the
// original's (each `If` sees what the one before it did in the same tick).

#include "game/events/event_common.h"
#include "game/state.h"

namespace game::set_pieces {

// game.bb:2906-3001 Case ACT_ELEVATOR_START, part A: called for every floor i with FloorTimer(i) > 0. FloorY# is
// `env.floorY`.
template <class H> void ElevatorStartAll(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int i = env.floor;
    const float FloorY = env.floorY;
    int &FT = s.FloorTimer(i); // FloorTimer(i)

    if (s.PlayerFloor == i && FT == 1) { // 2907 If Playerfloor = i And FloorTimer(i) = 1 Then
        FT = 2;                          // 2908
        const scene::TextureId brick = h.LoadTexture("GFX\\brickwall.jpg"); // 2910
        h.ScaleTexture(brick, 2.0f, 1.0f);                                  // 2911
        s.door1 = h.CreateObject();                                         // 2912
        h.PositionEntity(s.door1, 6.3f, FloorY, -7.2f);                     // 2913
        h.EntityTexture(s.door1, brick);                                    // 2914
        h.EntityType(s.door1, hit_map);                                     // 2915
        h.ScaleEntity(s.door1, 0.5f, 1.0f, 0.1f);                           // 2916

        s.door2 = h.CreateObject();                     // 2918
        h.PositionEntity(s.door2, 4.3f, FloorY, -7.2f); // 2919
        h.EntityTexture(s.door2, brick);                // 2920
        h.EntityType(s.door2, hit_map);                 // 2921
        h.ScaleEntity(s.door2, 0.5f, 1.0f, 0.1f);       // 2922
    }
    if (FT == 2 && s.PlayerFloor == i) {                       // 2924
        if (c.D2(5.4f, h.EntityY(s.collider), -8.5f) < 0.4f) { // 2926
            FT = 3;                                            // 2927
            h.PlaySound(c.snd.StoneSFX);                       // 2928
            s.MUSIC_ON = false;                                // 2929
        }
    }

    if (FT > 2 && FT < 30) {                                                                  // 2934
        h.MoveEntity(s.door1, -0.0185f, 0.0f, 0.0f);                                          // 2935
        h.MoveEntity(s.door2, 0.0185f, 0.0f, 0.0f);                                           // 2936
        h.ChannelVolume(s.MusicChannel, static_cast<float>(30 - FT) / 30.0f);                 // 2937
        FT = FT + 1;                                                                          // 2938
        const float light = core::blitz::Min(1.0f, (35.0f - static_cast<float>(FT)) / 25.0f); // 2940
        const float v = static_cast<float>(c.Brightness) * light;
        h.AmbientLight(v, v, v); // 2941
    }

    if (FT >= 30) {            // 2944
        s.camshake = 0.0f;     // 2945
        s.AmbientTimer = 1000; // 2946
        if (FT == 31) {        // 2947 If FloorTimer(i) = 31 Then StopChannel(MusicChannel) : PlaySound(MusicElevator)
            h.StopChannel(s.MusicChannel);
            h.PlaySound(c.snd.MusicElevator);
        }
        if (FT > 90 && FT < 180) { // 2948
            s.camshake = 0.4f;     // 2949
        }
        if (FT > 179 && FT < 210) { // 2951
            s.camshake = 1.2f;      // 2952
        }
        if (FT > 209 && FT < 620) { // 2954
            s.camshake = 0.8f;      // 2955
        }
        if (FT > 619 && FT < 1800) { // 2957
            s.camshake = 0.4f;       // 2958
        }

        if (FT == 1900) {                                                                        // 2961
            h.EntityType(s.collider, hit_map);                                                   // 2962
            h.PositionEntity(s.collider, h.EntityX(s.collider), -250.8f, h.EntityZ(s.collider)); // 2963
            h.EntityType(s.collider, hit_player);                                                // 2964
            h.MoveEntity(s.collider, 0.0f, -0.5f, 0.0f);                                         // 2965
            const scene::TextureId brick = h.LoadTexture("GFX\\brickwall.jpg");                  // 2966
            h.ScaleTexture(brick, 2.0f, 1.0f);                                                   // 2967

            s.door1 = h.CreateObject();                      // 2969
            h.PositionEntity(s.door1, 6.3f, -250.9f, -7.2f); // 2970
            h.EntityTexture(s.door1, brick);                 // 2971
            h.EntityType(s.door1, hit_map);                  // 2972
            h.ScaleEntity(s.door1, 0.5f, 1.0f, 0.1f);        // 2973

            s.door2 = h.CreateObject();                      // 2975
            h.PositionEntity(s.door2, 4.3f, -250.9f, -7.2f); // 2976
            h.EntityTexture(s.door2, brick);                 // 2977
            h.EntityType(s.door2, hit_map);                  // 2978
            h.ScaleEntity(s.door2, 0.5f, 1.0f, 0.1f);        // 2979
            h.MoveEntity(s.door1, -0.4995f, 0.0f, 0.0f);     // 2980
            h.MoveEntity(s.door2, 0.4995f, 0.0f, 0.0f);      // 2981

            h.LoopSound(c.snd.AmbientCaveSFX);                  // 2983
            s.MusicChannel = h.PlaySound(c.snd.AmbientCaveSFX); // 2984
        }

        if (FT > 1900) {      // 2987
            if (FT == 1901) { // 2988
                h.PlaySound(c.snd.StoneSFX);
            }
            if (FT < 1960) {                                // 2989
                h.MoveEntity(s.door1, 0.009f, 0.0f, 0.0f);  // 2990
                h.MoveEntity(s.door2, -0.009f, 0.0f, 0.0f); // 2991
            }

            const float light = core::blitz::Min(1.0f, (static_cast<float>(FT) - 1860.0f) / 100.0f); // 2994
            const float v = static_cast<float>(c.Brightness) * light;
            h.AmbientLight(v, v, v); // 2995
            if (FT == 2000) {        // 2996
                FT = 0;
            }
        }

        // 2999 TurnEntity camera, Rnd(-camshake#,camshake#), Rnd(...), Rnd(...): the three draws run yaw, roll, pitch
        // (docs/PORTING_GUIDE.md 2b, the sites with three effect-bearing arguments after one plain one).
        const float cs = s.camshake;
        const float yaw = h.Rnd(-cs, cs);
        const float roll = h.Rnd(-cs, cs);
        const float pitch = h.Rnd(-cs, cs);
        h.TurnEntity(s.camera, pitch, yaw, roll);
        // 3000 DEVIATION(D-182, OB-042): the original also added 1 to the 0 just set (2996), so the event ended at 1,
        // "running", and started again (new doors, another ride) if the player climbed back to floor 92.
        if (FT != 0) {
            FT = FT + 1;
        }
    }
}

// game.bb:5230-5301 Case ACT_ELEVATOR, part B: the player's floor. `FloorTimer(PlayerFloor)`, FloorY#, StartX.
template <class H> void ElevatorPlayer(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int pf = s.PlayerFloor;
    const float FloorY = env.floorY;
    const float FloorZ = env.floorZ;
    // DEVIATION(D-182, OB-015): the original writes StartX + 3.5 beside StartX 0 (the odd floor's mirror of the even
    // floor's 4.5): + 3.0 beside 0.5 keeps the trigger and the mental in the middle of the alcove.
    const float startx = env.startX;
    int &FT = s.FloorTimer(pf);

    if (FT == 1) {                                         // 5231
        s.DO_ANIMATION = true;                             // 5232
        s.wall = h.CreateObject();                         // 5233
        h.ScaleEntity(s.wall, 0.5f, 1.0f, 0.5f);           // 5234
        if (env.even) {                                    // 5235 Floor(PlayerFloor/2.0)=Ceil(PlayerFloor/2.0)
            h.PositionEntity(s.wall, 3.5f, FloorY, -7.5f); // 5236
        } else {
            h.PositionEntity(s.wall, 4.5f, FloorY, 0.5f); // 5238
        }
        h.EntityTexture(s.wall, c.tex.brickwalltexture); // 5240
        h.EntityType(s.wall, hit_map);                   // 5241
        FT = 2;                                          // 5243
    }
    if (FT == 2) {      // 5245
        if (env.even) { // 5246
            // 5247 If Distance2(4.5,FloorY,-9) < 1.0 And (Not EntityInView(wall, camera)) Then
            if (c.D2(4.5f, FloorY, -9.0f) < 1.0f && !h.EntityInView(s.wall, s.camera)) {
                h.PositionEntity(s.wall, 4.3f, FloorY, -7.5f); // 5248
                h.PlaySound(c.snd.StoneSFX);                   // 5249
                FT = 3;                                        // 5250
            }
        } else {
            // 5253 If Distance2(startx+3.5,FloorY,2) < 1.0 And (Not EntityInView(wall, camera)) Then
            if (c.D2(startx + 3.0f, FloorY, 2.0f) < 1.0f && !h.EntityInView(s.wall, s.camera)) {
                h.PositionEntity(s.wall, 3.7f, FloorY, 0.5f); // 5254
                h.PlaySound(c.snd.StoneSFX);                  // 5255
                FT = 3;                                       // 5256
            }
        }
    }
    if (FT >= 3 && FT <= 80) { // 5260
        // 5261 AmbientLight Max(BRIGHTNESS-FloorTimer(PlayerFloor),30) x3
        const float v = core::blitz::Max(static_cast<float>(c.Brightness - FT), 30.0f);
        h.AmbientLight(v, v, v);
        FT = FT + 1; // 5262
    }
    if (FT > 80) {   // 5264
        FT = FT + 1; // 5265

        if (FT == 100) { // 5267
            h.PlaySound(c.snd.WaitSFX);
        }
        if (FT == 200) {                                                              // 5268
            s.CurrEnemy = h.CreateEnemy(startx, FloorY - 0.5f, FloorZ, c.tex.mental); // 5269
            SetSpeed(s.enemies.Get(s.CurrEnemy), 0.05f);                              // 5270
        }
        if (FT == 300) { // 5272 If FloorTimer(PlayerFloor) = 300 Then DO_ANIMATION = False : CurrEnemy\speed = 0.00
            s.DO_ANIMATION = false;
            SetSpeed(c.Need(s.CurrEnemy, "ACT_ELEVATOR 5272"), 0.0f);
        }
        if (FT == 400) {                            // 5273
            s.DO_ANIMATION = true;                  // 5274
            h.AmbientLight(255.0f, 255.0f, 255.0f); // 5275
            if (Enemy *e = c.Need(s.CurrEnemy, "ACT_ELEVATOR 5277")) {
                if (env.even) {                                                // 5276
                    h.PositionEntity(e->collider, 4.5f, FloorY - 0.5f, -7.5f); // 5277
                    h.PositionEntity(e->obj, 4.5f, FloorY - 0.5f, -7.5f);      // 5278
                } else {
                    h.PositionEntity(e->collider, startx + 3.0f, FloorY - 0.5f, 1.0f); // 5280
                    h.PositionEntity(e->obj, startx + 3.0f, FloorY - 0.5f, 1.0f);      // 5281
                }
            }
            h.PositionEntity(s.wall, 0.0f, 10.0f, 0.0f); // 5283
            SetSpeed(s.enemies.Get(s.CurrEnemy), 0.01f); // 5284
            h.PlaySound(c.snd.HorrorSFX[0]);             // 5285
        }
        if (FT == 470) { // 5287
            FT = 0;      // 5288
            const float v = static_cast<float>(c.Brightness);
            h.AmbientLight(v, v, v); // 5289
            if (c.Need(s.CurrEnemy, "ACT_ELEVATOR 5290") != nullptr) {
                h.DeleteEnemy(s.CurrEnemy, false); // 5290-5292
            }
        }

        if (c.E(s.CurrEnemy) != nullptr) { // 5295 If CurrEnemy <> Null Then
            const Enemy &e = *c.E(s.CurrEnemy);
            if (c.D2(h.EntityX(e.collider), h.EntityY(e.collider), h.EntityZ(e.collider)) < 0.8f) { // 5296
                KillAtLeast1(c);                                                                    // 5297
            }
        }
    }
}

} // namespace game::set_pieces
