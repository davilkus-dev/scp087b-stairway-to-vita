#pragma once

#include "game/game_context.h"

namespace game {

// game.bb:2121-2126 CreateObject(): New OBJECTS, obj\mesh = CreateCube(), returns the mesh (an entity). The events
// (steps 5.3, 5.4) make their doors, buttons and platforms with it. kNoEntity when the pool or the scene is full.
scene::EntityId CreateObject(GameContext &g);

} // namespace game
