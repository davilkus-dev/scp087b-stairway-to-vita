#include "game/progress.h"

#include <cstring>

namespace game {
namespace {

Progress g_progress; // the one options.ini of the process; simulation thread only

} // namespace

const Progress &GetProgress() {
    return g_progress;
}

void PutProgress(const GameLog &log, const char *what, const char *value) {
    if (std::strcmp(what, "sector") == 0) {
        g_progress.lowerSector = std::strcmp(value, "Lower") == 0;
    } else if (std::strcmp(what, "area") == 0) {
        g_progress.secondArea = std::strcmp(value, "The Second") == 0;
    } else {
        log.Write("GAME: progress %s=%s (unknown key, not kept)", what, value);
        return;
    }
    log.Write("GAME: progress %s=%s (kept in memory, saving is M6)", what, value);
}

} // namespace game
