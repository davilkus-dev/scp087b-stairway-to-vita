#pragma once

// ACT_RADIO4: M5 step 5.3. Original code: 4419-4425 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_radio4.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRadio4State {};

// part B: game.bb:4419-4425.
template <class S, class H>
void ActRadio4PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 150) { // 4420
        h.PlaySound(snd.RadioSFX[3]);       // 4421
        s.FloorTimer(PlayerFloor) = 0;
    } else if (s.FloorTimer(PlayerFloor) > 0) { // 4423
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;
    }
}

void ActRadio4Player(GameContext &g, const FloorEnv &env);
} // namespace game
