#pragma once

// UDP over Wi-Fi (D-200): the LAN transport, and the socket under the online server's transport. <psp2/...> stays in
// net_udp.cpp (layering rule 8).
//
// One thread per object does every system call: it starts the network, waits for the Wi-Fi, opens the socket, looks up names,
// and then every 2 ms sends what the simulation has queued and takes in what has arrived (a non-blocking socket). A sleep
// and not sceNetEpollWait, because a waiting epoll cannot be woken by a queued datagram in a documented way; the simulation
// reads once per 16.7 ms tick, so 2 ms cost nothing that can be seen.
//
// LIFE: the constructor starts the thread and returns at once (Opening). Lost and Failed are final; make a new object to try again.
// Lost comes with a sleep of the console (NetNoteSuspend), with Wi-Fi gone for a second, with another own address, or when the
// socket reports that it is dead. Close() returns at once; the thread still sends what is queued (a goodbye) and ends within
// milliseconds. The destructor waits for it: to be sure that no tick waits, destroy the object when Finished() is true.
// About 105 KiB with the rings: static or allocated before the game, never on a stack.
//
// DOCUMENTED: calls, structures, error names (psp2/net/net.h); errors are the return value. Confirmed by the VitaSDK's own
// C library and by other homebrew, not by the header: SO_NBIO, SO_BROADCAST, zero for the resolver's time-out and retries.
// ONLY THE CONSOLE SHOWS: what a socket returns after a sleep, how long the thread runs behind the LiveArea, whether an
// access point passes broadcasts on (many do not: typing an address must stay possible).

#include "platform/net_ring.h"
#include "platform/thread.h"

#include <atomic>
#include <cstdint>

namespace platform {

struct UdpOptions {
    std::uint16_t port = 0;  // 0: any free one (a client); net::kGamePort for a host. Taken: Failed, AddressInUse
    bool broadcast = true;   // false for the online server: Broadcast() is refused and OriginalPeersPossible() is false
    std::uint32_t wifiWaitMs = 5000; // how long to wait while Wi-Fi is off (three times as long while it connects)
};

class UdpTransport final : public RingedTransport {
  public:
    explicit UdpTransport(const UdpOptions &options);
    ~UdpTransport() override;
    UdpTransport(const UdpTransport &) = delete;
    UdpTransport &operator=(const UdpTransport &) = delete;

    // Stops a name lookup that takes longer than kLookupMs.
    void Update(std::uint32_t nowMs) override;
    // To 255.255.255.255 and to the subnet's own broadcast address: a receiver may get it twice.
    bool Broadcast(const std::uint8_t *data, std::size_t size, std::uint16_t port) override;
    bool OriginalPeersPossible() const override { return options_.broadcast; }
    void Close() override;
    bool Finished() const { return finished_.load(std::memory_order_acquire); }

    std::uint16_t BoundPort() const { return boundPort_.load(std::memory_order_acquire); } // 0 before Ready

    // A name ("play.example.org") or "a.b.c.d", without a port in the text. One at a time: false while one is running or
    // the text is too long. May be asked while Opening: it then runs as soon as the socket is open. Nothing is
    // received while a name is looked up.
    static constexpr std::uint32_t kLookupMs = 15000;
    static constexpr std::size_t kMaxHostName = 256; // SCE_NET_RESOLVER_HOSTNAME_LEN_MAX and the zero
    enum class LookupState : std::uint8_t { Idle, Running, Found, NotFound };
    bool StartLookup(const char *host, std::uint16_t port);
    // Found and NotFound are reported once, then it is Idle again. A transport that ended reports NotFound.
    LookupState PollLookup(net::Address &found);

  private:
    static void Entry(void *self) { static_cast<UdpTransport *>(self)->Run(); }
    void Run();
    bool WaitForWifi();
    bool OpenSocket();
    void Work();
    void SendQueued();
    void SendTo(std::uint32_t ip, std::uint16_t port, std::size_t size);
    void ReceiveWaiting();
    void CheckLink();
    void LookUp();
    bool Dead(int status, const char *call);

    const UdpOptions options_;
    const std::uint32_t suspends_;
    int socket_ = -1;
    std::uint32_t ip_ = 0, broadcastIp_ = 0;
    std::uint64_t nextCheckUs_ = 0;
    int misses_ = 0;
    int lastError_ = 0;
    std::atomic<std::uint16_t> boundPort_{0};
    std::atomic<bool> finished_{false};

    // The lookup: the simulation writes the question while Idle, the thread the answer while Running.
    std::atomic<LookupState> lookup_{LookupState::Idle};
    std::atomic<int> resolver_{-1};
    char lookupHost_[kMaxHostName] = {};
    net::Address lookupAddress_;
    std::uint32_t lookupStartMs_ = 0;
    bool lookupTimed_ = false, lookupAborted_ = false; // the simulation's

    std::uint8_t buffer_[net::kMaxReceive];
    Thread thread_;
};

} // namespace platform
