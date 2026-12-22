#pragma once

// ACT_173_2 (game.bb:3390-3435 part A, 4612-4672 part B), ACT_BIGSTAIRSROOM (3451-3500), ACT_TRANSITION (3590-3673),
// ACT_ILLUSIONS (3674-3748) and ACT_ILLUSIONS_2 (3749-3822) as function templates over a Host (events/event_common.h).
// M5 step 5.4. Every statement carries its game.bb line; the order of the statements is the original's.

#include "game/animate2.h"
#include "game/events/event_common.h"
#include "game/state.h"

namespace game::set_pieces {

// game.bb:3390-3435 Case ACT_173_2, part A: every floor i with FloorTimer(i) > 0.
template <class H> void Act173_2All(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int i = env.floor;
    int &FT = s.FloorTimer(i);

    if (FT > 1) {              // 3391
        s.DO_ANIMATION = true; // 3392
        Enemy *red = c.Need(s.EnemyRedmist, "ACT_173_2 3394");
        if (red == nullptr) {
            return; // the original stops here ("Object does not exist")
        }

        if (h.EntityVisible(red->collider, s.camera)) {                       // 3394
            if (h.EntityInView(red->collider, s.camera)) {                    // 3395
                red->speed = 0.0f;                                            // 3396
                Animate2(h, red->obj, h.AnimTime(red->obj), 206, 250, 0.05f); // 3397
                if (FT == 2) { // 3398 If FloorTimer(i)=2 Then PlaySound(HorrorSFX(2)) : FloorTimer(i)=3
                    h.PlaySound(c.snd.HorrorSFX[2]);
                    FT = 3;
                }
            } else {
                red->speed = 0.05f; // 3400
            }
            if (c.D2Of(red->collider) < 0.8f) { // 3402
                KillAtLeast1(c);                // 3403
                FT = 0;                         // 3405
            }
            // DEVIATION(D-195): the original's 1.9 is the classic column
            if (c.D2Of(red->collider) < s.balance.rushDistance173_2) { // 3407
                red->speed = 0.1f;                                     // 3408
            }
        } else {
            red->speed = 0.0f; // 3411
        }

        const float dist = c.D2Of(red->collider); // 3414 dist# = Distance2(...)

        if (dist < 13.0f && s.PlayerFloor < i + 1) { // 3416
            // DEVIATION(D-181, OB-011): the original emits the 2D copies (DontlookSFX, DontlookSFXReverb) and never
            // plays the 3D ones loaded for this (585-586); we emit the 3D copies.
            if (!h.ChannelPlaying(
                    s.SoundChannel)) { // 3417 If Not ChannelPlaying(SoundChannel) Then SoundChannel = EmitSound(...)
                s.SoundChannel = h.EmitSound(c.snd.SoundSFX, red->collider);
            }
            if (!h.ChannelPlaying(s.SoundChannelReverb)) { // 3418
                s.SoundChannelReverb = h.EmitSound(c.snd.SoundSFXReverb, red->obj);
            }
            h.ChannelVolume(s.SoundChannel, core::blitz::Max(0.0f, 25.0f / (dist * dist)));       // 3419
            h.ChannelVolume(s.SoundChannelReverb, core::blitz::Max(0.2f, 0.01f * (dist * dist))); // 3420
            if (dist > 8.0f) {                                                                    // 3421
                h.ChannelVolume(s.SoundChannelReverb,
                                core::blitz::Max(0.0f, 0.01f * (dist * dist) - ((dist / 8.0f) - 1.0f))); // 3422
            }
        }

        if (s.PlayerFloor > i) {                      // 3426
            if (c.E(s.EnemyRedmist) != nullptr) {     // 3427 If EnemyRedmist <> Null Then
                h.DeleteEnemy(s.EnemyRedmist, false); // 3428-3431
            }
            FT = 0; // 3433
        }
    }
}

// game.bb:4612-4672 Case ACT_173_2, part B: the player's floor.
template <class H> void Act173_2Player(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int pf = s.PlayerFloor;
    const float FloorY = env.floorY;
    int &FT = s.FloorTimer(pf);

    if (FT == 1) {      // 4613
        if (env.even) { // 4614 Floor(PlayerFloor/2.0)=Ceil(PlayerFloor/2.0)
            s.EnemyRedmist = h.CreateEnemy(2.5f, FloorY - 0.5f, -12.5f, c.tex.tex173); // 4615
        } else {
            s.EnemyRedmist = h.CreateEnemy(5.5f, FloorY - 0.5f, 5.55f, c.tex.tex173); // 4617
        }
        if (Enemy *red = c.Need(s.EnemyRedmist, "ACT_173_2 4619")) {
            h.EntityFX(red->obj, 8); // 4619
            red->speed = 0.0f;       // 4620
        }

        s.door = h.CreateObject();                         // 4622
        if (env.even) {                                    // 4623
            h.PositionEntity(s.door, 0.0f, FloorY, -9.0f); // 4624
        } else {
            h.PositionEntity(s.door, 8.0f, FloorY, 2.0f); // 4626
        }
        h.EntityTexture(s.door, c.tex.brickwalltexture); // 4628
        h.EntityType(s.door, hit_map);                   // 4629
        h.ScaleEntity(s.door, 1.0f, 1.0f, 1.0f);         // 4630

        s.btn1 = h.CreateObject();                                 // 4632
        h.ScaleEntity(s.btn1, 0.1f, 0.1f, 0.1f);                   // 4633
        if (env.even) {                                            // 4634
            h.PositionEntity(s.btn1, 2.5f, FloorY + 0.3f, -14.9f); // 4635
        } else {
            h.PositionEntity(s.btn1, 5.2f, FloorY + 0.3f, 7.9f); // 4637
        }
        h.EntityTexture(s.btn1, h.LoadTexture("GFX\\sign.jpg")); // 4639
        h.EntityType(s.btn1, hit_map);                           // 4640

        FT = 2; // 4642
    }

    if (FT == 3) { // 4645 Button1 click
        // 4647 If Distance2(EntityX(btn1), EntityY(btn1), EntityZ(btn1)) < 1.6 And MouseDown(1) And EntityInView(btn1,
        // camera)
        if (c.D2Of(s.btn1) < 1.6f && h.MouseDown1() && h.EntityInView(s.btn1, s.camera)) {
            h.EmitSound(c.snd.StoneSFX, s.btn1); // 4648
            FT = 4;                              // 4649
        }
    }

    if (FT > 3 && FT < 62) {                           // 4653 Button1 move
        if (env.even) {                                // 4654
            h.MoveEntity(s.btn1, 0.0f, 0.0f, -0.002f); // 4655
        } else {
            h.MoveEntity(s.btn1, 0.0f, 0.0f, 0.002f); // 4657
        }
        FT = FT + 1; // 4659
    }

    if (FT == 62) {                               // 4662 Button1 end of move
        h.EmitSound(c.snd.AmbientSFX[1], s.door); // 4663
        h.EmitSound(c.snd.AmbientSFX[9], s.door); // 4664
        FT = 100;                                 // 4665
    }

    if (FT >= 100 && FT <= 200) {                 // 4668
        h.MoveEntity(s.door, 0.0f, 0.016f, 0.0f); // 4669
        FT = FT + 1;                              // 4670
    }
}

// game.bb:3451-3500 Case ACT_BIGSTAIRSROOM, part A.
template <class H> void BigStairsRoomAll(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int i = env.floor;
    const float FloorY = env.floorY;
    int &FT = s.FloorTimer(i);

    if (FT == 1) {                                                  // 3452
        s.DO_ANIMATION = true;                                      // 3453
        s.door2 = h.CreateObject();                                 // 3454
        if (env.even) {                                             // 3455
            h.PositionEntity(s.door2, 0.0f, FloorY + 1.0f, -19.0f); // 3456
        } else {
            h.PositionEntity(s.door2, 8.0f, FloorY, 2.0f); // 3458
        }
        h.EntityTexture(s.door2, c.tex.brickwalltexture); // 3460
        h.EntityType(s.door2, hit_map);                   // 3461
        h.ScaleEntity(s.door2, 1.0f, 1.0f, 1.0f);         // 3462

        s.btn3 = h.CreateObject();                                   // 3464
        h.ScaleEntity(s.btn3, 0.1f, 0.1f, 0.1f);                     // 3465
        if (env.even) {                                              // 3466
            h.PositionEntity(s.btn3, -1.95f, FloorY + 1.0f, -11.8f); // 3467
        } else {
            h.PositionEntity(s.btn3, 5.2f, FloorY + 0.3f, 7.9f); // 3469
        }
        h.EntityTexture(s.btn3, h.LoadTexture("GFX\\sign.jpg")); // 3471
        h.EntityType(s.btn3, hit_map);                           // 3472
        FT = 2;                                                  // 3473
    }
    // 3475 If FloorTimer(i) = 2 And MouseDown(1) And Distance2(EntityX(btn3),EntityY(btn3),EntityZ(btn3))<1.0 Then
    if (FT == 2 && h.MouseDown1() && c.D2Of(s.btn3) < 1.0f) {
        FT = 3;                                                                 // 3476
        h.EmitSound(c.snd.StoneSFX, s.btn3);                                    // 3477
        h.MoveEntity(s.door2, 0.0f, 1.6f, 0.0f);                                // 3478
        s.CurrEnemy = h.CreateEnemy(4.0f, FloorY + 1.0f, -11.0f, c.tex.mental); // 3479
        SetSpeed(s.enemies.Get(s.CurrEnemy), 0.013f);                           // 3480
        h.PlaySound(c.snd.HorrorSFX[3]);                                        // 3481
    }
    if (FT > 2 && FT < 60) {                       // 3483
        h.MoveEntity(s.btn3, -0.001f, 0.0f, 0.0f); // 3484
    }
    if (FT > 2) {              // 3486
        s.DO_ANIMATION = true; // 3487
        if (Enemy *e = c.Need(s.CurrEnemy, "ACT_BIGSTAIRSROOM 3488")) {
            if (c.D2Of(e->collider) < 0.8f) { // 3488
                KillAtLeast1(c);              // 3489
            }
        }
        FT = FT + 1; // 3491
    }
    if (FT == s.balance.bigStairsHunt) { // 3493, DEVIATION(D-195): 500 is classic
        if (c.Need(s.CurrEnemy, "ACT_BIGSTAIRSROOM 3494") != nullptr) {
            h.DeleteEnemy(s.CurrEnemy, false); // 3494-3496
        }
        FT = 0; // 3498
    }
}

// game.bb:3590-3673 Case ACT_TRANSITION, part A.
template <class H> void TransitionAll(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int i = env.floor;
    const float FloorY = env.floorY;
    int &FT = s.FloorTimer(i);

    if (FT > 0) { // 3591
        // 3592 If Distance2(4,FloorY,-10) < 2.0 And FloorTimer(i) = 1 Then
        if (c.D2(4.0f, FloorY, -10.0f) < 2.0f && FT == 1) {
            s.DO_ANIMATION = false;     // 3593
            FT = FT + 1;                // 3594
            h.PlaySound(c.snd.RoarSFX); // 3595

            s.CurrEnemy = h.CreateEnemy(4.5f, FloorY - 0.3f, -12.0f, c.tex.mental); // 3597
            if (Enemy *e = c.Need(s.CurrEnemy, "ACT_TRANSITION 3598")) {
                e->speed = 0.0f;       // 3598
                e->dorotation = 0;     // 3599 False
                e->playerlastseen = 1; // 3600 True
            }
            s.events.transition.lost = 0;
        }

        if (FT > 1 && FT < 300) {                               // 3603
            FT = FT + 1;                                        // 3604
            s.camshake = static_cast<float>(300 - FT) / 300.0f; // 3605 camshake# = (300-FloorTimer(i))/300.0
            // 3606 TurnEntity(camera, Rnd(-camshake#,camshake#) x3): yaw, roll, pitch (PORTING_GUIDE 2b)
            {
                const float cs = s.camshake;
                const float yaw = h.Rnd(-cs, cs);
                const float roll = h.Rnd(-cs, cs);
                const float pitch = h.Rnd(-cs, cs);
                h.TurnEntity(s.camera, pitch, yaw, roll);
            }
            if (Enemy *e = c.Need(s.CurrEnemy, "ACT_TRANSITION 3607")) {
                Animate2(h, e->obj, h.AnimTime(e->obj), 88, 94, 0.018f); // 3607
                // DEVIATION(D-195): rebalanced, the head start is not cut short (classic: at once out of sight)
                if (FT >= s.balance.transitionHeadStart && !h.EntityVisible(e->obj, s.camera)) { // 3608
                    FT = 300;                                                                    // 3609
                }
            }
        }

        if (FT == 300) { // 3613
            if (Enemy *e = c.Need(s.CurrEnemy, "ACT_TRANSITION 3614")) {
                e->speed = s.balance.transitionSpeed; // 3614, DEVIATION(D-195): 0.02 is classic
                e->dorotation = 1;                    // 3615
            }
            s.DO_ANIMATION = true; // 3616
            FT = 400;              // 3617

            s.btn = h.CreateObject();                               // 3619
            h.ScaleEntity(s.btn, 0.1f, 0.1f, 0.1f);                 // 3620
            h.PositionEntity(s.btn, 9.0f, FloorY + 0.1f, -12.9f);   // 3621
            h.EntityTexture(s.btn, h.LoadTexture("GFX\\sign.jpg")); // 3622
            h.EntityType(s.btn, hit_map);                           // 3623
        }

        if (FT == 400) { // 3626
            // 3627 If EntityInView(btn,camera) And Distance2(EntityX(btn),EntityY(btn),EntityZ(btn)) < 0.6 And
            // MouseDown(1) Then
            const bool inView = h.EntityInView(s.btn, s.camera);
            const bool near = c.D2Of(s.btn) < 0.6f;
            const bool down = h.MouseDown1();
            if (inView && near && down) {
                FT = 401;                         // 3628
                h.PlaySound(c.snd.StoneSFX);      // 3629
                h.PlaySound(c.snd.TransitionSFX); // 3630
                if (c.Need(s.CurrEnemy, "ACT_TRANSITION 3632") != nullptr) {
                    h.DeleteEnemy(s.CurrEnemy, true); // 3632-3634: FreeEntity obj, FreeEntity collider, Delete
                }
            }
        }

        if (FT > 400 && FT < 460) {                   // 3638
            FT = FT + 1;                              // 3639
            h.MoveEntity(s.btn, 0.0f, -0.003f, 0.0f); // 3640
            // 3641 ChannelVolume MusicChannel,(460-FloorTimer(i))/60. DEVIATION(D-181, OB-040): both operands are Ints
            // in the original, so the integer division gives 0 on every pass and the music is cut; we divide by 60.0,
            // so it fades from 58/60 to 0 over the 60 ticks.
            h.ChannelVolume(s.MusicChannel, static_cast<float>(460 - FT) / 60.0f);
        }

        if (FT == 460) {          // 3644
            s.DeepMusicON = true; // 3645
            // 3646 sector = "Lower": the Global the restart reads (5410), kept as the run's section
            if (s.section == Section::Upper) {
                s.section = Section::Lower;
            }
            h.PutProgress("sector", "Lower"); // 3647 PutINIValue("options.ini","options","sector",Str(sector))
            FT = 0;                           // 3648
        }

        if (FT > 1 && c.E(s.CurrEnemy) != nullptr) { // 3651 If FloorTimer(i) > 1 And CurrEnemy <> Null Then
            Enemy &e = *c.E(s.CurrEnemy);
            if (c.D2Of(e.collider) < 0.7f) { // 3652
                KillAtLeast1B(c);            // 3653 KillTimer = max(1,KillTimer)
            }
            if (h.EntityVisible(e.collider, s.camera)) { // 3655
                s.events.transition.lost = 0;
                e.dorotation = 1; // 3656
            } else {
                e.dorotation = 0; // 3658
                // 3659 angle# = ATan2(-(CurrEnemy\playerlastx# - EntityX(CurrEnemy\collider)), CurrEnemy\playerlastz# -
                // EntityZ(...)) DEVIATION(D-182, OB-017): the original's Int fields held whole units; floats here.
                const float angle =
                    core::blitz::Atan2(-(e.playerlastx - h.EntityX(e.collider)), e.playerlastz - h.EntityZ(e.collider));
                h.RotateEntity(e.collider, 0.0f, angle, 0.0f); // 3660

                const float dx = e.playerlastx - h.EntityX(e.collider); // 3662
                const float dz = e.playerlastz - h.EntityZ(e.collider); // 3663
                const float distance = std::sqrt(dx * dx + dz * dz);    // 3664 Sqr
                if (distance < 0.1f && s.balance.transitionGiveUp > 0) {
                    // DEVIATION(D-195): rebalanced, the hunter gives up here; then as if the button had been pressed
                    if (++s.events.transition.lost >= s.balance.transitionGiveUp && FT == 400) {
                        FT = 401;
                        h.PlaySound(c.snd.TransitionSFX);
                        h.DeleteEnemy(s.CurrEnemy, true);
                        s.events.transition.lost = 0;
                        return;
                    }
                } else if (distance < 0.1f) {              // 3665
                    e.playerlastx = h.EntityX(s.collider); // 3666
                    e.playerlastz = h.EntityZ(s.collider); // 3667
                }
            }
        }
    }
}

// The body of ACT_ILLUSIONS (3674-3747) and ACT_ILLUSIONS_2 (3749-3821): the two Cases are the same text but for the
// point of the exit test (3735: 7.5, 5.5 / 3810: 0.5, 11.0). `exitX`, `exitZ` are that point; FloorY-0.5 is its y.
template <class H> void IllusionsBody(const Ctx<H> &c, const FloorEnv &env, float exitX, float exitZ) {
    GameState &s = c.s;
    H &h = c.h;
    const int i = env.floor;
    const float FloorY = env.floorY;
    int &FT = s.FloorTimer(i);

    if (i == s.PlayerFloor && FT > 0) {                                                            // 3675
        if (FT == 2) {                                                                             // 3676
            s.EnemyClothwander = h.CreateEnemy(5.4f, FloorY - 0.5f, 0.5f, c.tex.clothwandertex);   // 3677
            s.EnemyClothwander2 = h.CreateEnemy(5.4f, FloorY - 0.5f, 8.5f, c.tex.clothwandertex);  // 3678
            s.EnemyClothwander3 = h.CreateEnemy(-0.4f, FloorY - 0.5f, 8.5f, c.tex.clothwandertex); // 3679
            s.EnemyClothwander4 = h.CreateEnemy(2.4f, FloorY - 0.5f, 8.5f, c.tex.clothwandertex);  // 3680

            // DEVIATION(D-195): the original's 0.0166 is the classic column
            SetSpeed(s.enemies.Get(s.EnemyClothwander), s.balance.illusionSpeed);  // 3682
            SetSpeed(s.enemies.Get(s.EnemyClothwander2), s.balance.illusionSpeed); // 3683
            SetSpeed(s.enemies.Get(s.EnemyClothwander3), s.balance.illusionSpeed); // 3684
            SetSpeed(s.enemies.Get(s.EnemyClothwander4), s.balance.illusionSpeed); // 3685

            if (Enemy *e = s.enemies.Get(s.EnemyClothwander))
                e->steptimer = 0.0f; // 3687
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander2))
                e->steptimer = 0.2f; // 3688
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander3))
                e->steptimer = 0.4f; // 3689
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander4))
                e->steptimer = 0.6f; // 3690

            if (Enemy *e = s.enemies.Get(s.EnemyClothwander))
                e->dorotation = 0; // 3692
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander2))
                e->dorotation = 0; // 3693
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander3))
                e->dorotation = 0; // 3694
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander4))
                e->dorotation = 0; // 3695
        }

        if (FT == 124) { // 3698
            FT = 4;      // 3699
        }

        // 3702 For enemy.ENEMIES = Each ENEMIES: every enemy of the game, not only these four
        for (int ref = s.enemies.First(); ref >= 0; ref = s.enemies.Next(ref)) {
            Enemy &enemy = *s.enemies.Get(ref);
            if (FT == 123) { // 3703
                // 3704 angle = EntityYaw(enemy\collider) + Rand(-1,1)*90: `angle` is a Float (its first use in
                // UpdateFloors is `angle#`, game.bb:3033), Rand(-1,1)*90 an Int
                const float angle = h.EntityYaw(enemy.collider) + static_cast<float>(h.Rand(-1, 1) * 90);
                h.RotateEntity(enemy.collider, 0.0f, angle, 0.0f); // 3705
            }

            if (h.EntityX(enemy.collider) > 5.5f) {                // 3708
                h.RotateEntity(enemy.collider, 0.0f, 90.0f, 0.0f); // 3709-3710
            }
            if (h.EntityX(enemy.collider) < -0.5f) {                // 3712
                h.RotateEntity(enemy.collider, 0.0f, 270.0f, 0.0f); // 3713-3714
            }
            if (h.EntityZ(enemy.collider) > 8.5f) {                 // 3716
                h.RotateEntity(enemy.collider, 0.0f, 180.0f, 0.0f); // 3717-3718
            }
            if (h.EntityZ(enemy.collider) < 0.5f) {               // 3720
                h.RotateEntity(enemy.collider, 0.0f, 0.0f, 0.0f); // 3721-3722
            }

            const float dist = c.D2Of(enemy.collider); // 3725
            if (dist < s.balance.illusionKill) {       // 3726, DEVIATION(D-195): 0.8 is classic
                KillAtLeast1B(c);                      // 3727 KillTimer = max(1,Killtimer)
            }
            // 3729 If dist# < 1.4 And EntityInView(enemy\collider,camera) And ChannelPlaying(SoundChannel) = False Then
            const bool near = dist < 1.4f;
            const bool inView = h.EntityInView(enemy.collider, s.camera);
            const bool playing = h.ChannelPlaying(s.SoundChannel);
            if (near && inView && !playing) {
                s.SoundChannel = h.PlaySound(c.snd.HorrorSFX[h.Rand(1, 2)]); // 3730
            }
        } // 3732 Next

        if (FT > 0) {                                       // 3734
            if (c.D2(exitX, FloorY - 0.5f, exitZ) < 2.0f) { // 3735
                for (int ref = s.enemies.First(); ref >= 0;
                     ref = s.enemies.Next(ref)) { // 3736 For en.ENEMIES = Each ENEMIES
                    h.DeleteEnemy(ref, false);    // 3737-3740
                }
                FT = -1; // 3742
            }
        }

        FT = FT + 1; // 3746
    }
}

// game.bb:3674-3747 Case ACT_ILLUSIONS, part A: the exit is at (7.5, FloorY-0.5, 5.5).
template <class H> void IllusionsAll(const Ctx<H> &c, const FloorEnv &env) {
    IllusionsBody(c, env, 7.5f, 5.5f);
}

// game.bb:3749-3822 Case ACT_ILLUSIONS_2, part A: the exit is at (0.5, FloorY-0.5, 11.0).
template <class H> void Illusions2All(const Ctx<H> &c, const FloorEnv &env) {
    IllusionsBody(c, env, 0.5f, 11.0f);
}

} // namespace game::set_pieces
