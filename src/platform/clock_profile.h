#pragma once

namespace platform {

class Log;
enum class ClockProfile { Performance, BatterySaver };

ClockProfile LoadClockProfile(Log &log);
bool ApplyClockProfile(ClockProfile profile, const char *event, Log &log);

} // namespace platform
