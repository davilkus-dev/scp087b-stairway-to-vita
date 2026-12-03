#pragma once

// What every piece of ported game logic that is not a pure rule gets handed: the Globals, the scene, the collision
// world, the floors, the RNG, the audio and the loaded resources. M5 step 5.1. One of these is built per tick by
// game::Run (it holds only references; building it costs nothing).
//
// An event handler (game/events/act_*.cpp) reads like the original: `g.s.FloorTimer(i)` is FloorTimer(i),
// `g.s.collider` is `collider`, `g.audio.PlaySound(g.snd.StoneSFX)` is PlaySound(StoneSFX), `g.rng.Rand(1, 3)` is
// Rand(1,3) (the order of the Rand calls is part of the result; never draw one that the original does not),
// `g.scene.PositionEntity(...)`. Everything runs on the simulation thread.

#include "core/blitz_primitives.h"
#include "engine/collision/world.h"
#include "engine/scene/scene.h"
#include "game/floor_stack.h"
#include "game/game_audio.h"
#include "game/game_log.h"
#include "game/player_loop.h"
#include "game/resources.h"
#include "game/sound_ids.h"
#include "game/state.h"

namespace game {

struct GameContext {
    GameState &s;
    scene::Scene &scene;
    collision::World &world;
    FloorStack &floors;
    core::blitz::Random &rng;
    GameAudio &audio;
    const Sounds &snd;
    const GameResources &res;
    const PlayerSettings &cfg; // Brightness, InvertMouse (the options.ini values the loop reads)
    GameLog &log;
};

} // namespace game
