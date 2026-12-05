#pragma once

// What the original writes to options.ini as the player gets on (game.bb:3646-3647 `sector = "Lower"` +
// `PutINIValue("options.ini","options","sector",...)` when the transition is passed, 4040-4041 `area = "The Second"`
// when the first area's ending is over): which sections the launcher offers (plan 15.2, D-119). M6 step 6.2: the two
// values live in the save data (core/save_data.h, the progress block of plan section 19) and PutProgress commits them at
// the moments the original writes its options.ini (3647, 4041); logged as `GAME: progress <what>`. Simulation thread.

#include "game/game_log.h"

namespace game {

struct Progress {
    bool lowerSector = false; // options.ini [options] sector = Lower
    bool secondArea = false;  // options.ini [options] area = The Second
};

const Progress &GetProgress();
// PutINIValue("options.ini", "options", `what`, `value`) for the two keys the game writes: "sector" and "area". Logs
// `GAME: progress sector=Lower` / `GAME: progress area=The Second`; any other key is logged as unknown.
void PutProgress(const GameLog &log, const char *what, const char *value);

} // namespace game
