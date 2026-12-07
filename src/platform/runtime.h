#pragma once

#include <cstdint>

namespace platform {

std::uint64_t MonotonicMicros();
// Microseconds since the process was created (sceKernelGetProcessTimeWide): the clock of the boot timings (M6 step 6.6,
// "BOOT:" lines of boot.log), so that "time to the first frame" counts from the start of main().
std::uint64_t ProcessMicros();
// Ends the process cleanly (sceKernelExitProcess(0)): the way out of a failed prerequisite check and of a quit during the
// boot. The caller has flushed its logs and the save data.
[[noreturn]] void ExitApp();
void WaitForEvents(std::uint32_t micros);
void KeepScreenAwake();

struct PadState {
    std::uint32_t buttons = 0;
    std::uint8_t lx = 128;
    std::uint8_t ly = 128;
    std::uint8_t rx = 128;
    std::uint8_t ry = 128;
};

int InitPad();
PadState ReadPad();

struct AppStatus {
    const char *pauseReason;
    int error;
    bool resumed;
    bool quit;
};

// Create, poll and destroy on the simulation thread, the owner of the power callback.
class Lifecycle {
  public:
    Lifecycle() = default;
    ~Lifecycle();
    Lifecycle(const Lifecycle &) = delete;
    Lifecycle &operator=(const Lifecycle &) = delete;

    int Init();
    AppStatus Poll();

  private:
    static int OnPowerEvent(int notifyId, int count, int flags, void *context);
    int callback_ = -1;
    unsigned powerEvents_ = 0;
    bool systemSuspended_ = false;
    bool appActive_ = true;
};

} // namespace platform
