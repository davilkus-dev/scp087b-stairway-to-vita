#pragma once

namespace platform {

class Log;
enum class ClockProfile { Performance, BatterySaver };

ClockProfile LoadAndLogClockProfile(Log &log);
bool ApplyClockProfile(ClockProfile profile, const char *event, unsigned attempt, Log &log);
// The initial attempt plus up to three retries (each waits 100 ms before the readback). Logs the final failure. True if
// the readback matched. Moved here from main.cpp in M3 step 3.4: the startup, the resume and the live profile switch
// use it.
bool ApplyClockProfileWithRetry(ClockProfile profile, const char *event, Log &log);
const char *ClockProfileName(ClockProfile profile);

} // namespace platform
