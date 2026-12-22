#pragma once

// Threads and core affinity for the engine (M4 step 4.3, D-141 Proposed). The only place besides main.cpp that talks to
// the Vita's thread manager (layering rule 8): engine/audio starts its control thread on core 2 and pins SoLoud's
// mixer thread there through this header, and includes no <psp2/...>.

#include <cstdint>

namespace platform {

using ThreadEntry = void (*)(void *user);

// One thread with a fixed core, started once and joined once. Core 0..2 are the three user cores (D-116).
class Thread {
  public:
    Thread() = default;
    ~Thread() { Join(); }
    Thread(const Thread &) = delete;
    Thread &operator=(const Thread &) = delete;

    // False if the core is out of range, the thread exists already, or the kernel refused (the status is logged by the
    // caller). `name` is copied by the kernel.
    bool Start(const char *name, int core, ThreadEntry entry, void *user);
    // The same below the priority of every other thread of the game: it runs only when none of those on its core wants the CPU
    // (the loader's worker, D-194).
    bool StartBackground(const char *name, int core, ThreadEntry entry, void *user);
    // Waits for the entry function to return, then deletes the thread. Safe to call twice.
    void Join();
    bool Started() const { return id_ >= 0; }

    // Entry point handed to the kernel; public only because it must be a plain function.
    static int Trampoline(unsigned int argumentBytes, void *argument);

  private:
    bool StartAt(int priority, const char *name, int core, ThreadEntry entry, void *user);
    int id_ = -1;
    ThreadEntry entry_ = nullptr;
    void *user_ = nullptr;
};

// The kernel's id of the calling thread (0 on failure).
int CurrentThreadId();
// Moves a thread of this process onto one user core (sceKernelChangeThreadCpuAffinityMask). Returns the affinity mask
// read back afterwards (a positive value, SCE_KERNEL_CPU_MASK_USER_n) or a negative kernel error.
int PinThreadToCore(int threadId, int core);
// The mask a thread has now, or a negative error. 0x00010000 << core is "core only".
int ThreadCoreMask(int threadId);
// True if the mask names exactly `core` (the kernel may report it as a user mask or as its low bits).
bool MaskIsCore(int mask, int core);
void SleepMicros(std::uint32_t micros);

} // namespace platform
