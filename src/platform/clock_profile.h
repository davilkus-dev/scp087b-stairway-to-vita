#pragma once

namespace platform {

class Log;
enum class ClockProfile { Performance, BatterySaver };

ClockProfile LoadAndLogClockProfile(Log &log);
bool ApplyClockProfile(ClockProfile profile, const char *event, unsigned attempt, Log &log);

} // namespace platform
