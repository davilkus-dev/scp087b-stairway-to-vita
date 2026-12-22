#pragma once

// Enemies (game.bb:1943-2040, M5 step 5.2): UpdateEnemies, CreateEnemy and the helpers the floor events (steps 5.3 and
// 5.4) use for the original's object variables. The logic is the template in enemy_loop.h, proven against the original
// text; this file is the game's instantiation over the scene, the collision world, the audio and the RNG.
//
// HOW THE EVENTS HOLD ENEMIES. `CurrEnemy`, `EnemyMental`, `EnemyRedmist`, `EnemyClothwander` .. `EnemyClothwander4`
// are object variables (`Global CurrEnemy.ENEMIES`): in GameState they are int handles of the enemy pool, -1 = Null.
// Write the original's lines like this (the handle of a deleted enemy stays in the variable and reads as Null, as in
// Blitz):
//
//     CurrEnemy = CreateEnemy(endx, FloorY-0.5, FloorZ, mental) : CurrEnemy\speed = 0.013
//   g.s.CurrEnemy = CreateEnemy(g, endX, floorY - 0.5f, floorZ, g.res.mental);
//   if (Enemy *e = EnemyOf(g.s, g.s.CurrEnemy)) { e->speed = 0.013f; }            // `CurrEnemy\speed = ...`
//
//     If CurrEnemy <> Null Then FreeEntity CurrEnemy\collider : FreeEntity CurrEnemy\obj : Delete CurrEnemy
//   if (EnemyOf(g.s, g.s.CurrEnemy) != nullptr) { DeleteEnemy(g, g.s.CurrEnemy); }  // or call DeleteEnemy directly
//
// A field of Null stops the original ("Object does not exist"); EnemyOf answers nullptr there and the event must not
// dereference it. CreateEnemy answers -1 (and logs it) when the pool of 16 or the animator pool is full: the original
// has no limit; docs/ARCHITECTURE.md "Enemies" counts the worst case of the events (at most 12 at once).

#include "game/game_context.h"

namespace game {

// game.bb:2002-2040 CreateEnemy.ENEMIES(nx#, ny#, nz#, texture): a mental.b3d model (scale 0.15) with its own animator,
// a collider pivot (type hit_player, radii 0.2 / 0.5) and a sound emitter pivot. `texture` is one of g.res.mental,
// tex173, eyekiller, clothwandertex, unknownTex. Returns the pool handle, or -1 (Null) if nothing could be made.
int CreateEnemy(GameContext &g, float nx, float ny, float nz, scene::TextureId texture);

// `If handle <> Null`: the enemy the handle names, or nullptr for Null (-1), a deleted enemy or a stale handle.
inline Enemy *EnemyOf(GameState &s, int handle) {
    return s.enemies.Get(handle);
}

// The events' `FreeEntity enemy\collider : FreeEntity enemy\obj : Delete enemy` (game.bb:3019-3021 and 70 more places).
// Deleting Null or a dead enemy does nothing. DEVIATION(D-143): the sound emitter pivot is freed too (the original
// leaks it; it is a pivot that nothing refers to, so only the finite entity pool of the port is affected).
void DeleteEnemy(GameContext &g, int handle);

// OB-045 (D-195, both balances; port only, game/leftover_enemies.h): removes the monsters no event can reach any more,
// two floors behind the player, with their sounds. Run calls it after UpdateFloors.
void PruneLeftoverEnemies(GameContext &g);

// game.bb:1943-2000 UpdateEnemies; the call site is the main loop at 1209-1211.
void UpdateEnemies(GameContext &g);

} // namespace game
