#pragma once

// Loads every sound of game.bb:517-615 into game::Sounds (sound_ids.h) through the engine audio. M5 step 5.1.

#include "game/game_audio.h"
#include "game/sound_ids.h"
#include "platform/log.h"

namespace game {

// game.bb:520-615. Needs a bound GameAudio (without one every id stays 0 and `missing` counts them).
void LoadGameSounds(GameAudio &audio, Sounds &out, platform::Log &log);

} // namespace game
