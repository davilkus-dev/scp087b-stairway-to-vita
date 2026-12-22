#pragma once

// ACT_SPIDER: M5 step 5.3. Original code: 4426-4437 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_spider.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActSpiderState {};

// part B: game.bb:4426-4437.
template <class S, class H>
void ActSpiderPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1 &&
        Distance2(s, h, EndX, FloorY, FloorZ) < 4.5f) {           // 4427 (And: both sides are plain reads)
        s.spider = h.LoadSpider();                                // 4428 LoadAnimMesh("GFX\map\spider.x")
        s.FloorTimer(PlayerFloor) = 2;                            // 4429
        h.PositionEntity(s.spider, EndX, FloorY - 0.95f, FloorZ); // 4430
        h.RotateEntity(s.spider, 0.0f, 270.0f, 0.0f);             // 4431
        h.ScaleEntity(s.spider, 0.001f, 0.001f, 0.001f);          // 4432
        h.PlaySound(snd.SpiderSFX);                               // 4433
    }
    if (s.FloorTimer(PlayerFloor) == 2) {              // 4435
        h.TranslateEntity(s.spider, 0.1f, 0.0f, 0.0f); // 4436
    }
}

void ActSpiderPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
