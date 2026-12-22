#pragma once

// ACT_ENDING (game.bb:3824-4081, the first area's finale on floor 127) and ACT_ENDING_2 (4082-4373, the second area's
// finale) as function templates over a Host (events/event_common.h). M5 step 5.4.
//
// The two blocking loops of these handlers become SEQUENCE STATES (plan section 5, "Blocking sequences"): the original
// renders and `Delay`s inside the tick, in the middle of UpdateFloors. Here the handler stops where the loop starts and
// says so in its state (`ActEndingState::whiteout`, `ActEnding2State::credits`); game::Run then runs the loop's passes
// one at a time on the original's clock (docs/ARCHITECTURE.md "Sequences"), and when the loop is over the handler is
// called again with `resume` set: it carries on with the statements AFTER the loop, UpdateFloors goes on with the
// floors after it and part B, and the rest of the tick follows, exactly as the original returns from the loop.
//   * 4012-4017  For j = 0 To 30 : Cls : UpdateWorld : RenderWorld : Delay 20 : Next      -> EndingWhiteoutPass (31
//   passes)
//   * 4294-4357  While QUIT ... Delay 16 ... Wend (the credits)                           -> Ending2CreditsPass
// The statements of a pass are the original's, in its order, with the original's Blitz commands going to the host.

#include "game/events/event_common.h"
#include "game/state.h"

namespace game::set_pieces {

constexpr int kFontPretext = 1; // `font` (Pretext, game.bb:393)
constexpr int kFontHud = 2;     // `font1` (the HUD font, 392)

// ---------------------------------------------------------------------------------------------------------------------
// ACT_ENDING
// ---------------------------------------------------------------------------------------------------------------------

// game.bb:4021-4078: what follows the white-out loop in the handler (the `If FloorTimer(i) >= 4000` block and the
// `If Floortimer(i) >= 300 And FloorTimer(i) < 3800` block).
template <class H> void EndingTail(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    const int i = env.floor;
    int &FT = s.FloorTimer(i);

    if (FT >= 4000) { // 4021
        // 4022 Clr# = max(0, 255-(FloorTimer(i)-4000.0))
        const float Clr = core::blitz::Max(0.0f, 255.0f - (static_cast<float>(FT) - 4000.0f));
        h.CameraFogRange(0.0f, (static_cast<float>(FT) - 4000.0f) / 63.0f); // 4023
        h.CameraFogColor(Clr, Clr, Clr);                                    // 4024
        s.BlurTimer = 200.0f;                                               // 4025
        // 4026 TurnEntity(camera, Rnd(-1.5,1.5) x3): yaw, roll, pitch (PORTING_GUIDE 2b)
        {
            const float yaw = h.Rnd(-1.5f, 1.5f);
            const float roll = h.Rnd(-1.5f, 1.5f);
            const float pitch = h.Rnd(-1.5f, 1.5f);
            h.TurnEntity(s.camera, pitch, yaw, roll);
        }

        if (FT == 4000) { // 4028
            h.PlaySound(c.snd.Crush1SFX);
        }
        if (FT == 4120) { // 4029
            h.PlaySound(c.snd.Crush2SFX);
        }
        if (FT == 4240) { // 4030 If FloorTimer(i) = 4240 Then PlaySound(FireOff) : AmbientLight 0,0,0 : CanMove = False
            h.PlaySound(c.snd.FireOff);
            h.AmbientLight(0.0f, 0.0f, 0.0f);
            s.CanMove = false;
        }
        if (FT == 4980) {                                       // 4032
            h.EntityType(s.collider, 0);                        // 4033
            h.PositionEntity(s.collider, 0.5f, -280.5f, -0.5f); // 4034
            h.EntityType(s.collider, hit_player);               // 4035
            h.PlaySound(c.snd.FireOn);                          // 4036
            s.GAME_END = false;                                 // 4037
        }
        if (FT == 5020) { // 4039
            // 4040 area = "The Second": the Global the restart reads (5402), kept as the run's section
            s.section = Section::Second;
            h.PutProgress("area", "The Second"); // 4041 PutINIValue("options.ini","options","area",Str(area))
            // 4042-4045 FreeEntity EnemyMental\collider, \obj, EnemyRedmist\collider, \obj
            if (Enemy *e = c.Need(s.EnemyMental, "ACT_ENDING 4042")) {
                h.FreeEntity(e->collider);
                h.FreeEntity(e->obj);
            }
            if (Enemy *e = c.Need(s.EnemyRedmist, "ACT_ENDING 4044")) {
                h.FreeEntity(e->collider);
                h.FreeEntity(e->obj);
            }
            // 4047-4048 Delete EnemyMental, Delete EnemyRedmist (DEVIATION(D-143): the sound emitter is freed too)
            h.DeleteEnemyObject(s.EnemyMental);
            h.DeleteEnemyObject(s.EnemyRedmist);

            s.CanMove = true;             // 4050
            s.BlurTimer = 200.0f;         // 4051
            h.CameraFogRange(1.0f, 2.8f); // 4052
            {
                const float v = static_cast<float>(c.Brightness);
                h.AmbientLight(v, v, v); // 4053
            }
            h.LoopSound(c.snd.MusicSecondArea);                  // 4054
            s.MusicChannel = h.PlaySound(c.snd.MusicSecondArea); // 4055
            s.MusicTimer = 150.0f;                               // 4056
            h.ChannelVolume(s.MusicChannel, 0.0f);               // 4057
            FT = 0;                                              // 4058
        }
    }

    if (FT >= 300 && FT < 3800) { // 4063
        if (!h.ChannelPlaying(
                s.ChaseChannel)) { // 4064 If Not ChannelPlaying(ChaseChannel) Then ChaseChannel = PlaySound(ChaseSFX)
            s.ChaseChannel = h.PlaySound(c.snd.ChaseSFX);
        }
        if (!h.ChannelPlaying(s.SoundChannel)) { // 4065
            s.SoundChannel = h.PlaySound(c.snd.DontlookSFXReverb);
        }
        Enemy *mental = c.Need(s.EnemyMental, "ACT_ENDING 4066");
        Enemy *red = c.Need(s.EnemyRedmist, "ACT_ENDING 4069");
        if (mental == nullptr || red == nullptr) {
            return; // the original stops here ("Object does not exist")
        }
        if (c.D2Of(mental->collider) < 0.8f) { // 4066
            KillAtLeast1(c);                   // 4067 KillTimer = Max(KillTimer,1)
        }
        if (c.D2Of(red->collider) < 0.8f) { // 4069
            KillAtLeast1(c);                // 4070
        }
        // DEVIATION(D-195): rebalanced, the 173 stops while it is looked at, as the two earlier 173s do (classic: never
        // again once it has started), it is slower and rushes only when closer (3.0 and 0.1 are classic)
        if (s.balance.ending173Stops != 0 && h.EntityInView(red->collider, s.camera)) {
            red->speed = 0.0f;
        }
        if (c.D2Of(red->collider) < s.balance.ending173Rush) { // 4072
            red->speed = s.balance.ending173Speed;             // 4073
        }
        // 4075 If (Not EntityInView(EnemyRedmist\collider,camera)) And EntityY(EnemyRedmist\collider)+0.3 >
        // EntityY(collider)
        //      And EntityX(collider) < 8.0 Then
        const bool notInView = !h.EntityInView(red->collider, s.camera);
        const bool above = h.EntityY(red->collider) + 0.3f > h.EntityY(s.collider);
        const bool left = h.EntityX(s.collider) < 8.0f;
        if (notInView && above && left) {
            red->speed = s.balance.ending173Speed; // 4076
        }
    }
}

// game.bb:3824-4080 Case ACT_ENDING, part A: every floor i with FloorTimer(i) > 0 (only floor 127 has it).
template <class H> void EndingAll(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    ActEndingState &st = s.events.ending;
    const int i = env.floor;
    const float FloorY = env.floorY;
    const float FloorZ = env.floorZ;
    int &FT = s.FloorTimer(i);

    if (st.resume) { // the white-out loop (4012-4017) is over: 4018 and what follows
        st.resume = false;
        FT = 4000; // 4018
        EndingTail(c, env);
        return;
    }

    s.GAME_END = true; // 3825
    // 3826 If Distance2(startx+2.0, FloorY, FloorZ) < 3.0 Or FloorTimer(i) > 1 Then (Or: both operands are read)
    const bool nearStart = c.D2(static_cast<float>(env.startX) + 2.0f, FloorY, FloorZ) < 3.0f;
    const bool running = FT > 1;
    if (nearStart || running) {
        if (FT < 201) {  // 3827
            FT = FT + 1; // 3828
        }
        // 3830 DebugLog(...): no effect
        if (FT == 2) {                                                     // 3831 Init
            s.AmbientTimer = 1000000;                                      // 3832
            s.platform1 = h.CreateObject();                                // 3833
            h.ScaleEntity(s.platform1, 1.0f, 0.2f, 1.0f);                  // 3834
            h.PositionEntity(s.platform1, -7.7f, FloorY - 2.0f, 12.0f);    // 3835
            h.EntityTexture(s.platform1, h.LoadTexture("GFX\\white.jpg")); // 3836
            h.EntityType(s.platform1, hit_map);                            // 3837

            s.platform2 = h.CreateObject();                                // 3839
            h.ScaleEntity(s.platform2, 0.5f, 2.2f, 0.5f);                  // 3840
            h.PositionEntity(s.platform2, 7.5f, FloorY - 2.9f, 15.5f);     // 3841
            h.EntityTexture(s.platform2, h.LoadTexture("GFX\\white.jpg")); // 3842
            h.EntityType(s.platform2, hit_map);                            // 3843

            s.btn1 = h.CreateObject();                               // 3845
            h.ScaleEntity(s.btn1, 0.1f, 0.1f, 0.1f);                 // 3846
            h.PositionEntity(s.btn1, 12.0f, FloorY - 2.4f, 7.5f);    // 3847
            h.EntityTexture(s.btn1, h.LoadTexture("GFX\\sign.jpg")); // 3848
            h.EntityType(s.btn1, hit_map);                           // 3849

            s.btn2 = h.CreateObject();                               // 3851
            h.ScaleEntity(s.btn2, 0.1f, 0.1f, 0.1f);                 // 3852
            h.PositionEntity(s.btn2, -5.9f, FloorY - 1.0f, 10.0f);   // 3853
            h.EntityTexture(s.btn2, h.LoadTexture("GFX\\sign.jpg")); // 3854
            h.EntityType(s.btn2, hit_map);                           // 3855

            s.btn3 = h.CreateObject();                               // 3857
            h.ScaleEntity(s.btn3, 0.1f, 0.1f, 0.1f);                 // 3858
            h.PositionEntity(s.btn3, -2.8f, FloorY - 2.0f, 12.8f);   // 3859
            h.EntityTexture(s.btn3, h.LoadTexture("GFX\\sign.jpg")); // 3860
            h.EntityType(s.btn3, hit_map);                           // 3861

            s.btn4 = h.CreateObject();                               // 3863
            h.ScaleEntity(s.btn4, 0.1f, 0.1f, 0.1f);                 // 3864
            h.PositionEntity(s.btn4, -5.95f, FloorY - 0.75f, 15.5f); // 3865
            h.EntityTexture(s.btn4, h.LoadTexture("GFX\\sign.jpg")); // 3866
            h.EntityType(s.btn4, hit_map);                           // 3867

            s.btn5 = h.CreateObject();                               // 3869
            h.ScaleEntity(s.btn5, 0.1f, 0.1f, 0.1f);                 // 3870
            h.PositionEntity(s.btn5, 7.5f, FloorY + 0.3f, 2.1f);     // 3871
            h.EntityTexture(s.btn5, h.LoadTexture("GFX\\sign.jpg")); // 3872
            h.EntityType(s.btn5, hit_map);                           // 3873
        }
        if (FT <= 200) { // 3876 Init_End
            // 3877 ChannelVolume(MusicChannel, 1.0-(FloorTimer(i)/200.0)) is a comment
            h.CameraFogRange(1.0f, 2.8f + (static_cast<float>(FT) / 100.0f)); // 3878
            s.MUSIC_ON = false;                                               // 3879
        }
        if (FT == 201) { // 3881 Button1 click
            // 3882 If Distance2(EntityX(btn1), EntityY(btn1), EntityZ(btn1)) < 1.0 And MouseDown(1) And
            // EntityInView(btn1, camera)
            if (c.D2Of(s.btn1) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn1, s.camera)) {
                h.EmitSound(c.snd.StoneSFX, s.btn1); // 3883
                FT = 202;                            // 3884
            }
        }
        if (FT > 201 && FT < 260) {                    // 3887 Button1 move
            h.MoveEntity(s.btn1, 0.0f, -0.002f, 0.0f); // 3888
            FT = FT + 1;                               // 3889
        }
        if (FT == 260) {                                                             // 3891 Button1 end of move
            s.DO_ANIMATION = true;                                                   // 3892
            s.EnemyMental = h.CreateEnemy(13.0f, FloorY - 2.3f, 8.5f, c.tex.mental); // 3893
            SetSpeed(s.enemies.Get(s.EnemyMental), 0.008f);                          // 3894
            s.EnemyRedmist = h.CreateEnemy(0.5f, FloorY - 1.5f, 9.5f, c.tex.tex173); // 3895
            SetSpeed(s.enemies.Get(s.EnemyRedmist), 0.0f);                           // 3896
            if (Enemy *red = c.Need(s.EnemyRedmist, "ACT_ENDING 3897")) {
                h.EntityFX(red->obj, 8); // 3897
            }
            h.PlaySound(c.snd.HorrorSFX[3]); // 3898
            FT = 299;                        // 3899
        }
        if (FT == 299) { // 3901
            if (Enemy *red = c.Need(s.EnemyRedmist, "ACT_ENDING 3902")) {
                if (h.EntityInView(red->collider, s.camera)) { // 3902
                    FT = 300;                                  // 3903
                }
            }
            h.StopChannel(s.MusicChannel); // 3905
        }
        if (FT == 300) {                                                                       // 3907 Button2 click
            if (c.D2Of(s.btn2) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn2, s.camera)) { // 3908
                h.EmitSound(c.snd.StoneSFX, s.btn2);                                           // 3909
                h.EmitSound(c.snd.StoneSFX, s.btn3);                                           // 3910
                FT = 301;                                                                      // 3911
            }
        }

        if (FT >= 301 && FT < 360) {                   // 3915 Button2 move
            h.MoveEntity(s.btn2, -0.002f, 0.0f, 0.0f); // 3916
            h.MoveEntity(s.btn3, -0.004f, 0.0f, 0.0f); // 3917
            FT = FT + 1;                               // 3918
        }

        if (FT == 360) { // 3921 Button2 end of move
            FT = 400;    // 3922
        }

        if (FT == 400) {                                                                       // 3925 Button3 click
            if (c.D2Of(s.btn3) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn3, s.camera)) { // 3926
                h.EmitSound(c.snd.StoneSFX, s.btn3);                                           // 3927
                FT = 401;                                                                      // 3928
            }
        }

        if (FT >= 401 && FT < 460) {                  // 3932 Button3 move
            h.MoveEntity(s.btn3, 0.002f, 0.0f, 0.0f); // 3933
            FT = FT + 1;                              // 3934
        }

        if (FT == 460) {                                                // 3937 Button3 end of move
            h.EmitSound(c.snd.StoneSFX, s.platform1);                   // 3938
            h.PositionEntity(s.platform1, -5.7f, FloorY - 2.0f, 12.0f); // 3939
            FT = 500;                                                   // 3940
        }

        if (FT == 500) { // 3943 Button4 click
            // 3944-3946: commented out
            if (c.D2Of(s.btn4) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn4, s.camera)) { // 3947
                h.EmitSound(c.snd.StoneSFX, s.btn4);                                           // 3948
                FT = 501;                                                                      // 3949
            }
        }

        if (FT >= 501 && FT < 560) {                   // 3953 Button4 move
            h.MoveEntity(s.btn4, -0.002f, 0.0f, 0.0f); // 3954
            FT = FT + 1;                               // 3955
        }

        if (FT == 560) {                                                // 3958 Button4 end of move
            h.EmitSound(c.snd.ColumnmoveSFX, s.platform2);              // 3959
            h.PositionEntity(s.platform1, -5.7f, FloorY - 2.0f, 12.0f); // 3960
            FT = 600;                                                   // 3961
        }

        // DEVIATION(D-195): rebalanced, the lift comes down twice as fast (classic: one step per tick)
        for (int step = 0; step < s.balance.liftDownSteps; ++step) {
            if (FT >= 600 && FT < 1800) {                                            // 3964 Platform2 move down
                h.MoveEntity(s.platform2, 0.0f, -0.00174f, 0.0f);                    // 3965
                FT = FT + 1;                                                         // 3966
                if (h.EntityX(s.collider) > 7.0f && h.EntityZ(s.collider) > 15.0f) { // 3967
                    h.PositionEntity(s.collider, h.EntityX(s.collider), h.EntityY(s.platform2) + 3.1f,
                                     h.EntityZ(s.collider)); // 3968
                    s.DropSpeed = 0.0f;                      // 3969
                }
            }
        }
        // DEVIATION(D-195): rebalanced, the lift waits at the bottom for a moment for a player who is not on it yet
        // (classic: 0 ticks): the FloorTimer stays one short of 1800, and the lift does not move
        if (FT == 1800 && s.balance.liftWait > 0 && !(h.EntityX(s.collider) > 7.0f && h.EntityZ(s.collider) > 15.0f)) {
            if (++st.liftWaited < s.balance.liftWait) {
                --FT;
                h.MoveEntity(s.platform2, 0.0f, 0.00174f, 0.0f);
            }
        }
        if (FT < 700) {
            st.liftWaited = 0;
        }
        if (FT == 1800) { // 3972
            h.EmitSound(c.snd.ColumnmoveSFX, s.platform2);
        }
        if (FT >= 1800 && FT < 3000) {                                           // 3973 Platform2 move up
            h.MoveEntity(s.platform2, 0.0f, 0.00174f, 0.0f);                     // 3974
            if (h.EntityX(s.collider) > 7.0f && h.EntityZ(s.collider) > 15.0f) { // 3975
                h.PositionEntity(s.collider, h.EntityX(s.collider), h.EntityY(s.platform2) + 3.1f,
                                 h.EntityZ(s.collider)); // 3976
                s.DropSpeed = 0.0f;                      // 3977
            }
            FT = FT + 1; // 3979
        }

        if (FT == 3000) {                                           // 3982
            h.PositionEntity(s.btn4, -5.9f, FloorY - 0.65f, 15.5f); // 3983
            FT = 500;                                               // 3984
        }

        // 3987 If FloorTimer(i) < 3500 And Distance2(EntityX(btn5),...) < 1.0 And MouseDown(1) And EntityInView(btn5,
        // camera) Then
        if (FT < 3500 && c.D2Of(s.btn5) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn5, s.camera)) { // Button5 click
            SetSpeed(c.Need(s.EnemyMental, "ACT_ENDING 3988"), 0.0f);                                   // 3988
            s.AmbientTimer = 2000;                                                                      // 3989
            FT = 3500;                                                                                  // 3990
            h.ChannelVolume(s.SoundChannel, 0.0f);                                                      // 3991
            h.PlaySound(c.snd.LightSFX);                                                                // 3992
        }

        if (FT >= 3500) { // 3995
            if (Enemy *red = c.Need(s.EnemyRedmist, "ACT_ENDING 3996")) {
                h.EntityFX(red->obj, 1); // 3996
            }
            h.CameraRange(0.001f, 20.0f);                                         // 3997
            h.CameraFogRange(0.0f, 4.8f - static_cast<float>(FT - 3500) / 63.0f); // 3998
            {
                const float g = static_cast<float>(FT - 3500) / 1.3f;
                h.CameraFogColor(g, g, g); // 3999
            }
            const float vol = 1.0f - (static_cast<float>(FT - 3500) / 300.0f);
            h.ChannelVolume(s.ChaseChannel, vol); // 4000
            h.ChannelVolume(s.SoundChannel, vol); // 4001
            // 4002 DEVIATION(D-180, OB-016): the original names `SoundChannel2`, never declared (a fresh Int, 0: no
            // channel); it is the second channel of the SoundChannel pair (585-586), so that one fades
            h.ChannelVolume(s.SoundChannelReverb, vol);
            // 4003 TurnEntity(camera, Rand(-1,1) x3): yaw, roll, pitch (PORTING_GUIDE 2b)
            {
                const int yaw = h.Rand(-1, 1);
                const int roll = h.Rand(-1, 1);
                const int pitch = h.Rand(-1, 1);
                h.TurnEntity(s.camera, static_cast<float>(pitch), static_cast<float>(yaw), static_cast<float>(roll));
            }
            FT = FT + 1; // 4004
        }

        if (FT == 3800) {                             // 4007
            h.Color(255, 255, 255);                   // 4009
            h.CameraFogColor(255.0f, 255.0f, 255.0f); // 4010
            h.SetFont(kFontPretext);                  // 4011
            // 4012-4017 For j = 0 To 30 : Cls : UpdateWorld : RenderWorld : Delay 20 : Next
            // -> a sequence of 31 passes (EndingWhiteoutPass); the handler goes on in `resume` with 4018
            st.whiteout = true;
            st.pass = 0;
            st.floor = i;
            return;
        }

        EndingTail(c, env);
    }
}

// One pass of game.bb:4012-4017 (`For j = 0 To 30 : Cls : UpdateWorld : RenderWorld : Delay 20 : Next`). True when it
// was the 31st: the loop is over and `resume` is set.
template <class H> bool EndingWhiteoutPass(const Ctx<H> &c) {
    ActEndingState &st = c.s.events.ending;
    c.h.Cls();         // 4013
    c.h.UpdateWorld(); // 4014
    c.h.RenderWorld(); // 4015
    c.h.Delay(20);     // 4016
    ++st.pass;
    if (st.pass > 30) { // the For's j has gone past 30
        st.whiteout = false;
        st.resume = true;
        st.pass = 0;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// ACT_ENDING_2
// ---------------------------------------------------------------------------------------------------------------------

// One pass of game.bb:4294-4357 `While QUIT ... Wend` (the credits): returns true when the loop is over (QUIT = False).
// The condition `While QUIT` is the caller's (the driver does not start a pass with QUIT False).
template <class H> bool Ending2CreditsPass(const Ctx<H> &c, int i) {
    GameState &s = c.s;
    H &h = c.h;
    int &FT = s.FloorTimer(i);

    if (FT == 5500) { // 4295 If FloorTimer(i) = 5500 Then PlaySound(BellEndingSFX) : BlurTimer = 200
        h.PlaySound(c.snd.BellEndingSFX);
        s.BlurTimer = 200.0f;
    }
    if (FT == 5620) { // 4296
        h.PlaySound(c.snd.LightsOnSFX);
    }
    if (FT == 5650) { // 4297
        h.PlaySound(c.snd.EndingSFX);
    }
    if (FT == 5720) { // 4298
        h.PlaySound(c.snd.RadioEndingSFX);
    }

    const int gw = h.GraphicsWidth();
    const int gh = h.GraphicsHeight();
    if (FT == 5620 || FT == 5640 || FT == 5650) {                            // 4300
        h.Cls();                                                             // 4301
        h.DrawLogo(gw / 2 - h.LogoWidth() / 2, gh / 2 - h.LogoHeight() / 2); // 4302
        h.Flip();                                                            // 4303
    }
    if (FT == 5625 || FT == 5647) { // 4305
        h.Cls();                    // 4306
        h.Flip();                   // 4307
    }

    if (FT < 5620) { // 4310
        // 4312 DEVIATION(D-180, OB-006): the original passes the camera's handle as the power (opaque); the power is
        // the main loop's (1288, 1297). DEVIATION(D-180, OB-041): its `Cls` of 4311 is left out, so the history holds
        // the frame before and not black: the last view under the motion blur while the bell rings
        h.UpdateBlur(0.7f + (s.BlurTimer / 1000.0f));
        h.UpdateWorld(); // 4313
        h.RenderWorld(); // 4314
        h.Flip();        // 4315
    }

    if (FT == 8225 || FT == 8247) {                                          // 4318
        h.Cls();                                                             // 4319
        h.DrawLogo(gw / 2 - h.LogoWidth() / 2, gh / 2 - h.LogoHeight() / 2); // 4320
        h.Flip();                                                            // 4321
    }
    if (FT == 8220 || FT == 8240 || FT == 8250) { // 4323
        h.Cls();                                  // 4324
        h.Flip();                                 // 4325
    }

    if (FT > 8400 && FT < 8800) {                     // 4328
        h.Cls();                                      // 4329
        if (FT < 8600) {                              // 4331
            h.Color(FT - 8400, FT - 8400, FT - 8400); // 4332
        } else {
            h.Color(8800 - FT, 8800 - FT, 8800 - FT); // 4334
        }
        h.Text(gw / 2, gh / 2, "Created by JackFastGame", true); // 4336
        h.Flip();                                                // 4337
    }

    if (FT > 8800 && FT < 9200) {                     // 4340
        h.Cls();                                      // 4341
        if (FT < 9000) {                              // 4343
            h.Color(FT - 8800, FT - 8800, FT - 8800); // 4344
        } else {
            h.Color(9200 - FT, 9200 - FT, 9200 - FT); // 4346
        }
        h.Text(gw / 2, gh / 2, "Thank you for playing", true); // 4348
        h.Flip();                                              // 4349
    }

    if (FT == 9260) { // 4352
        s.QUIT = false;
    }

    h.Delay(16); // 4354

    FT = FT + 1;   // 4356
    if (!s.QUIT) { // 4357 Wend
        ActEnding2State &st = s.events.ending_2;
        st.credits = false;
        st.resume = true;
        return true;
    }
    return false;
}

// game.bb:4360-4371: the fade of the last seconds (FloorTimer 1000 .. 2019), the last block of the handler.
template <class H> void Ending2Fade(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    int &FT = s.FloorTimer(env.floor);

    if (FT >= 1000 && FT < 2020) {                                    // 4360
        s.Stamina = 150.0f;                                           // 4361
        s.MatchTimer = 100000;                                        // 4362
        s.SpeedLimit = core::blitz::Max(0.0f, s.SpeedLimit - 0.001f); // 4363
        s.EndingFogRange = s.EndingFogRange - 0.006f;                 // 4364
        if (FT % 3 == 0) {                                            // 4365
            s.EndingFogLight = core::blitz::ToInt(core::blitz::Min(255.0f, static_cast<float>(s.EndingFogLight + 1)));
        }
        h.CameraFogRange(0.1f, core::blitz::Max(0.1f, s.EndingFogRange)); // 4366
        {
            const float v = static_cast<float>(s.EndingFogLight);
            h.CameraFogColor(v, v, v); // 4367
        }
        // 4368 CameraZoom camera, max(0.5, 1.0+(FloorTimer(i)-1000)/700.0)
        h.CameraZoom(core::blitz::Max(0.5f, 1.0f + static_cast<float>(FT - 1000) / 700.0f));
        // 4369 DEVIATION(D-180, OB-005): the original's `Rand(-0.3,0.3)` takes Ints, so it turns by 0; `Rnd` shakes.
        // One draw per call as before, in the order yaw, roll, pitch (PORTING_GUIDE 2b)
        {
            const float yaw = h.Rnd(-0.3f, 0.3f);
            const float roll = h.Rnd(-0.3f, 0.3f);
            const float pitch = h.Rnd(-0.3f, 0.3f);
            h.TurnEntity(s.camera, pitch, yaw, roll);
        }
        FT = FT + 1; // 4370
    }
}

// game.bb:4082-4372 Case ACT_ENDING_2, part A: every floor i with FloorTimer(i) > 0 (floor 163 has it).
template <class H> void Ending2All(const Ctx<H> &c, const FloorEnv &env) {
    GameState &s = c.s;
    H &h = c.h;
    ActEnding2State &st = s.events.ending_2;
    const int i = env.floor;
    const float FloorY = env.floorY;
    int &FT = s.FloorTimer(i);

    if (st.resume) { // the credits loop (4294-4357) is over: 4360 and what follows
        st.resume = false;
        Ending2Fade(c, env);
        return;
    }

    if (i <= s.PlayerFloor && FT > 0) {                                                            // 4083
        if (FT == 1) {                                                                             // 4084
            s.AmbientTimer = 1000000;                                                              // 4085
            s.EnemyClothwander = h.CreateEnemy(-2.0f, FloorY - 0.5f, 5.5f, c.tex.clothwandertex);  // 4086
            s.EnemyClothwander2 = h.CreateEnemy(-2.0f, FloorY - 0.5f, 2.0f, c.tex.clothwandertex); // 4087
            s.EnemyClothwander3 = h.CreateEnemy(3.0f, FloorY - 0.5f, 5.5f, c.tex.clothwandertex);  // 4088
            s.EnemyClothwander4 = h.CreateEnemy(4.5f, FloorY - 0.5f, 0.5f, c.tex.clothwandertex);  // 4089

            // DEVIATION(D-195): the original's 0.013 is the classic column
            SetSpeed(s.enemies.Get(s.EnemyClothwander), s.balance.ending2Speed);  // 4091
            SetSpeed(s.enemies.Get(s.EnemyClothwander2), s.balance.ending2Speed); // 4092
            SetSpeed(s.enemies.Get(s.EnemyClothwander3), s.balance.ending2Speed); // 4093
            SetSpeed(s.enemies.Get(s.EnemyClothwander4), s.balance.ending2Speed); // 4094

            if (Enemy *e = s.enemies.Get(s.EnemyClothwander))
                e->dorotation = 0; // 4096
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander2))
                e->dorotation = 0; // 4097
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander3))
                e->dorotation = 0; // 4098
            if (Enemy *e = s.enemies.Get(s.EnemyClothwander4))
                e->dorotation = 0; // 4099

            s.door = h.CreateObject();                                                // 4101
            h.ScaleEntity(s.door, 0.5f, 1.0f, 0.5f);                                  // 4102
            h.EntityType(s.door, hit_map);                                            // 4103
            h.PositionEntity(s.door, 0.2f, FloorY - 4.0f, 17.45f);                    // 4104
            const scene::TextureId doortexture = h.LoadTexture("GFX\\map\\door.jpg"); // 4105
            h.EntityTexture(s.door, doortexture);                                     // 4106

            s.btn1 = h.CreateObject();                               // 4108
            h.ScaleEntity(s.btn1, 0.1f, 0.1f, 0.1f);                 // 4109
            h.PositionEntity(s.btn1, -1.5f, FloorY - 1.6f, 7.9f);    // 4110
            h.EntityTexture(s.btn1, h.LoadTexture("GFX\\sign.jpg")); // 4111
            h.EntityType(s.btn1, hit_map);                           // 4112

            s.btn2 = h.CreateObject();                               // 4114
            h.ScaleEntity(s.btn2, 0.1f, 0.1f, 0.1f);                 // 4115
            h.PositionEntity(s.btn2, 1.5f, FloorY - 1.6f, 7.9f);     // 4116
            h.EntityTexture(s.btn2, h.LoadTexture("GFX\\sign.jpg")); // 4117
            h.EntityType(s.btn2, hit_map);                           // 4118

            s.wall = h.CreateObject();                           // 4120
            h.ScaleEntity(s.wall, 1.0f, 1.0f, 1.0f);             // 4121
            h.PositionEntity(s.wall, 0.0f, FloorY - 4.0f, 9.5f); // 4122
            h.EntityTexture(s.wall, c.tex.brickwalltexture_a2);  // 4123
            h.EntityType(s.wall, hit_map);                       // 4124

            FT = 3; // 4126
        }

        if (FT >= 3 && FT < 100) {                                                    // 4129
            h.ChannelVolume(s.MusicChannel, 1.0f - (static_cast<float>(FT) / 99.0f)); // 4130
            if (FT == 99) { // 4131 If floortimer(i) = 99 Then LoopSound(ChaseSFX) : MusicChannel = PlaySound(ChaseSFX)
                            // : MusicTimer = 100
                h.LoopSound(c.snd.ChaseSFX);
                s.MusicChannel = h.PlaySound(c.snd.ChaseSFX);
                s.MusicTimer = 100.0f;
            }
            FT = FT + 1; // 4132
        }

        if (FT == 100) {                                                                       // 4135 Button1 click
            if (c.D2Of(s.btn1) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn1, s.camera)) { // 4136
                h.EmitSound(c.snd.StoneSFX, s.btn1);                                           // 4137
                FT = 101;                                                                      // 4138
            }
        }

        if (FT >= 101 && FT < 160) {                  // 4142 Button1 move
            h.MoveEntity(s.btn1, 0.0f, 0.0f, 0.002f); // 4143
            FT = FT + 1;                              // 4144
        }

        if (FT == 160) { // 4147 Button1 end of move
            FT = 200;    // 4148
        }

        if (FT == 200) {                                                                       // 4151 Button2 click
            if (c.D2Of(s.btn2) < 1.0f && h.MouseDown1() && h.EntityInView(s.btn2, s.camera)) { // 4152
                h.EmitSound(c.snd.StoneSFX, s.btn2);                                           // 4153
                FT = 201;                                                                      // 4154
            }
        }

        if (FT >= 201 && FT < 260) {                  // 4158 Button2 move
            h.MoveEntity(s.btn2, 0.0f, 0.0f, 0.002f); // 4159
            FT = FT + 1;                              // 4160
        }

        if (FT == 260) {                                 // 4163 Button2 end of move
            h.PositionEntity(s.wall, 0.0f, 20.0f, 0.0f); // 4164
            // DEVIATION(D-181, OB-014): the original starts this 3D-loaded sound with PlaySound (no position); we emit
            // it at Button2, as 4153 emits there.
            h.EmitSound(c.snd.AmbientSFX[1], s.btn2); // 4165
            FT = 300;                                 // 4166
        }

        if (FT <= 300) { // 4169
            for (int ref = s.enemies.First(); ref >= 0;
                 ref = s.enemies.Next(ref)) { // 4170 For enemy.ENEMIES = Each ENEMIES
                Enemy &enemy = *s.enemies.Get(ref);
                if (h.Rand(50, 1) == 1) { // 4171 If Rand(50)=1 Then
                    // 4172 angle = EntityYaw(enemy\collider) + Rand(-1,1)*90 (`angle` is a Float, see IllusionsBody)
                    const float angle = h.EntityYaw(enemy.collider) + static_cast<float>(h.Rand(-1, 1) * 90);
                    h.RotateEntity(enemy.collider, 0.0f, angle, 0.0f); // 4173
                }

                if (h.EntityX(enemy.collider) > 4.5f) {                // 4176
                    h.RotateEntity(enemy.collider, 0.0f, 90.0f, 0.0f); // 4177-4178
                }
                if (h.EntityX(enemy.collider) < -3.5f) {                // 4180
                    h.RotateEntity(enemy.collider, 0.0f, 270.0f, 0.0f); // 4181-4182
                }
                if (h.EntityZ(enemy.collider) > 6.0f) {                 // 4184
                    h.RotateEntity(enemy.collider, 0.0f, 180.0f, 0.0f); // 4185-4186
                }
                if (h.EntityZ(enemy.collider) < 0.5f) {               // 4188
                    h.RotateEntity(enemy.collider, 0.0f, 0.0f, 0.0f); // 4189-4190
                }

                const float dist = c.D2Of(enemy.collider); // 4193
                if (dist < s.balance.ending2Kill) {        // 4194, DEVIATION(D-195): 0.8 is classic
                    KillAtLeast1B(c);                      // 4195
                }
                // 4197 If dist# < 1.4 And EntityInView(enemy\collider,camera) And ChannelPlaying(SoundChannel) = False
                // Then
                const bool near = dist < 1.4f;
                const bool inView = h.EntityInView(enemy.collider, s.camera);
                const bool playing = h.ChannelPlaying(s.SoundChannel);
                if (near && inView && !playing) {
                    s.SoundChannel = h.PlaySound(c.snd.HorrorSFX[h.Rand(1, 2)]); // 4198
                }
            } // 4200 Next
        }

        // 4203 If Distance2(0,FloorY-4.0,14.0) < 1.0 And floortimer(i) = 300 Then
        if (c.D2(0.0f, FloorY - 4.0f, 14.0f) < 1.0f && FT == 300) {
            s.MatchTimer = 100000;                 // 4204
            FT = 1000;                             // 4205
            h.PlaySound(c.snd.EscapeSFX);          // 4206
            h.ChannelVolume(s.MusicChannel, 0.0f); // 4207
            s.EndingFogLight = 0;                  // 4208
            s.EndingFogRange = 4.8f;               // 4209
            h.CameraRange(0.001f, 30.0f);          // 4210
            s.SpeedLimit = 0.5f;                   // 4211
            for (int ref = s.enemies.First(); ref >= 0;
                 ref = s.enemies.Next(ref)) { // 4212 For en.ENEMIES = Each ENEMIES
                h.DeleteEnemy(ref, false);    // 4213-4216
            }
        }

        if (FT == 2020) {                            // 4221
            h.PlaySound(c.snd.LastSecondsOfLifeSFX); // 4222
            h.CameraZoom(0.5f);                      // 4223
            h.TeleportToFloor(200);                  // 4224
        }

        if (FT >= 2020 && FT < 2920) { // 4227
            if (FT % 4 == 0) { // 4228 If floorTimer(i) Mod 4 = 0 Then EndingFogLight = max(0,EndingFogLight - 1)
                s.EndingFogLight = core::blitz::ToInt(core::blitz::Max(0.0f, static_cast<float>(s.EndingFogLight - 1)));
            }
            s.EndingFogRange = 0.15f; // 4229

            h.CameraFogRange(0.1f, 0.15f); // 4231
            {
                const float v = static_cast<float>(s.EndingFogLight);
                h.CameraFogColor(v, v, v); // 4232
            }
            s.Stamina = 150.0f; // 4233

            FT = FT + 1; // 4235
        }

        if (FT >= 2920 && FT < 5500) { // 4238
            if (FT < 3000) {           // 4239
                s.EndingFogRange = s.EndingFogRange + 0.13f;
            }
            s.EndingSceneMod = true;                  // 4240
            h.CameraFogRange(0.1f, s.EndingFogRange); // 4241
            h.CameraFogColor(0.0f, 0.0f, 0.0f);       // 4242
            s.Stamina = 150.0f;                       // 4243

            if (FT == 2920) {          // 4245
                s.BlurTimer = 150.0f;  // 4246
                s.DO_ANIMATION = true; // 4247
                // 4248 EnemyMental = CreateEnemy(EntityX(collider), EntityY(collider), EntityZ(collider)+1.2, mental)
                s.EnemyMental = h.CreateEnemy(h.EntityX(s.collider), h.EntityY(s.collider),
                                              h.EntityZ(s.collider) + 1.2f, c.tex.mental);
                if (Enemy *e = c.Need(s.EnemyMental, "ACT_ENDING_2 4249")) {
                    e->speed = 0.007f;                             // 4249
                    e->dorotation = 0;                             // 4250
                    h.RotateEntity(e->collider, 0.0f, 0.0f, 0.0f); // 4251
                }

                // 4253 CurrEnemy = CreateEnemy(4.5, EntityY(collider), 21, unknowntex)
                s.CurrEnemy = h.CreateEnemy(4.5f, h.EntityY(s.collider), 21.0f, c.tex.unknownTex);
                if (Enemy *e = c.Need(s.CurrEnemy, "ACT_ENDING_2 4254")) {
                    e->dorotation = 0;                               // 4254
                    e->speed = 0.01f;                                // 4255
                    h.RotateEntity(e->collider, 0.0f, 180.0f, 0.0f); // 4256
                }
            }

            if (FT == 3700) { // 4259
                if (Enemy *e = c.Need(s.CurrEnemy, "ACT_ENDING_2 4260")) {
                    h.RotateEntity(e->collider, 0.0f, 270.0f, 0.0f); // 4260
                }
            }

            if (FT == 4000) { // 4263
                if (c.Need(s.CurrEnemy, "ACT_ENDING_2 4264") != nullptr) {
                    h.DeleteEnemy(s.CurrEnemy, false); // 4264-4266
                }
            }

            if (FT == 4590) {         // 4269
                s.BlurTimer = 300.0f; // 4270
                if (Enemy *e = c.Need(s.EnemyMental, "ACT_ENDING_2 4271")) {
                    e->speed = 0.0f;   // 4271
                    e->dorotation = 1; // 4272
                    // 4273 PositionEntity EnemyMental\collider,2.35,EntityY(EnemyMental\collider)+1.5,19.2
                    h.PositionEntity(e->collider, 2.35f, h.EntityY(e->collider) + 1.5f, 19.2f);
                }
            }

            if (FT == 4591) {                                                                      // 4276
                h.PositionEntity(s.collider, h.EntityX(s.collider), h.EntityY(s.collider), 17.0f); // 4277
            }

            h.TurnEntity(s.camera, 0.0f, 0.0f, s.shakeZ + s.side * 2.0f); // 4281

            if (FT < 4590) {                                       // 4283
                h.TranslateEntity(s.collider, 0.0f, 0.0f, 0.007f); // 4284
            } else {
                h.TranslateEntity(s.collider, 0.0f, 0.0f, 0.0055f); // 4286
                s.DO_ANIMATION = false;                             // 4287
            }

            FT = FT + 1; // 4290
        }

        if (FT >= 5500) { // 4293
            // 4294-4357 While QUIT ... Wend: the credits, as a sequence of passes (Ending2CreditsPass); the handler
            // goes on in `resume` with what follows the loop
            if (s.QUIT) {
                st.credits = true;
                st.floor = i;
                return;
            }
        }

        Ending2Fade(c, env);
    }
}

} // namespace game::set_pieces
