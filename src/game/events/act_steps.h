#pragma once

// ACT_STEPS: M5 step 5.3. Original code: 4539-4551 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_steps.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActStepsState {};

// part B: game.bb:4539-4551.
template <class S, class H>
void ActStepsPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 4540
        s.FloorTimer(PlayerFloor) = 2;
    } else if (s.FloorTimer(PlayerFloor) < 3000) {          // 4542
        if (Distance2(s, h, EndX, FloorY, FloorZ) < 6.0f) { // 4543
            h.PositionEntity(s.SoundEmitter, FloorX + (FloorX - static_cast<float>(EndX)) * 1.1f, FloorY,
                             FloorZ);                                  // 4544
            s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; // 4545
            if (s.FloorTimer(PlayerFloor) % 150 < h.Rand(50, 1)) {     // 4546 Mod 150 < Rand(50)
                h.EmitSound(snd.loudstepsound, s.SoundEmitter);        // 4547
                s.FloorTimer(PlayerFloor) = 51;                        // 4548
            }
        }
    }
}

void ActStepsPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
