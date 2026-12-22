#pragma once

// ACT_TURNAROUND: M5 step 5.3. Original code: 4496-4507 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_turnaround.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActTurnAroundState {};

// part B: game.bb:4496-4507.
template <class S, class H>
void ActTurnAroundPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 4497
        int offset = 1;                   // an Int variable
        if (env.even) {
            offset = -1; // 4499-4501
        }
        if (Distance2(s, h, FloorX + static_cast<float>(offset), FloorY, FloorZ) < 1.5f) { // 4502
            h.TurnEntity(s.collider, 0.0f, 180.0f, 0.0f);                                  // 4503
            h.TranslateEntity(s.collider, static_cast<float>(offset) * 0.2f, 0.0f,
                              2.0f * (FloorZ - h.EntityZ(s.collider))); // 4504
            s.FloorTimer(PlayerFloor) = 0;                              // 4505
        }
    }
}

void ActTurnAroundPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
