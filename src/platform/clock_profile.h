#pragma once

#include <cstdint>

namespace platform {

class Log;
enum class ClockProfile { Performance, BatterySaver };

// The clock profile for the save data's Mode setting (core::SaveSettings::powerMode; anything but 1 is Performance, the
// default). Logs `launch time_us=... profile=...` to `log` (platform.log). M6 step 6.2 retired the M1 options.ini file.
ClockProfile ClockProfileForPowerMode(std::uint8_t powerMode, Log &log);
// The powerMode byte of the save data for a clock profile (the debug scene's profile switch stores it).
std::uint8_t PowerModeForClockProfile(ClockProfile profile);
bool ApplyClockProfile(ClockProfile profile, const char *event, unsigned attempt, Log &log);
// The initial attempt plus up to three retries (each waits 100 ms before the readback). Logs the final failure. True if
// the readback matched. Moved here from main.cpp in M3 step 3.4: the startup, the resume and the live profile switch
// use it.
bool ApplyClockProfileWithRetry(ClockProfile profile, const char *event, Log &log);
const char *ClockProfileName(ClockProfile profile);

} // namespace platform
