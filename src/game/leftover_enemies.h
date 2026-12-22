#pragma once

// OB-045 (D-195, both balances): a monster that outlived its event is taken away once the player is two floors further.
//
// In the original the kill test belongs to the event, not to the monster. Some events never remove theirs (TRICK1,
// TRICK2, TRICK3 and HALLWAYTRAP when the floor is left in time, BLUR, CELL, CELL_2, GORIGHT, ...), and all share the
// one `CurrEnemy`, so a second event forgets the first one's monster: it follows the player for good and can do
// nothing (docs/research/BALANCE.md, section B). This is a step of the port after UpdateFloors; the original has none.
//
// An enemy remembers the floor and event that created it (enemy_loop.h). It is left over when the player is at least
// two floors below that floor, unless its event still works from anywhere and still holds it:
//   * events of UpdateFloors part A that run for their floor wherever the player is, while their FloorTimer runs:
//     their monster stays for as long as one of the enemy variables names it;
//   * every other event only runs with the player on (or beside) its floor, which two floors further it is not.
// Removing draws no random number. Enemies made outside an event (the debug spawner) are never removed.

#include "game/act.h"
#include "game/state.h"

namespace game {

// True for the events whose part A runs for their floor whatever floor the player is on (game.bb:2905-4376): their
// monster can still reach, or be removed by, the event. SUDDEN_ATTACK, BROKENROOM and ILLUSIONS(_2) are not among them:
// their handlers test PlayerFloor first.
constexpr bool EventRunsFromAnyFloor(int act) {
    switch (act) {
    case ACT_ATTENTION:
    case ACT_MENTAL_TRAP:
    case ACT_LIGHTS:
    case ACT_RUN:
    case ACT_RUN_2:
    case ACT_RUN_3:
    case ACT_RUN_4:
    case ACT_173:
    case ACT_173_2:
    case ACT_BIGSTAIRSROOM:
    case ACT_TRAP:
    case ACT_WAIT:
    case ACT_TRANSITION:
    case ACT_ENDING:
    case ACT_ENDING_2:
        return true;
    default:
        return false;
    }
}

// The original's enemy variables (game.bb:504, 637-642).
inline void EnemyVariables(GameState &s, int *(&out)[7]) {
    out[0] = &s.CurrEnemy;
    out[1] = &s.EnemyMental;
    out[2] = &s.EnemyRedmist;
    out[3] = &s.EnemyClothwander;
    out[4] = &s.EnemyClothwander2;
    out[5] = &s.EnemyClothwander3;
    out[6] = &s.EnemyClothwander4;
}

inline bool IsLeftoverEnemy(GameState &s, int handle) {
    const Enemy *e = s.enemies.Get(handle);
    if (e == nullptr || e->homeFloor < 0 || s.PlayerFloor < e->homeFloor + 2) {
        return false;
    }
    if (EventRunsFromAnyFloor(e->homeAct) && s.FloorTimer(e->homeFloor) > 0) {
        int *variables[7];
        EnemyVariables(s, variables);
        for (const int *v : variables) {
            if (*v == handle) {
                return false; // its event is running and still has it
            }
        }
    }
    return true;
}

// `remove(handle)` frees the enemy (entities, sounds, pool entry). The variables that named it are Null afterwards, so
// that no handle of a removed enemy stays behind.
template <class Remove> void RemoveLeftoverEnemies(GameState &s, Remove remove) {
    for (int ref = s.enemies.First(); ref >= 0; ref = s.enemies.Next(ref)) {
        if (!IsLeftoverEnemy(s, ref)) {
            continue;
        }
        remove(ref);
        int *variables[7];
        EnemyVariables(s, variables);
        for (int *v : variables) {
            if (*v == ref) {
                *v = -1;
            }
        }
    }
}

} // namespace game
