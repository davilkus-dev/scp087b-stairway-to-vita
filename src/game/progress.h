#pragma once

// What the original writes to options.ini as the player gets on (game.bb:3646-3647 `sector = "Lower"` +
// `PutINIValue("options.ini","options","sector",...)` when the transition is passed, 4040-4041 `area = "The Second"`
// when the first area's ending is over): which sections the launcher offers (plan 15.2, D-119). M5 step 5.4: the value
// is kept in memory for the rest of the process and logged as `GAME: progress <what>`; NOTHING is written to a file
// (saving is M6, `ux0:data/DAVG00087/`). Simulation thread.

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
