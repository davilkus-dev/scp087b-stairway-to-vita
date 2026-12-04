#include "game/events/event_host.h"

namespace game {

// An enemy variable that is Null where the original reads a field of it stops the original ("Object does not exist");
// the port leaves the statement out and says so, at most a few times (a stuck handler would write every tick).
void EventHost::NullEnemy(const char *where) {
    // The same line and the same once-per-place rule as SmallEventsHost::NullObject (5.3): D-144 item 1 is the policy.
    static const char *reported[64];
    static int count = 0;
    for (int k = 0; k < count; ++k) {
        if (std::strcmp(reported[k], where) == 0) {
            return;
        }
    }
    if (count < 64) {
        reported[count++] = where; // `where` is always a string literal
    }
    g_.log.Write("GAME: event touched a deleted enemy at %s (the original stops there; the statement is skipped)",
                 where);
}

} // namespace game
