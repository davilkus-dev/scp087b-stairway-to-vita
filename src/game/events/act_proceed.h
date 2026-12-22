#pragma once

// ACT_PROCEED: M5 step 5.3. Original code: 4396-4404 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_proceed.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins
// are game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActProceedState {};

// part B: game.bb:4396-4404.
template <class S, class H>
void ActProceedPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    // 4397-4400: FloorTimer(1) (the first floor), not PlayerFloor: the opening radio call counts down on floor 1
    if (s.FloorTimer(1) > 0) {
        s.FloorTimer(1) = s.FloorTimer(1) + 1;
        h.ChannelVolume(s.MusicChannel, core::blitz::Max(static_cast<float>(s.FloorTimer(1) - 50), 0.0f) / 100.0f);
    }
    if (s.FloorTimer(1) == 200) { // 4401-4404
        h.PlaySound(snd.RadioSFX[0]);
        s.FloorTimer(1) = 0;
    }
}

void ActProceedPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
