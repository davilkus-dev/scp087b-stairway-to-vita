#include "game/progress.h"

#include "core/save_data.h"

#include <cstring>

namespace game {

const Progress &GetProgress() {
    static Progress progress; // simulation thread only; rebuilt from the save data's state on every call
    progress.lowerSector = core::Save().Progress().reachedLowerSector != 0;
    progress.secondArea = core::Save().Progress().reachedSecondArea != 0;
    return progress;
}

void PutProgress(const GameLog &log, const char *what, const char *value) {
    core::SaveState &save = core::Save();
    if (std::strcmp(what, "sector") == 0) {
        if (std::strcmp(value, "Lower") == 0) {
            save.MarkReachedLowerSector(); // game.bb:3646-3647
        }
    } else if (std::strcmp(what, "area") == 0) {
        if (std::strcmp(value, "The Second") == 0) {
            save.MarkReachedSecondArea(); // game.bb:4040-4041
            // The first area's ending is over at this very line (the white-out and the fall to the second area, D-145):
            // the port's "ending seen" (bit 0) is set with it, in the same write.
            save.MarkEnding(0);
        }
    } else {
        log.Write("GAME: progress %s=%s (unknown key, not kept)", what, value);
        return;
    }
    // PutINIValue writes the file at once; the save data is written at the same moments (once per call, off this
    // thread).
    const bool submitted = save.Commit();
    log.Write("GAME: progress %s=%s (saved to the save data: %s)", what, value,
              submitted ? "committed" : "already stored or no writer");
}

} // namespace game
