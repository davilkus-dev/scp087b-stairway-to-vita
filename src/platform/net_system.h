#pragma once

// The console's network, once for all transports (D-200): the system modules, the library's memory, the Wi-Fi state, the
// own address, random numbers. <psp2/...> stays in net_system.cpp (layering rule 8).
//
// Started by the first transport on ITS thread (loading the modules and sceNetInit may take a while) and left running
// until the game ends: a sceNetTerm in the middle of a process takes the network away from everything else that uses it.
//
// DOCUMENTED (VitaSDK headers): names, types and sizes of every call. ASSUMED: sceSysmoduleLoadModule before the first call,
// the pool needs no more than 64-byte alignment, 512 KiB are enough for one socket with a 128 KiB buffer (NetLogMemory
// writes the low-water mark: the console shows it).

#include <cstdint>

namespace platform {

class Log;

// Where the network code writes its result codes ("NET: ..."). Null (the default): nowhere. Set it before the first
// transport is made; the log must outlive every transport. platform::Log may be written from any thread.
void NetSetLog(Log *log);
void NetLog(const char *format, ...) __attribute__((format(printf, 1, 2)));

// Loads the modules, sceNetInit with a static pool, sceNetCtlInit. Any thread, may block; the second call and every later one
// only return the first one's result (a failure is tried again).
bool NetStart();
// The opposite, for the end of the process only, when no transport exists any more. Not needed for a clean exit.
void NetStop();

enum class WifiState : std::uint8_t { Unknown, Off, Connecting, Connected };

struct NetInfo {
    WifiState wifi = WifiState::Unknown;
    std::uint32_t ip = 0;        // a << 24 | b << 16 | c << 8 | d; 0 when not connected
    std::uint32_t broadcast = 0; // the subnet's broadcast address; 0 when the mask is not known
};
// Asks the system. After NetStart, on a transport's thread (nothing says that these calls return at once).
NetInfo NetReadInfo();
// What the last NetReadInfo found. Any thread, no system call: for the menus.
NetInfo NetLastInfo();

// MUST be called when the console goes to sleep or has woken up (Lifecycle::Poll, on SCE_POWER_CB_SYSTEM_SUSPEND and
// SCE_POWER_CB_SYSTEM_RESUME). Every open transport sees the changed number and becomes Lost: nothing documents what a
// socket does after a sleep, so none is used again. Not for the PS button alone: there the link is tested as always.
void NetNoteSuspend();
std::uint32_t NetSuspendCount();

// 32 random bits from the kernel (sceKernelGetRandomNumber): the function pointer the portable code takes. Any thread.
std::uint32_t KernelRandom();

// One line with the low-water marks of the network's memory.
void NetLogMemory();

} // namespace platform
