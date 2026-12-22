#pragma once

// ACT_TRICK1: M5 step 5.3. Original code: 4878-4901 (part B).
// The logic is a template over the state `S` and the host `H` (events/small_events_host.h): the game instantiates it in
// act_trick1.cpp, tests/test_events_53.py with a recording host against the original text of the same Case. Origins are
// game.bb line numbers.

#include "game/events/event_common.h"
#include "game/events/floor_env.h"

namespace game {

struct GameContext;

// What this event keeps between ticks: the 173 it made, which the rebalanced column takes away again (D-195).
struct ActTrick1State {
    int enemy = -1;
};

// part B: game.bb:4878-4901.
template <class S, class H>
void ActTrick1PlayerT(S &s, H &h, [[maybe_unused]] const Sounds &snd, [[maybe_unused]] const FloorEnv &env) {
    [[maybe_unused]] const int PlayerFloor = env.floor;
    [[maybe_unused]] const float FloorX = env.floorX, FloorY = env.floorY, FloorZ = env.floorZ;
    [[maybe_unused]] const float StartX = env.startX, EndX = env.endX; // 7.5 and 0.5 or 0.5 and 7.5 (D-182, OB-015)

    // DEVIATION(D-182, OB-022, OB-015): the original tests `Distance2 < 0.25` at FloorY-0.5, which leaves a disc of
    // radius 0.11 in the plane: the trick practically never happened. Radius 0.5, as ACT_TRICK3 (4936, 4942) writes it,
    // catches anyone walking through the side passage (0.45 in the plane, the passage leaves 0.3 either side of its
    // middle). The offsets from StartX are corrected by 0.5 so that the spots and the 173 stay in the middle of the
    // passage, where the original has them beside StartX 8 / 0.
    if (s.FloorTimer(PlayerFloor) == 1) {
        if (env.even) { // parillinen
            if (Distance2(s, h, StartX - 1.0f, FloorY - 0.5f, FloorZ - 5.0f) < 0.5f) {
                s.CurrEnemy = h.CreateEnemy(StartX - 1.0f, FloorY - 0.5f, FloorZ - s.balance.trickStart, h.TexTex173());
                if (Enemy *e = Obj(s, h, s.CurrEnemy, 4883)) {
                    e->speed = 0.01f;
                    h.EntityFX(e->obj, 8);
                }
                s.events.trick1.enemy = s.CurrEnemy;
                s.FloorTimer(PlayerFloor) = 2;
                h.PlaySound(snd.HorrorSFX[2]);
            }
        } else { // pariton
            if (Distance2(s, h, StartX + 1.0f, FloorY - 0.5f, FloorZ + 5.0f) < 0.5f) {
                s.CurrEnemy = h.CreateEnemy(StartX + 1.0f, FloorY - 0.5f, FloorZ + s.balance.trickStart, h.TexTex173());
                if (Enemy *e = Obj(s, h, s.CurrEnemy, 4891)) {
                    e->speed = 0.01f;
                    h.EntityFX(e->obj, 8);
                }
                s.events.trick1.enemy = s.CurrEnemy;
                s.FloorTimer(PlayerFloor) = 2;
                h.PlaySound(snd.HorrorSFX[2]);
            }
        }
    } else {
        // DEVIATION(D-195): rebalanced, the 173 leaves after a while (0, classic: it stays for ever). It is this
        // trick's own 173 that goes, also when another event has taken CurrEnemy meanwhile.
        if (s.balance.trickStay > 0) {
            s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1;
            if (s.FloorTimer(PlayerFloor) >= s.balance.trickStay) {
                if (s.enemies.Alive(s.events.trick1.enemy)) {
                    FreeEnemy(s, h, s.events.trick1.enemy, 4898);
                }
                s.FloorTimer(PlayerFloor) = 0;
                return;
            }
        }
        if (Enemy *e = Obj(s, h, s.CurrEnemy, 4898)) {
            if (DistanceTo(s, h, *e) < 0.8f) {
                KillPlayer(s);
            }
        }
    }
}

void ActTrick1Player(GameContext &g, const FloorEnv &env);
} // namespace game
