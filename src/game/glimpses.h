#pragma once

// Glimpses (game.bb:2129-2182). M5 step 5.1 ported the CREATION (CreateGlimpse, and CreateGlimpses' sprites from the
// plan whose Rand calls generation.cpp already made); step 5.2 ports UpdateGlimpses (2137-2155, the template in
// enemy_loop.h).

#include "game/game_context.h"

namespace game {

// game.bb:2129-2135 CreateGlimpse(nx#, ny#, nz#, texture): CreateSprite, EntityTexture, ScaleSprite 0.3, 0.3,
// PositionEntity. Returns false when the glimpse pool is full (never: 93 floors).
bool CreateGlimpse(GameContext &g, float nx, float ny, float nz, scene::TextureId texture);

// Makes the sprites of `plan.glimpses` in order (the second half of game.bb:2157-2182; the first half, the Rand calls,
// is game::CreateGlimpses).
void CreateGlimpseSprites(GameContext &g);

// game.bb:2137-2155 UpdateGlimpses: a glimpse vanishes when the player is close and it is visible (and sometimes
// plays NoSFX when it is in view), or when the player is more than one floor past it.
void UpdateGlimpses(GameContext &g);

} // namespace game
