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
// One application of a profile: the setters, a readback 100 ms later, and up to three retries in the same way. It does
// not wait: Begin sets the clocks, Step reads them back once they have had their time, so that the caller goes on
// drawing and simulating in between (D-187: the return from the system). Each readback is logged.
class ClockApply {
  public:
    enum class State { Idle, Settling, Verified, Failed };
    static constexpr unsigned kMaxAttempts = 4; // Initial application plus up to three retries.
    static constexpr std::uint32_t kSettleUs = 100000;

    void Begin(ClockProfile profile, const char *event, std::uint64_t nowUs);
    // Idle and Settling do nothing but report; Verified and Failed are returned once, then Idle.
    State Step(std::uint64_t nowUs, Log &log);
    void Cancel() { state_ = State::Idle; }
    unsigned Attempts() const { return attempt_; }

  private:
    void Set(std::uint64_t nowUs);

    ClockProfile profile_ = ClockProfile::Performance;
    const char *event_ = "";
    State state_ = State::Idle;
    unsigned attempt_ = 0;
    std::uint64_t setAtUs_ = 0;
    int results_[4] = {};
};

// The same, waiting for it. Logs the final failure. True if the readback matched. Moved here from main.cpp in M3 step
// 3.4: the startup and the live profile switch use it.
bool ApplyClockProfileWithRetry(ClockProfile profile, const char *event, Log &log);
const char *ClockProfileName(ClockProfile profile);

} // namespace platform
