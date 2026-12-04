#pragma once

// UpdateFloors (game.bb:2885-5339): the dispatcher of the floor events. M5 step 5.1 ports its skeleton: the loop over
// every floor with a running timer (part A), the player's floor (part B), the locals of each part (FloorEnv) and the
// calls, in the original's order and under the original's conditions. Every event's own code is a handler in
// game/events/act_<name>.cpp: empty in 5.1, filled by steps 5.3 and 5.4 without touching this file.

#include "game/game_context.h"

namespace game {

// Called once per tick at game.bb:1264 (solo). `resumeFloor` is M5 step 5.4's hook for the blocking loops of the
// endings (docs/ARCHITECTURE.md "Sequences"): -1 for a normal call. After the loop the run calls it again with the
// floor whose handler started the loop; part A then goes on from that floor (its handler carries on after the loop),
// over the floors after it, and part B follows, as in the original, which never left the iteration.
void UpdateFloors(GameContext &g, int resumeFloor = -1);

// True while a handler has started a blocking loop of the original (the white-out of the first ending, the credits of
// the second): UpdateFloors returned in the middle of the tick and the run owes the rest of it after the loop.
bool SequencePending(const GameState &s);

} // namespace game
