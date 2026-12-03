#pragma once

// The player's part of the main loop (game.bb:852-1865, solo), as function templates over a `Host`: everything that the
// original does with the Blitz world (MoveEntity collider, PositionEntity camera, PlaySound, Rand, ...) goes through
// the host, and everything that is arithmetic on the Globals is here. M5 step 5.1.
//
// Why templates: the same source is compiled twice. game::Run instantiates it with a host that calls the scene, the
// audio engine and the Blitz RNG; tests/test_player_loop.py instantiates it with a recording host on the host computer
// and compares the recorded calls, tick by tick, with a Python transcription of the .bb text (D-126: logic exact,
// proven). No dependency on the scene, the renderer or the audio engine is needed to compile it.
//
// The Host interface (every method is a Blitz command or a handful of them, names as in Blitz):
//   int   Rand(int from, int to)                       core::blitz::Random::Rand (the call ORDER is part of the result)
//   float ColliderX() / ColliderY() / ColliderZ()      EntityX(collider) ...
//   float ColliderYaw()                                EntityYaw(collider, True)
//   void  MoveCollider(float x, float y, float z)      MoveEntity collider, x, y, z
//   void  TurnCollider(float pitch, float yaw, float roll)         TurnEntity collider, ...
//   void  RotateCollider(float pitch, float yaw, float roll)       RotateEntity collider, ...
//   void  PositionCamera(float x, float y, float z)    PositionEntity camera, x, y, z
//   void  MoveCamera(float x, float y, float z)        MoveEntity camera, x, y, z
//   void  TurnCamera(float p, float y, float r)        TurnEntity camera, ...
//   void  RotateCamera(float p, float y, float r)      RotateEntity camera, ...
//   void  CameraZoom(float zoom)                       CameraZoom camera, zoom
//   void  CameraFogRange(float near, float far)        CameraFogRange camera, near, far
//   void  AmbientLight(float v)                        AmbientLight v, v, v
//   void  UpdateBlur(float power)                      dreamfilter.bb UpdateBlur
//   ChannelId PlaySound(SoundId) / bool ChannelPlaying(ChannelId) / void ChannelVolume(ChannelId, float) /
//   void  LoopSound(SoundId) / void EmitSoundCollider(SoundId) / void EmitSoundAmbient(SoundId)
//          (EmitSound(s, collider) and EmitSound(s, SoundEmitter))
//   void  PositionSoundEmitter(float x, float y, float z)
//   int   CountCollisions() / float CollisionY(int i)  CountCollisions(collider), CollisionY(collider, i)
//
// Floats are 32-bit and every expression keeps the original's operand order (the build uses -ffp-contract=off).

#include "core/blitz_math.h"
#include "core/blitz_primitives.h"
#include "game/game_input.h"
#include "game/player_floor.h"
#include "game/sound_ids.h"
#include "game/state.h"

#include <cmath>

namespace game {

constexpr float kLookMaxMouseSpeed = 16.0f; // D-142: mouse counts per tick at full stick deflection

// The right stick as MouseXSpeed() / MouseYSpeed() (D-142 item 8): a signed square, so small deflections aim finely and
// the rim gives kLookMaxMouseSpeed counts per tick. The stick is already dead-zoned (platform/stick.h).
inline float LookStickToMouseSpeed(float stick) {
    return kLookMaxMouseSpeed * stick * std::fabs(stick);
}

// The run's fixed settings of the options.ini the player does not change in 5.1 (game.bb:46, 49).
struct PlayerSettings {
    int Brightness = 80;      // options.ini brightness = 80, clamped to 10..150 (game.bb:46)
    bool InvertMouse = false; // `invert mouse y = false` (game.bb:45)
};

// --- game.bb:1008-1040: the music, PlayerFloor and the fog breathing
template <class H> void MusicAndFog(GameState &s, H &h, const Sounds &snd) {
    // 1008-1025
    if ((!h.ChannelPlaying(s.MusicChannel)) && s.GameStarted) {
        if (s.MUSIC_ON) {
            if (s.DeepMusicON) {
                if (s.PlayerFloor > 139) {
                    h.LoopSound(snd.MusicSecondArea);
                    s.MusicChannel = h.PlaySound(snd.MusicSecondArea);
                    s.MusicTimer = 100.0f;
                } else {
                    h.LoopSound(snd.MusicDeep);
                    s.MusicChannel = h.PlaySound(snd.MusicDeep);
                    s.MusicTimer = 100.0f;
                }
            } else {
                s.MusicChannel = h.PlaySound(snd.Music);
            }
        }
    } else {
        if ((!h.ChannelPlaying(s.MusicChannel)) && !s.GameStarted) {
            s.MusicChannel = h.PlaySound(snd.MusicIntro);
        }
    }
    // 1030: If MusicTimer > 0 Then MusicTimer = max(MusicTimer-1,0) : ChannelVolume MusicChannel,1.0-(MusicTimer/100.0)
    if (s.MusicTimer > 0.0f) {
        s.MusicTimer = core::blitz::Max(s.MusicTimer - 1.0f, 0.0f);
        h.ChannelVolume(s.MusicChannel, 1.0f - (s.MusicTimer / 100.0f));
    }
    // 1032: PlayerFloor = (-EntityY(collider)-0.3)/2+0.1
    s.PlayerFloor = PlayerFloorAtY(h.ColliderY());
    // 1034-1040
    if (s.FogTimer > 0.0f) {
        s.FogTimer = s.FogTimer - 0.4f;
        h.CameraFogRange(1.0f, 2.8f + s.FogTimer / 100.0f);
    }
}

// --- game.bb:1042-1122: sprint, stamina, crouching camera, the match flicker, stamina regeneration
// ----------------------- Returns `speedMultiplier#` (a Local of the main loop). KeyDown(42) is `in.sprint`; W, S, A, D
// are the four directions (the arrow keys are never set, see game_input.h).
template <class H>
float SprintAndStamina(GameState &s, H &h, const GameInput &in, const Sounds &snd, const PlayerSettings &cfg) {
    float speedMultiplier = 1.0f * s.SpeedLimit; // 1041: Local speedMultiplier# = 1.0 * SpeedLimit
    s.MoveShift = 0;

    // 1042: If KeyDown(42) And ((KeyDown(208)Or KeyDown(31)) Xor (KeyDown(200) Or KeyDown(17)) Or (KeyDown(203) Or
    // KeyDown(30)) Xor (KeyDown(205)Or KeyDown(32))). And / Or / Xor have one precedence and run left to right: with
    // the arrows 0 the group is ((S Xor W) Or A) Xor D.
    const int S = in.back ? 1 : 0, W = in.forward ? 1 : 0, A = in.left ? 1 : 0, D = in.right ? 1 : 0;
    const int group = (((S ^ W) | A) ^ D);
    if ((in.sprint ? 1 : 0) & group) {
        if (s.StaminaTimer == 0.0f) {
            speedMultiplier = speedMultiplier * 1.7f;
            s.MoveShift = 1;
            s.Stamina = s.Stamina - 1.0f;
            s.crouchtimer = 0;
        }
        // 1049-1051 (PlayState <> GAME_SOLO) and 1054-1061 (VisibilityTimer > 0): never in solo
    }

    // 1064: If PLAYSTATE = GAME_SOLO Then
    if (s.Stamina <= 0.0f && s.StaminaTimer == 0.0f) {
        s.StaminaOverload = s.StaminaOverload + 1.0f;
        s.BlurTimer = s.BlurTimer + 2.0f;
        if ((!in.sprint) || s.StaminaOverload >= 140.0f) { // (Not KeyDown(42)) Or StaminaOverload >= 140
            s.StaminaTimer = s.StaminaTimer + 1.0f;
        }
    }
    if (s.StaminaTimer > 0.0f) {
        const float state = core::blitz::Min(s.StaminaTimer * 0.01f, 1.0f);
        const float overload = s.StaminaOverload * 0.005f;
        speedMultiplier = speedMultiplier - (0.2f * state) - overload;
        s.StaminaTimer = s.StaminaTimer + 1.0f;
        if (s.StaminaTimer >= (370.0f + s.StaminaOverload)) {
            s.StaminaTimer = 0.0f;
            s.StaminaOverload = core::blitz::Max(s.StaminaOverload - 50.0f, 0.0f);
        }
        if (s.StaminaTimer == 0.0f && s.StaminaOverload > 0.0f) {
            s.StaminaTimer = 1.0f;
        }
        if (s.StaminaTimer == 30.0f) {
            h.PlaySound(snd.RunBreathSFX[0]); // 1076: the channel is not kept
        }
        if (speedMultiplier < 0.5f) {
            speedMultiplier = 0.0f;
            s.BlurTimer = s.BlurTimer + 0.5f;
            if (s.crouchtimer < 30) {
                s.crouchtimer = s.crouchtimer + 1;
                h.PositionCamera(h.ColliderX(), (h.ColliderY() + 0.58f) - 0.01f * static_cast<float>(s.crouchtimer),
                                 h.ColliderZ());
                h.MoveCamera(s.side, s.up, 0.0f);
            } else {
                h.PositionCamera(h.ColliderX(), h.ColliderY() + 0.28f, h.ColliderZ());
                h.MoveCamera(s.side, s.up, 0.0f);
            }
        } else {
            if (s.crouchtimer > 0) {
                s.crouchtimer = s.crouchtimer - 1;
                h.PositionCamera(h.ColliderX(),
                                 (h.ColliderY() + 0.28f) + 0.01f * static_cast<float>(30 - s.crouchtimer),
                                 h.ColliderZ());
                h.MoveCamera(s.side, s.up, 0.0f);
            }
        }
    }
    // 1107-1109: If Act = ACT_DARKNESS And VisibilityTimer > 0 (multiplayer): never in solo

    // 1114-1122: the match
    s.MatchTimer = s.MatchTimer - 1;
    if (s.MatchTimer <= 0) {
        h.UpdateBlur(0.95f);
        if (s.MatchTimer == -100) {
            h.AmbientLight(0.0f);
            h.PlaySound(snd.FireOff);
            s.BlurTimer = 200.0f;
        }
        if (s.MatchTimer == -290) {
            h.PlaySound(snd.FireOn);
        }
        if (s.MatchTimer == -340) {
            h.AmbientLight(static_cast<float>(cfg.Brightness));
            s.MatchTimer = h.Rand(26000, 60000);
        }
    }

    s.Stamina = core::blitz::Min(s.Stamina + 0.35f, s.STAMINA_MAX);
    s.StaminaOverload = core::blitz::Max(0.0f, s.StaminaOverload - 0.15f);
    return speedMultiplier;
}

// --- game.bb:870-885: the match lights up at the start of a run (IntroTimer counts 150 down to 0)
template <class H> void IntroLight(GameState &s, H &h, const Sounds &snd, const PlayerSettings &cfg) {
    if (s.introtimer > 0) { // And PLAYSTATE = GAME_SOLO
        if (s.introtimer == 100) {
            h.PlaySound(snd.FireOn);
        }
        if (s.introtimer <= 80) {
            const float fogrange = s.GameStarted ? 2.8f : 6.0f;
            const float templight1 = (81.0f - static_cast<float>(s.introtimer)) / 80.0f;
            const float templight2 = core::blitz::Max(0.0f, templight1 * 24.0f);
            // AmbientLight (templight1#*BRIGHTNESS)+templight2#, ... : the leading '(' belongs to the first argument
            // (the parser looks past the matching ')' and sees a '+', compiler/parser.cpp "ugly lookahead")
            h.AmbientLight((templight1 * static_cast<float>(cfg.Brightness)) + templight2);
            h.CameraFogRange(templight1 * 1.0f, templight1 * fogrange);
        } else {
            h.AmbientLight(0.0f);
            h.CameraFogRange(0.1f, 0.1f);
        }
        s.introtimer = s.introtimer - 1;
    }
}

// --- game.bb:1124-1208: movement, head bob, camera roll, zoom
// --------------------------------------------------------------- `speedMultiplier` is the Local of SprintAndStamina;
// the head bob sets it to 0.25 in the ending's mode.
template <class H> void Movement(GameState &s, H &h, const GameInput &in, const Sounds &snd, float &speedMultiplier) {
    // 1124 If KillTimer = 0 And crouchtimer = 0 And IsCrouched = False And CanMove And ChatOpened = False And AFKMode =
    // False
    if (!(s.KillTimer == 0 && s.crouchtimer == 0 && !s.IsCrouched && s.CanMove && !s.ChatOpened && !s.AFKMode)) {
        return;
    }
    const int S = in.back ? 1 : 0, W = in.forward ? 1 : 0, A = in.left ? 1 : 0, D = in.right ? 1 : 0;

    if (S != 0 && !s.EndingSceneMod) { // 1126
        h.MoveCollider(0.0f, 0.0f, -0.016f * speedMultiplier);
        s.MoveBack = 1;
    } else {
        s.MoveBack = 0;
    }
    if (W != 0 && !s.EndingSceneMod) { // 1132
        h.MoveCollider(0.0f, 0.0f, 0.02f * speedMultiplier);
        s.MoveForw = 1;
    } else {
        s.MoveForw = 0;
    }

    // 1139: If ((((S Xor Up) Or W) Or (A Xor D))) And speedmultiplier > 0.0 Or EndingSceneMod. And / Or run left to
    // right: ((group And (speedmultiplier > 0.0)) Or EndingSceneMod).
    const int group = ((S ^ 0) | W) | (A ^ D);
    if (((group & (speedMultiplier > 0.0f ? 1 : 0)) | (s.EndingSceneMod ? 1 : 0)) != 0) {
        if (s.EndingSceneMod) {
            speedMultiplier = 0.25f;
        }
        // 1143-1145: the breath when tired. `breathtimer=0 And Rand(7)=1` evaluates Rand(7) every time.
        if (s.StaminaTimer == 0.0f && ((s.Stamina < 60.0f && speedMultiplier > 1.0f) || s.Stamina < 25.0f)) {
            const int r7 = h.Rand(1, 7);
            if (s.breathtimer == 0 && r7 == 1) {
                s.BreathChannel = h.PlaySound(snd.RunBreathSFX[h.Rand(1, 3)]);
                s.breathtimer = 53;
            }
        }
        s.shake = s.shake + speedMultiplier / 2.0f;
        if (s.shakeZ >= 1.0f) {
            s.shake2coeff = -1.0f;
        }
        if (s.shakeZ <= -1.0f) {
            s.shake2coeff = 1.0f;
        }
        s.shakeZ = s.shakeZ + s.shake2coeff * (speedMultiplier / 20.0f);
        if (s.shake >= 10.0f) {
            s.shake = -10.0f;
            if (s.DropSpeed > -0.01f && s.steptimer == 0) {
                if (speedMultiplier > 1.0f) {
                    h.EmitSoundCollider(snd.RunSFX[h.Rand(0, 7)]);
                } else {
                    h.EmitSoundCollider(snd.StepSFX[h.Rand(0, 7)]);
                }
            }
        }
        if (s.shake < 0.0f) {
            s.up = s.up - 0.005f;
        } else {
            s.up = s.up + 0.005f;
        }
        if (s.up > 0.095f) {
            s.up = 0.095f;
        }
        if (s.up < -0.005f) {
            s.up = -0.005f;
        }
        s.shakeX = s.shakeX + 0.5f;
        if (s.shakeX == 20.0f) {
            s.shakeX = -20.0f;
        }
        if (s.shakeX < 0.0f) {
            s.side = s.side - 0.002f;
            if (s.EndingSceneMod) {
                s.side = s.side + 0.001f;
            }
        } else {
            s.side = s.side + 0.002f;
            if (s.EndingSceneMod) {
                s.side = s.side - 0.001f;
            }
        }
    }

    h.TurnCamera(0.0f, 0.0f, s.shakeZ); // 1171

    if (A != 0 && !s.EndingSceneMod) { // 1173
        h.MoveCollider(-0.012f * speedMultiplier, 0.0f, 0.0f);
        s.MoveLeft = 1;
    } else {
        s.MoveLeft = 0;
    }
    if (D != 0 && !s.EndingSceneMod) {
        h.MoveCollider(0.012f * speedMultiplier, 0.0f, 0.0f);
        s.MoveRight = 1;
    } else {
        s.MoveRight = 0;
    }

    // 1203: ZoomTimer = max(ZoomTimer+0.1+1.0*40.0/max(200.0,Abs(ZoomTimer)),-400.0)
    s.ZoomTimer =
        core::blitz::Max((s.ZoomTimer + 0.1f) + (40.0f / core::blitz::Max(200.0f, std::fabs(s.ZoomTimer))), -400.0f);
    if (s.ZoomTimer >= 400.0f) {
        s.ZoomTimer = -400.0f;
    }
    h.CameraZoom(1.0f + std::fabs(s.ZoomTimer / 3000.0f));
}

// --- game.bb:1213-1262: the input history, gravity, the floor contact, ambient sounds, the fall
template <class H> void GravityAndSounds(GameState &s, H &h, const Sounds &snd, float speedMultiplier) {
    // 1213-1215 (MouseHit1 and MouseHit2 are the launcher's stale values: 0, D-142)
    s.DirListShift = (s.DirListShift + 1) % 60;
    s.DirList[s.DirListShift] = s.MoveForw + (s.MoveBack * 2) + (s.MoveLeft * 4) + (s.MoveRight * 8) +
                                (s.MouseHit1 * 16) + (s.MouseHit2 * 32) + (s.MoveShift * 64);
    s.DirListAngle[s.DirListShift] = h.ColliderYaw();
    // 1216-1218
    if (!s.isFlying) {
        s.DropSpeed = s.DropSpeed - 0.004f;
    }
    if (s.isFlying) {
        s.DropSpeed = 0.0f;
    }
    h.MoveCollider(0.0f, s.DropSpeed, 0.0f);
    // 1220: If PlayState <> GAME_SOLO Then UpdateWorld (multiplayer only)

    // 1222-1225: the collisions of the LAST UpdateWorld (the solo loop calls it at 1283, after this)
    bool collidedFloor = false;
    const int count = h.CountCollisions();
    for (int i = 1; i <= count; ++i) {
        if (h.CollisionY(i) < h.ColliderY() - 0.1f) {
            collidedFloor = true;
        }
    }

    // 1227-1232
    if (s.GameStarted && s.AmbientTimer == 0) {
        s.AmbientTimer = h.Rand(400, 1000);
        // PositionEntity(SoundEmitter, EntityX(collider)+Rand(-1,1), EntityY(collider)+Rand(-1,-5), EntityZ(collider)+
        // Rand(-1,1)): the Rand calls run in the order the x86 tile model gives (tests/bb_interp.py order_log:
        // arguments 2, 3, 1, 0 with needs [1, 2, 2, 2]): y, then z, then x. NOT left to right
        // (compiler/codegen_x86/tile.cpp:92-135).
        const int ry = h.Rand(-1, -5);
        const int rz = h.Rand(-1, 1);
        const int rx = h.Rand(-1, 1);
        h.PositionSoundEmitter(h.ColliderX() + static_cast<float>(rx), h.ColliderY() + static_cast<float>(ry),
                               h.ColliderZ() + static_cast<float>(rz));
        h.EmitSoundAmbient(snd.AmbientSFX[h.Rand(1, 30)]);
    }
    if (s.GameStarted) {
        s.AmbientTimer = core::blitz::ToInt(core::blitz::Max(static_cast<float>(s.AmbientTimer - 1), 0.0f));
    }

    // 1237-1239: the fall death (KillTimer = max(1,KillTimer))
    if (s.DropSpeed < -0.18f) {
        s.KillTimer = s.KillTimer < 1 ? 1 : s.KillTimer;
        s.DropSpeed = 0.0f;
    }
    if (collidedFloor) {
        if (s.DropSpeed < -0.11f) {
            s.KillTimer = s.KillTimer < 1 ? 1 : s.KillTimer;
        }
        if (s.DropSpeed < -0.01f && s.steptimer == 0 && s.introtimer == 0) {
            if (speedMultiplier > 1.0f) {
                h.EmitSoundCollider(snd.RunSFX[h.Rand(0, 7)]);
                s.steptimer = 15;
            } else {
                h.EmitSoundCollider(snd.StepSFX[h.Rand(0, 7)]);
                s.steptimer = 24;
                if (speedMultiplier < 0.9f) {
                    s.steptimer = 28;
                }
            }
        }
        s.DropSpeed = 0.0f;
    }

    s.MemX[s.DirListShift] = h.ColliderX(); // 1256-1258
    s.MemY[s.DirListShift] = h.ColliderY();
    s.MemZ[s.DirListShift] = h.ColliderZ();

    s.collider_oldy = h.ColliderY();
    s.steptimer = s.steptimer - 1 < 0 ? 0 : s.steptimer - 1;
    s.breathtimer = s.breathtimer - 1 < 0 ? 0 : s.breathtimer - 1;
}

// --- game.bb:1285-1302: the blur by state
template <class H> void BlurByState(GameState &s, H &h) {
    if (s.KillTimer > 0) {
        h.UpdateBlur(0.93f + (static_cast<float>(s.KillTimer) / 5000.0f));
    } else if (!s.GameStarted) {
        h.UpdateBlur(0.7f + (s.BlurTimer / 1000.0f));
        if (s.BlurTimer == 0.0f) {
            h.UpdateBlur(0.4f);
        } else {
            s.BlurTimer = core::blitz::Max(s.BlurTimer - 1.0f, 0.0f);
        }
    } else {
        s.BlurTimer = core::blitz::Max(s.BlurTimer - 1.0f, 0.0f);
        if (s.BlurTimer > 0.0f) {
            h.UpdateBlur(0.7f + (s.BlurTimer / 1000.0f));
        }
        if (s.BlurTimer == 0.0f) {
            h.UpdateBlur(0.4f);
        }
    }
}

// --- game.bb:1886-1941 MouseLook
// --------------------------------------------------------------------------------------------- `mouseX` / `mouseY` are
// MouseXSpeed() and MouseYSpeed() of this tick (the right stick through LookStickToMouseSpeed). The re-centring of the
// pointer at 1913-1915 (MouseX() > mouse_right_limit ...) has no meaning for a stick and is omitted (D-142).
template <class H> void MouseLook(GameState &s, H &h, float mouseX, float mouseY, const PlayerSettings &cfg) {
    // 1895-1906: the five-sample queue (index 0 is _1, the newest)
    for (int k = 4; k > 0; --k) {
        s.mouse_x_speed[k] = s.mouse_x_speed[k - 1];
    }
    s.mouse_x_speed[0] = mouseX;
    for (int k = 4; k > 0; --k) {
        s.mouse_y_speed[k] = s.mouse_y_speed[k - 1];
    }
    s.mouse_y_speed[0] = cfg.InvertMouse ? -mouseY : mouseY;

    const float the_yaw = (((((s.mouse_x_speed[0] + s.mouse_x_speed[1]) + s.mouse_x_speed[2]) + s.mouse_x_speed[3]) +
                            s.mouse_x_speed[4]) /
                           5.0f) *
                          s.mouselook_x_inc * s.Sensitivity;
    const float the_pitch = (((((s.mouse_y_speed[0] + s.mouse_y_speed[1]) + s.mouse_y_speed[2]) + s.mouse_y_speed[3]) +
                              s.mouse_y_speed[4]) /
                             5.0f) *
                            s.mouselook_y_inc * s.Sensitivity;

    if (s.EndingSceneMod) { // 1919
        if (s.user_camera_pitch > 30.0f) {
            s.user_camera_pitch = 30.0f;
        }
        if (s.user_camera_pitch < -50.0f) {
            s.user_camera_pitch = -50.0f;
        }
        h.RotateCamera(s.user_camera_pitch + 20.0f, h.ColliderYaw(), -h.ColliderYaw() / 2.0f);
        h.TurnCollider(0.0f, -the_yaw, 0.0f);
        s.user_camera_pitch = s.user_camera_pitch + the_pitch;
        if (h.ColliderYaw() < -50.0f) {
            h.RotateCollider(0.0f, -50.0f, 0.0f);
        }
        if (h.ColliderYaw() > 50.0f) {
            h.RotateCollider(0.0f, 50.0f, 0.0f);
        }
        return;
    }
    h.TurnCollider(0.0f, -the_yaw, 0.0f); // 1932
    s.user_camera_pitch = s.user_camera_pitch + the_pitch;
    if (s.user_camera_pitch > 70.0f) {
        s.user_camera_pitch = 70.0f;
    }
    if (s.user_camera_pitch < -70.0f) {
        s.user_camera_pitch = -70.0f;
    }
    if (s.KillTimer == 0) {
        h.RotateCamera(s.user_camera_pitch, h.ColliderYaw(), 0.0f);
    }
}

// game.bb:1853: the camera of a paused game keeps its pitch and follows the collider's yaw.
template <class H> void FrozenCamera(GameState &s, H &h) {
    h.RotateCamera(s.user_camera_pitch, h.ColliderYaw(), 0.0f);
}

// game.bb:1856-1864 (inside `If DoRender`): the camera follows the collider.
template <class H> void FollowCamera(GameState &s, H &h) {
    if (s.KillTimer == 0) {
        if (s.crouchtimer == 0) {
            h.PositionCamera(h.ColliderX(), h.ColliderY() + 0.58f, h.ColliderZ());
            h.MoveCamera(s.side, s.up, 0.0f);
        }
    }
}

} // namespace game
