#include "game/events/event_host.h"

namespace game {

// An enemy variable that is Null where the original reads a field of it stops the original ("Object does not exist");
// the port leaves the statement out and says so, at most a few times (a stuck handler would write every tick).
void EventHost::NullEnemy(const char *where) {
    static int logged = 0;
    if (logged < 12) {
        ++logged;
        g_.log.Write("GAME: FAIL %s: an enemy variable is Null (the original stops here; the statement is left out)",
                     where);
    }
}

} // namespace game
