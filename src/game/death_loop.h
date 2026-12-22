#pragma once

// Death and restart of game.bb as function templates over a `Host` (M5 step 5.2): Kill (5429-5535), the pass of its
// death-screen loop (5482-5530), RestartGame (5348-5427) and TeleportToFloor (5537-5562). The same source is compiled
// twice, like player_loop.h and enemy_loop.h: game::Run instantiates it with its host (game/run.cpp: the scene, the
// audio, the RNG, the floor stack), tests/test_hunt_loop.py with a recording host, and the traces are compared with the
// original text run by tests/bb_interp.py.
//
// The Host interface is the Blitz command set (see enemy_loop.h for the entity commands) plus
//   float Rnd(float from, float to)                            (the multiplayer respawn only)
//   audio::ChannelId PlaySound(audio::SoundId)   void StopChannel(ch)   void ChannelVolume(ch, float)
//   void  AmbientLight(float r, float g, float b)              void CameraFogRange(float near, float far)
//   void  UpdateBlur(float power)                              dreamfilter.bb
//   void  RenderWorld()                                        the frame of one pass of the death screen
//   void  UpdateWorld()   bool LinePick(x, y, z, dx, dy, dz)   float PickedY()      (the multiplayer respawn only)
// and the pieces of the scene that only the game's own objects know how to free and build:
//   void  FreeFloors()            For room.FLOORS = Each FLOORS: FreeEntity room\mesh, room\sign: Delete room
//   (5349-5353) void  FreeEnemyEmitter(e)     DEVIATION(D-143): the original leaks the sound emitter pivot of every
//   enemy void  FreeDoorAndLabel()      DEVIATION(D-142): the original leaks a new door and label cube pair at every
//   CreateMap void  CreateMap()             CreateMap(flooramount): the plan, the floors, the door and the label
//   (2219-2797) void  CreateGlimpses()        CreateGlimpses(): the plan and the sprites (2157-2182)
//
// What the original keeps over a restart is kept: RestartGame resets the fields listed in it and nothing else (the
// stamina, ZoomTimer, the head bob, the mouse look, the events' state ... go on), and the RNG is not reseeded.

#include "core/blitz_math.h"
#include "core/blitz_primitives.h"
#include "game/collision_types.h"
#include "game/player_floor.h"
#include "game/section.h"
#include "game/sound_ids.h"
#include "game/state.h"

namespace game {

// What one pass of the death screen decided.
enum class DeathStep { Waiting, Restarted, Quit };

// game.bb:5348-5427 RestartGame. `section` is the launcher's area / sector (`area = "The Second"`, `sector = "Lower"`),
// `brightness` the option. Everything runs in the original's order; CreateMap and CreateGlimpses draw from the RNG
// exactly as at the start of a run.
template <class H> void RestartGame(GameState &s, H &h, Section section, int brightness) {
    h.FreeFloors(); // 5349-5353 For room.FLOORS = Each FLOORS: FreeEntity room\mesh, room\sign: Delete room
    // 5354-5358 For enemy.ENEMIES = Each ENEMIES: FreeEntity enemy\obj, enemy\collider: Delete enemy
    for (int ref = s.enemies.First(); ref >= 0; ref = s.enemies.Next(ref)) {
        const Enemy enemy = *s.enemies.Get(ref);
        h.FreeEntity(enemy.obj);
        h.FreeEntity(enemy.collider);
        h.FreeEnemyEmitter(enemy.soundemitter); // DEVIATION(D-143): freed too (a leaked pivot in the original)
        s.enemies.Delete(ref);
    }
    // 5359-5362 For glimpse.GLIMPSES = Each GLIMPSES: FreeEntity glimpse\obj: Delete glimpse
    for (int k = 0; k < s.glimpses.Size(); ++k) {
        h.FreeEntity(s.glimpses[k].obj);
    }
    s.glimpses.Clear();
    // 5364-5367 For obj.OBJECTS = Each OBJECTS: FreeEntity obj\mesh: Delete obj
    for (int k = 0; k < s.objects.Size(); ++k) {
        h.FreeEntity(s.objects[k].mesh);
    }
    s.objects.Clear();

    // 5369-5372 For i = 0 To flooramount-1: FloorTimer(i) = 0: FloorActions(i) = 0 (the loop stops at 209: index 210 is
    // not reset; CreateMap does not write it either)
    for (int i = 0; i <= kFloorAmount - 1; ++i) {
        s.FloorTimer(i) = 0;
        s.FloorActions(i) = 0;
    }
    h.CameraFogRange(1.0f, 6.3f); // 5373
    s.GameStarted = false;        // 5374

    h.EntityType(s.collider, 0);                                      // 5376
    h.PositionEntity(s.collider, -2.5f, -1.3f, -0.5f);                // 5377
    h.EntityRadius(s.collider, s.ColliderXRadius, s.ColliderYRadius); // 5378
    h.EntityType(s.collider, hit_player);                             // 5379

    s.IsPaused = false;    // 5381
    s.PauseTimer = 0;      // 5382
    s.PauseBool = false;   // 5383
    s.GAME_END = false;    // 5384
    s.DropSpeed = 0.000f;  // 5385
    s.steptimer = 0;       // 5386
    s.breathtimer = 0;     // 5387
    s.crouchtimer = 0;     // 5388
    s.IsCrouched = false;  // 5389
    s.KillTimer = 0;       // 5390
    s.MusicTimer = 100.0f; // 5391
    s.BlurTimer = 350.0f;  // 5392
    s.introtimer = 150;    // 5393
    s.DeepMusicON = false; // 5394

    const float ambient = static_cast<float>(brightness + 34);
    h.AmbientLight(ambient, ambient, ambient); // 5396
    h.ChannelVolume(s.MusicChannel, 0.00f);    // 5398
    h.FreeDoorAndLabel();                      // DEVIATION(D-142): before the new pair of CreateMap
    h.CreateMap();                             // 5399
    h.CreateGlimpses();                        // 5400

    if (IsSecondArea(section)) {                            // 5402 If area = "The Second" Then
        h.PositionEntity(s.collider, 0.5f, -280.5f, -0.5f); // 5403
        s.MUSIC_ON = true;                                  // 5404
        s.MusicTimer = 0.0f;                                // 5405
        s.GameStarted = true;                               // 5406
        const float full = static_cast<float>(brightness);
        h.AmbientLight(full, full, full);                   // 5407
        s.DeepMusicON = true;                               // 5408
    } else if (IsLowerSector(section)) {                    // 5410 sector = "Lower"
        h.PositionEntity(s.collider, 7.7f, -98.5f, -13.0f); // 5411
        s.GameStarted = true;                               // 5412
        s.DeepMusicON = true;                               // 5413
    }

    s.PlayerFloor = PlayerFloorAtY(h.EntityY(s.collider)); // 5418 PlayerFloor = (-EntityY(collider)-0.3)/2+0.1

    // 5420 MoveMouse viewport_center_x, viewport_center_y: no pointer to re-centre (the right stick, D-142 item 8)
    h.MoveEntity(s.collider, 0.0f, 0.1f, 0.0f);     // 5421
    h.RotateEntity(s.collider, 0.0f, -90.0f, 0.0f); // 5422

    h.StopChannel(s.MusicChannel); // 5424
    h.StopChannel(s.SoundChannel); // 5425
    h.StopChannel(s.ChaseChannel); // 5426
}

// game.bb:5429-5535 Kill(), up to the point where the original enters the death screen's loop (5482). Called once per
// tick while KillTimer > 0. When it sets `s.DeathScreen` the caller runs the loop's passes (DeathScreenPass) instead of
// the rest of the tick, as the original's `While temp = False` blocks the iteration there.
//
// The `PlayState = GAME_SERVER` branch (5453-5478: the multiplayer respawn, with the LinePick whose result is kept at
// PickedY + 0.5 and the ResetEntity that the original comments out) is ported for `kServer = true` only; the solo game
// never takes it (PlayState is GAME_SOLO, D-104) and instantiates the default.
template <bool kServer = false, class H> void Kill(GameState &s, H &h, const Sounds &snd, int brightness = 80) {
    if (s.KillTimer == 1) { // 5430
        h.PlaySound(snd.DeathSFX);
    }
    s.KillTimer = s.KillTimer + 1; // 5432

    h.AmbientLight(static_cast<float>(255 - s.KillTimer), static_cast<float>(100 - s.KillTimer),
                   static_cast<float>(100 - s.KillTimer)); // 5434
    if (s.KillTimer < 90) {                                // 5435
        const float kt = static_cast<float>(s.KillTimer);
        // 5436 PositionEntity camera, EntityX(collider), EntityY(collider)+0.85-(KillTimer/100.0), EntityZ(collider)
        h.PositionEntity(s.camera, h.EntityX(s.collider), h.EntityY(s.collider) + 0.85f - (kt / 100.0f),
                         h.EntityZ(s.collider));
        h.MoveEntity(s.camera, s.side, s.up, 0.0f); // 5437
        // 5438 RotateEntity camera, -KillTimer, EntityYaw(camera), EntityRoll(collider)-(KillTimer/2): the last one is
        // an INTEGER division (both Ints), then converted to a Float
        h.RotateEntity(s.camera, static_cast<float>(-s.KillTimer), h.EntityYaw(s.camera),
                       h.EntityRoll(s.collider) - static_cast<float>(s.KillTimer / 2));
        const float volume = 1.00f - ((kt + 1.0f) / 90.0f);
        h.ChannelVolume(s.MusicChannel, volume); // 5439
        h.ChannelVolume(s.SoundChannel, volume); // 5440
        // 5441 DEVIATION(D-180, OB-016): the original names `SoundChannel2`, never declared (a fresh local Int, 0: no
        // channel); it is the second channel of the SoundChannel pair (585-586), so that one fades
        h.ChannelVolume(s.SoundChannelReverb, volume);
    }

    if (s.KillTimer > 90) {                                                // 5444
        h.AmbientLight(static_cast<float>(150 - s.KillTimer), 0.0f, 0.0f); // 5445
        if (s.KillTimer > 150) {                                           // 5446
            h.AmbientLight(0.0f, 0.0f, 0.0f);                              // 5448

            if (kServer) { // 5453 If PlayState=GAME_SERVER Then (multiplayer; D-104)
                // 5454 PlayerFloor=max(PlayerFloor/2,1): integer division, the float max, back into an Int
                s.PlayerFloor = core::blitz::ToInt(core::blitz::Max(static_cast<float>(s.PlayerFloor / 2), 1.0f));
                const float floorY = static_cast<float>(-(s.PlayerFloor - 1) * 2) - 1.0f; // 5455
                float floorZ, startX, endX;
                if (core::blitz::Floor(static_cast<float>(s.PlayerFloor) / 2.0f) ==
                    core::blitz::Ceil(static_cast<float>(s.PlayerFloor) / 2.0f)) { // 5456
                    floorZ = -6.54f;
                    startX = 7.2f;
                    endX = 0.8f;
                } else {
                    floorZ = -0.31f;
                    startX = 0.8f;
                    endX = 7.2f;
                }
                // 5466 PositionEntity collider,Rnd(StartX,EndX),FloorY+1.7,FloorZ,True (the collider has no parent:
                // global and local are the same)
                const float rx = h.Rnd(startX, endX);
                h.PositionEntity(s.collider, rx, floorY + 1.7f, floorZ);
                // 5467 ;ResetEntity collider (a comment in the original)
                if (h.LinePick(h.EntityX(s.collider), h.EntityY(s.collider), h.EntityZ(s.collider), 0.0f, -40.0f,
                               0.0f)) { // 5468
                    h.PositionEntity(s.collider, h.EntityX(s.collider), h.PickedY() + 0.5f,
                                     h.EntityZ(s.collider)); // 5469
                    // 5470 ;ResetEntity collider, DebugLog "PICKED!"
                }
                s.KillTimer = 0; // 5473
                h.AmbientLight(static_cast<float>(brightness), static_cast<float>(brightness),
                               static_cast<float>(brightness)); // 5474
                h.UpdateWorld();                                // 5475
                return;                                         // 5477
            }

            if (s.KillTimer > 240) {  // 5480 If KillTimer > 240 And PlayState = GAME_SOLO Then
                s.DeathScreen = true; // 5481-5482 temp = False: PauseTimer = 0: While temp = False
                s.PauseTimer = 0;
            }
        }
    }
}

// One pass of the death screen's loop (game.bb:5482-5530), called every 20 ms (`Delay 20`) while `s.DeathScreen` is
// set. `keyHit` is KeyHit(1) (Start, D-138) and `quitKey` KeyDown(57) (the enter button, armed as D-142 item 9 says).
// The texts (YOU DIED and the two prompts, 5484-5504) are drawn by the 2D layer from the state; the world is the frame
// of RenderWorld, blurred to the history at power 1.00. The pass that sees the restart key runs RestartGame (5531) and
// the caller goes on with the rest of the tick.
template <class H>
DeathStep DeathScreenPass(GameState &s, H &h, const Sounds &, Section section, int brightness, bool keyHit,
                          bool quitKey) {
    bool temp = false;
    h.RenderWorld();     // 5486 Cls: RenderWorld (the Cls and the Color are the 2D layer's)
    h.UpdateBlur(1.00f); // 5487
    // 5489-5504: SetFont, Color, Text x6, Flip, Delay 20: the overlay draws them from PauseTimer
    if (s.PauseTimer > 200) { // 5509
        s.PauseBool = true;
    } else if (s.PauseTimer < 100) { // 5511
        s.PauseBool = false;
    }
    if (s.PauseBool) { // 5515
        s.PauseTimer = s.PauseTimer - 1;
    } else {
        s.PauseTimer = s.PauseTimer + 1;
    }
    if (keyHit) { // 5521 If KeyHit(1) Then
        s.IsPaused = false;
        temp = true;
        s.PauseTimer = 0;
        // 5525 MoveMouse viewport_center_x, viewport_center_y: no pointer
    }
    if (quitKey) { // 5527 If KeyDown(57) Then End
        s.DeathScreen = false;
        return DeathStep::Quit;
    }
    if (temp) { // 5529 Wend, then RestartGame()
        s.DeathScreen = false;
        RestartGame(s, h, section, brightness); // 5531
        return DeathStep::Restarted;
    }
    return DeathStep::Waiting;
}

// game.bb:5537-5562 TeleportToFloor(num): moves the player's collider to the landing of floor `num`; the collider's
// type is switched to hit_map and back around the move, which resets its sweep state (no sweep from the old place),
// then dropspeed = 0.
template <class H> void TeleportToFloor(GameState &s, H &h, int num) {
    // 5538: Local FloorZ#, FloorY#, StartX#, EndX# (floats here, unlike UpdateFloors)
    float floorZ, floorY, startX;
    // 5540: PlayerFloor = max(num/2, 1): integer division, then the float max returned into an Int
    s.PlayerFloor = core::blitz::ToInt(core::blitz::Max(static_cast<float>(num / 2), 1.0f));
    floorY = static_cast<float>(-(num - 1) * 2) - 1.0f; // FloorY# = -(num-1)*2-1.0
    if (core::blitz::Floor(static_cast<float>(num) / 2.0f) == core::blitz::Ceil(static_cast<float>(num) / 2.0f)) {
        floorZ = -6.54f;
        startX = 7.2f;
    } else {
        floorZ = -0.31f;
        startX = 0.8f;
    }
    if (num == 200) {
        startX = 1.0f;
        floorZ = 1.2f;
        floorY = floorY - 0.28f;
    }
    h.EntityType(s.collider, hit_map);
    h.PositionEntity(s.collider, startX, floorY, floorZ);
    h.EntityType(s.collider, hit_player);
    s.DropSpeed = 0.0f;
}

} // namespace game
