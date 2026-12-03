#pragma once

// Glimpses (game.bb:2129-2182). M5 step 5.1 ports the CREATION (CreateGlimpse, and CreateGlimpses' sprites from the
// plan whose Rand calls generation.cpp already made); UpdateGlimpses (2137-2155) is a STUB for step 5.2.

#include "game/game_context.h"

namespace game {

// game.bb:2129-2135 CreateGlimpse(nx#, ny#, nz#, texture): CreateSprite, EntityTexture, ScaleSprite 0.3, 0.3,
// PositionEntity. Returns false when the glimpse pool is full (never: 93 floors).
bool CreateGlimpse(GameContext &g, float nx, float ny, float nz, scene::TextureId texture);

// Makes the sprites of `plan.glimpses` in order (the second half of game.bb:2157-2182; the first half, the Rand calls,
// is game::CreateGlimpses).
void CreateGlimpseSprites(GameContext &g);

// game.bb:2137-2155 UpdateGlimpses. Step 5.2 ports it; 5.1 does nothing, so the sprites stay where they were made.
void UpdateGlimpses(GameContext &g);

} // namespace game
