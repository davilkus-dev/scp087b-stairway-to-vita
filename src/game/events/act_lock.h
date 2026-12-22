#pragma once

// ACT_LOCK: M5 step 5.3. Original code: 4813-4877 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_lock.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActLockState {};

// part B: game.bb:4813-4877.
template <class S, class H>
void ActLockPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) {              // 4814
        s.door = h.CreateObject();                     // 4815
        h.PositionEntity(s.door, 6.0f, FloorY, -0.5f); // 4816
        h.EntityTexture(s.door, h.TexBrickwall());     // 4817
        h.EntityType(s.door, hit_map);                 // 4818
        h.ScaleEntity(s.door, 1.0f, 1.0f, 1.0f);       // 4819
        s.FloorTimer(PlayerFloor) = 2;                 // 4820
    }
    if (Distance2(s, h, FloorX, FloorY, FloorZ) < 2.0f && s.FloorTimer(PlayerFloor) == 2) { // 4822 (And: plain reads)
        s.wall = h.CreateObject();                                                          // 4823
        h.ScaleEntity(s.wall, 0.5f, 1.0f, 1.0f);                                            // 4824
        // 4825-4829 DEVIATION(D-182, OB-015): the original writes StartX - 0.5 (even) and + 0.5 (odd) beside StartX
        // 8 / 0; the block stays there, at StartX 7.5 / 0.5 (with the offsets it would leave a gap the player slips
        // through).
        h.PositionEntity(s.wall, StartX, FloorY, FloorZ);
        h.EntityTexture(s.wall, h.TexBrickwall()); // 4830
        h.EntityType(s.wall, hit_map);             // 4831
        s.GameStarted = true;                      // 4832
        s.BlurTimer = 200.0f;                      // 4833
        h.EmitSound(snd.RoarSFX, s.SoundEmitter);  // 4834
        h.ChannelVolume(s.MusicChannel, 0.0f);     // 4835
        s.MusicChannel = h.PlaySound(snd.Music);   // 4836
        s.FloorTimer(PlayerFloor) = 3;             // 4837
    }
    if (s.FloorTimer(PlayerFloor) > 2 && s.FloorTimer(PlayerFloor) < 250) { // 4839
        if (s.FloorTimer(PlayerFloor) < 101) {                              // 4841
            h.ChannelVolume(s.MusicChannel, static_cast<float>(s.FloorTimer(PlayerFloor)) / 100.0f);
        }

        h.MoveEntity(s.door, 0.0f, 0.007f, 0.0f); // 4843

        if (s.FloorTimer(PlayerFloor) == 180) { // 4845
            h.EmitSound(snd.AmbientSFX[1], s.door);
        }
        if (s.FloorTimer(PlayerFloor) == 340) { // 4846
            h.EmitSound(snd.AmbientSFX[16], s.door);
        }

        // 4848 `r = FloorTimer(PlayerFloor)/10.0`: r is an Int, the Float quotient is rounded to nearest even
        const int r = core::blitz::ToInt(static_cast<float>(s.FloorTimer(PlayerFloor)) / 10.0f);

        if (s.FloorTimer(PlayerFloor) < 150) { // 4850
            // 4851 TurnEntity(camera, Rnd(-1,1) x3): yaw, roll, pitch (PORTING_GUIDE 2b)
            const float yaw = h.Rnd(-1.0f, 1.0f);
            const float roll = h.Rnd(-1.0f, 1.0f);
            const float pitch = h.Rnd(-1.0f, 1.0f);
            h.TurnEntity(s.camera, pitch, yaw, roll);
        } else {
            // 4853 the same with Rnd(-0.5,0.5)
            const float yaw = h.Rnd(-0.5f, 0.5f);
            const float roll = h.Rnd(-0.5f, 0.5f);
            const float pitch = h.Rnd(-0.5f, 0.5f);
            h.TurnEntity(s.camera, pitch, yaw, roll);
        }
        // 4855 AmbientLight max(10,Brightness+24-r) x3
        const float amb = core::blitz::Max(10.0f, static_cast<float>(h.Brightness() + 24 - r));
        h.AmbientLight(amb, amb, amb);
        // 4856 CameraFogRange(camera, 1, 2.8+((min(4.0,250.0/FloorTimer(PlayerFloor)))-1.0))
        h.CameraFogRange(
            1.0f, 2.8f + (core::blitz::Min(4.0f, 250.0f / static_cast<float>(s.FloorTimer(PlayerFloor))) - 1.0f));

        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4858
    }
    if (s.FloorTimer(PlayerFloor) >= 250) {     // 4860
        if (s.FloorTimer(PlayerFloor) == 410) { // 4861
            h.EmitSound(snd.AmbientSFX[18], s.door);
        }
        // DEVIATION(D-181, OB-014): the original starts the 3D-loaded sounds of 4863, 4869 and 4872 with PlaySound (no
        // position); we emit them where the neighbouring lines emit (the door for ambient19 as at 4861, else the
        // SoundEmitter as at 4866 and 4547).
        if (s.FloorTimer(PlayerFloor) == 510) { // 4862
            h.EmitSound(snd.AmbientSFX[17], s.SoundEmitter);
        }
        if (s.FloorTimer(PlayerFloor) == 610) { // 4865
            h.EmitSound(snd.AmbientSFX[2], s.SoundEmitter);
        }
        if (s.FloorTimer(PlayerFloor) == 720) { // 4868
            h.EmitSound(snd.AmbientSFX[18], s.door);
        }
        if (s.FloorTimer(PlayerFloor) == 800 || s.FloorTimer(PlayerFloor) == 840 ||
            s.FloorTimer(PlayerFloor) == 880) { // 4871
            h.EmitSound(snd.loudstepsound, s.SoundEmitter);
        }

        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4875
        if (s.FloorTimer(PlayerFloor) == 1000) {                   // 4876
            s.FloorTimer(PlayerFloor) = 0;
        }
    }
}

void ActLockPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
