#include "platform/net_system.h"

#include "platform/log.h"
#include "platform/net_ip4.h"
#include "platform/runtime.h"

#include <psp2/kernel/rng.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace platform {
namespace {

constexpr int kPoolBytes = 512 * 1024;
alignas(64) unsigned char g_pool[kPoolBytes];

// sceNetCtlInit when it is already running. The SDK header has no name for it (seen in Vita3K and in other homebrew).
constexpr unsigned kNetCtlAlreadyInitialized = 0x80412102;

std::mutex g_startLock; // held while starting: a second transport waits for the first one's start on its own thread
bool g_started = false;
std::atomic<Log *> g_log{nullptr};
std::atomic<std::uint32_t> g_suspends{0};
std::atomic<WifiState> g_wifi{WifiState::Unknown};
std::atomic<std::uint64_t> g_addresses{0}; // ip << 32 | broadcast, so that the two always belong together

bool ReadIp(int code, std::uint32_t &ip) {
    SceNetCtlInfo info;
    std::memset(&info, 0, sizeof(info));
    if (sceNetCtlInetGetInfo(code, &info) < 0) {
        return false;
    }
    // Both are text in a char[16] (psp2/net/netctl.h).
    char text[sizeof(info.ip_address) + 1] = {};
    std::memcpy(text, code == SCE_NETCTL_INFO_GET_NETMASK ? info.netmask : info.ip_address, sizeof(info.ip_address));
    std::uint16_t port = 0;
    return ParseIp4(text, ip, port);
}

} // namespace

void NetSetLog(Log *log) {
    g_log.store(log);
}

void NetLog(const char *format, ...) {
    Log *const log = g_log.load();
    if (log == nullptr) {
        return;
    }
    char line[256];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    log->Write("NET: %s\n", line);
    log->Flush();
}

bool NetStart() {
    const std::lock_guard<std::mutex> lock(g_startLock);
    if (g_started) {
        return true;
    }
    if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NET) != SCE_SYSMODULE_LOADED) {
        const int status = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
        if (status < 0) {
            NetLog("FAIL sceSysmoduleLoadModule(NET) 0x%08X", static_cast<unsigned>(status));
            return false;
        }
    }
    SceNetInitParam param;
    param.memory = g_pool;
    param.size = kPoolBytes;
    param.flags = 0;
    int status = sceNetInit(&param);
    // EBUSY: a sceNetInit has already run in this process (seen in other homebrew, the header does not say it).
    if (status < 0 && static_cast<unsigned>(status) != SCE_NET_ERROR_EBUSY) {
        NetLog("FAIL sceNetInit 0x%08X", static_cast<unsigned>(status));
        return false;
    }
    status = sceNetCtlInit();
    if (status < 0 && static_cast<unsigned>(status) != kNetCtlAlreadyInitialized) {
        NetLog("FAIL sceNetCtlInit 0x%08X", static_cast<unsigned>(status));
        return false;
    }
    g_started = true;
    NetLog("started, pool %d KiB", kPoolBytes / 1024);
    return true;
}

void NetStop() {
    const std::lock_guard<std::mutex> lock(g_startLock);
    if (!g_started) {
        return;
    }
    sceNetCtlTerm();
    const int status = sceNetTerm();
    NetLog("stopped, sceNetTerm 0x%08X", static_cast<unsigned>(status));
    g_started = false;
    g_wifi.store(WifiState::Unknown);
    g_addresses.store(0);
}

NetInfo NetReadInfo() {
    NetInfo info;
    int state = SCE_NETCTL_STATE_DISCONNECTED;
    if (sceNetCtlInetGetState(&state) >= 0) {
        info.wifi = state == SCE_NETCTL_STATE_CONNECTED      ? WifiState::Connected
                    : state == SCE_NETCTL_STATE_DISCONNECTED ? WifiState::Off
                                                             : WifiState::Connecting;
    }
    if (info.wifi == WifiState::Connected) {
        std::uint32_t mask = 0;
        if (!ReadIp(SCE_NETCTL_INFO_GET_IP_ADDRESS, info.ip) || info.ip == 0) {
            info.ip = 0;
            info.wifi = WifiState::Connecting; // no address yet: not usable
        } else if (ReadIp(SCE_NETCTL_INFO_GET_NETMASK, mask) && mask != 0) {
            info.broadcast = info.ip | ~mask;
        }
    }
    g_wifi.store(info.wifi);
    g_addresses.store(static_cast<std::uint64_t>(info.ip) << 32 | info.broadcast);
    return info;
}

NetInfo NetLastInfo() {
    NetInfo info;
    info.wifi = g_wifi.load();
    const std::uint64_t addresses = g_addresses.load();
    info.ip = static_cast<std::uint32_t>(addresses >> 32);
    info.broadcast = static_cast<std::uint32_t>(addresses);
    return info;
}

void NetNoteSuspend() {
    g_suspends.fetch_add(1);
}

std::uint32_t NetSuspendCount() {
    return g_suspends.load();
}

std::uint32_t KernelRandom() {
    std::uint32_t value = 0;
    const int status = sceKernelGetRandomNumber(&value, sizeof(value));
    if (status < 0) {
        // Never seen; the caller has no way to handle a failure, so it gets a number that at least differs each time.
        NetLog("FAIL sceKernelGetRandomNumber 0x%08X", static_cast<unsigned>(status));
        static std::atomic<std::uint32_t> count{0};
        value = static_cast<std::uint32_t>(MonotonicMicros()) * 2654435761u ^ count.fetch_add(0x9E3779B9u);
    }
    return value;
}

void NetLogMemory() {
    SceNetStatisticsInfo info;
    std::memset(&info, 0, sizeof(info));
    const int status = sceNetGetStatisticsInfo(&info, 0);
    if (status < 0) {
        NetLog("sceNetGetStatisticsInfo 0x%08X", static_cast<unsigned>(status));
        return;
    }
    NetLog("memory: library free %d, least %d of %d; kernel free %d, least %d", info.libnet_mem_free_size,
           info.libnet_mem_free_min, kPoolBytes, info.kernel_mem_free_size, info.kernel_mem_free_min);
}

} // namespace platform
