#pragma once

// ACT_BLUR: M5 step 5.3. Original code: 5154-5171 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_blur.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks. The original keeps it in Globals and FloorTimer: nothing more is needed.
struct ActBlurState {};

// part B: game.bb:5154-5171.
template <class S, class H>
void ActBlurPlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    if (s.FloorTimer(PlayerFloor) == 1) { // 5155
        s.DO_ANIMATION = true;            // 5156
        // 5157-5161: the two branches of `If Floor(PlayerFloor/2.0)=Ceil(PlayerFloor/2.0)` are the same line
        s.CurrEnemy = h.CreateEnemy(1.55f, FloorY + 0.8f, -15.45f, h.TexEyekiller());
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5162)) {
            h.EntityFX(e->obj, 8); // 5162
            e->speed = 0.0f;       // 5163
        }
        s.FloorTimer(PlayerFloor) = 2; // 5164
    }
    // 5166: `FloorTimer = 2 And Distance2(EntityX(CurrEnemy\collider), ...) < 5.0`: And does not short-circuit
    if (Enemy *e = Obj(s, h, s.CurrEnemy, 5166)) {
        if (s.FloorTimer(PlayerFloor) == 2 && DistanceTo(s, h, *e) < 5.0f) {
            s.BlurTimer = 270.0f; // 5167
        }
    }
    if (!h.ChannelPlaying(s.SoundChannel)) { // 5169
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 5170)) {
            s.SoundChannel = h.EmitSound(snd.EyeKillerSFX, e->collider); // 5170
        }
    }
}

void ActBlurPlayer(GameContext &g, const FloorEnv &env);
} // namespace game
