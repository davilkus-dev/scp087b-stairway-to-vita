#pragma once

// ACT_RADIO3: M5 step 5.3. Original code: 4412-4418 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_radio3.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActRadio3State {};

// part B: game.bb:4412-4418.
template <class S, class H>
void ActRadio3PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 150) { // 4413
        h.PlaySound(snd.RadioSFX[2]);       // 4414
        s.FloorTimer(PlayerFloor) = 0;
    } else if (s.FloorTimer(PlayerFloor) > 0) { // 4416
        s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;
    }
}

void ActRadio3Player(GameContext &g, const FloorEnv &env);
} // namespace game
