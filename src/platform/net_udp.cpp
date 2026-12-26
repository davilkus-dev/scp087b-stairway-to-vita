#include "platform/net_udp.h"

#include "platform/net_ip4.h"
#include "platform/net_system.h"
#include "platform/runtime.h"

#include <psp2/net/net.h>

#include <cstring>

namespace platform {
namespace {

constexpr int kCore = 2; // with the audio threads, which are idle most of the time; the simulation is on 1, the renderer on 0
constexpr std::uint32_t kPollMicros = 2000;
constexpr std::uint64_t kCheckMicros = 500 * 1000;
constexpr int kReceiveBufferBytes = 128 * 1024;
constexpr int kMaxPerRound = 64; // datagrams taken in before the queued ones are sent again

SceNetSockaddrIn SocketAddress(std::uint32_t ip, std::uint16_t port) {
    SceNetSockaddrIn address;
    std::memset(&address, 0, sizeof(address));
    address.sin_len = sizeof(address);
    address.sin_family = SCE_NET_AF_INET;
    address.sin_port = sceNetHtons(port);
    address.sin_addr.s_addr = sceNetHtonl(ip);
    return address;
}

} // namespace

UdpTransport::UdpTransport(const UdpOptions &options) : options_(options), suspends_(NetSuspendCount()) {
    if (!thread_.Start("net_udp", kCore, Entry, this)) {
        End(net::TransportError::Internal);
        finished_.store(true, std::memory_order_release);
    }
}

UdpTransport::~UdpTransport() {
    UdpTransport::Close();
    thread_.Join();
}

void UdpTransport::Update(std::uint32_t nowMs) {
    if (lookup_.load(std::memory_order_acquire) != LookupState::Running) {
        lookupTimed_ = false;
        return;
    }
    if (!lookupTimed_) {
        lookupTimed_ = true;
        lookupAborted_ = false;
        lookupStartMs_ = nowMs;
    } else if (!lookupAborted_ && nowMs - lookupStartMs_ >= kLookupMs) {
        const int resolver = resolver_.load(std::memory_order_acquire);
        if (resolver >= 0) {
            lookupAborted_ = true;
            sceNetResolverAbort(resolver, 0);
        }
    }
}

bool UdpTransport::Broadcast(const std::uint8_t *data, std::size_t size, std::uint16_t port) {
    return options_.broadcast && port != 0 && RingedTransport::Broadcast(data, size, port);
}

void UdpTransport::Close() {
    if (Quit()) {
        return;
    }
    AskToQuit();
    // The flag keeps the abort for a lookup that starts right after it (the name of the flag says so, nothing more).
    const int resolver = resolver_.load(std::memory_order_acquire);
    if (resolver >= 0) {
        sceNetResolverAbort(resolver, SCE_NET_RESOLVER_ABORT_FLAG_NTOA_PRESERVATION);
    }
}

bool UdpTransport::StartLookup(const char *host, std::uint16_t port) {
    const std::size_t length = std::strlen(host);
    if (lookup_.load(std::memory_order_acquire) != LookupState::Idle || length == 0 || length >= kMaxHostName) {
        return false;
    }
    std::memcpy(lookupHost_, host, length + 1);
    lookupAddress_ = net::Address{};
    lookupAddress_.port = port;
    lookupTimed_ = false;
    lookup_.store(LookupState::Running, std::memory_order_release);
    return true;
}

UdpTransport::LookupState UdpTransport::PollLookup(net::Address &found) {
    const LookupState state = lookup_.load(std::memory_order_acquire);
    if (state == LookupState::Running && Finished()) {
        lookup_.store(LookupState::Idle, std::memory_order_release); // the thread has ended: nobody else touches it
        return LookupState::NotFound;
    }
    if (state == LookupState::Found) {
        found = lookupAddress_;
    }
    if (state == LookupState::Found || state == LookupState::NotFound) {
        lookup_.store(LookupState::Idle, std::memory_order_release);
    }
    return state;
}

// ---------------------------------------------------------------------------------------------------------------------
// The transport's own thread.

void UdpTransport::Run() {
    if (!NetStart()) {
        End(net::TransportError::Internal);
    } else if (WaitForWifi() && OpenSocket()) {
        SetReady();
        Work();
        NetLogMemory();
    }
    if (socket_ >= 0) {
        const int status = sceNetSocketClose(socket_);
        NetLog("udp: closed 0x%08X", static_cast<unsigned>(status));
        socket_ = -1;
    }
    finished_.store(true, std::memory_order_release);
}

bool UdpTransport::WaitForWifi() {
    const std::uint64_t startUs = MonotonicMicros();
    for (;;) {
        if (Quit()) {
            return false;
        }
        const NetInfo info = NetReadInfo();
        if (info.wifi == WifiState::Connected) {
            ip_ = info.ip;
            broadcastIp_ = info.broadcast;
            return true;
        }
        const std::uint64_t limitMs =
            static_cast<std::uint64_t>(options_.wifiWaitMs) * (info.wifi == WifiState::Connecting ? 3 : 1);
        if (MonotonicMicros() - startUs >= limitMs * 1000 || NetSuspendCount() != suspends_) {
            NetLog("udp: no Wi-Fi (state %d)", static_cast<int>(info.wifi));
            End(net::TransportError::NoNetwork);
            return false;
        }
        SleepMicros(100 * 1000);
    }
}

bool UdpTransport::OpenSocket() {
    socket_ = sceNetSocket("game_udp", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, SCE_NET_IPPROTO_UDP);
    if (socket_ < 0) {
        NetLog("FAIL sceNetSocket 0x%08X", static_cast<unsigned>(socket_));
        End(net::TransportError::Internal);
        return false;
    }
    const int on = 1;
    int status = sceNetSetsockopt(socket_, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &on, sizeof(on));
    if (status < 0) { // the thread would hang in the first receive
        NetLog("FAIL SO_NBIO 0x%08X", static_cast<unsigned>(status));
        End(net::TransportError::Internal);
        return false;
    }
    if (options_.broadcast) {
        status = sceNetSetsockopt(socket_, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &on, sizeof(on));
        if (status < 0) {
            NetLog("SO_BROADCAST 0x%08X: no search on the LAN", static_cast<unsigned>(status));
        }
    }
    const int bytes = kReceiveBufferBytes;
    status = sceNetSetsockopt(socket_, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVBUF, &bytes, sizeof(bytes));
    if (status < 0) {
        NetLog("SO_RCVBUF 0x%08X: the system's size stays", static_cast<unsigned>(status));
    }

    SceNetSockaddrIn address = SocketAddress(SCE_NET_INADDR_ANY, options_.port);
    status = sceNetBind(socket_, reinterpret_cast<const SceNetSockaddr *>(&address), sizeof(address));
    if (status < 0) {
        NetLog("FAIL sceNetBind port %u 0x%08X", static_cast<unsigned>(options_.port), static_cast<unsigned>(status));
        End(static_cast<unsigned>(status) == SCE_NET_ERROR_EADDRINUSE ? net::TransportError::AddressInUse
                                                                    : net::TransportError::Internal);
        return false;
    }
    std::uint16_t port = options_.port;
    unsigned int length = sizeof(address);
    if (port == 0 && sceNetGetsockname(socket_, reinterpret_cast<SceNetSockaddr *>(&address), &length) >= 0) {
        port = sceNetNtohs(address.sin_port);
    }
    boundPort_.store(port, std::memory_order_release);
    char text[kIp4TextBytes];
    FormatIp4(ip_, port, text);
    NetLog("udp: open on %s, broadcast %s", text, options_.broadcast ? "on" : "off");
    return true;
}

void UdpTransport::Work() {
    nextCheckUs_ = MonotonicMicros() + kCheckMicros;
    while (State() == net::TransportState::Ready) {
        if (lookup_.load(std::memory_order_acquire) == LookupState::Running) {
            LookUp();
        }
        SendQueued();
        ReceiveWaiting();
        CheckLink();
        SleepMicros(kPollMicros);
    }
    if (Quit()) {
        SendQueued(); // the goodbye that was queued just before Close()
    }
}

void UdpTransport::SendQueued() {
    net::Address to;
    while (const std::size_t size = out_.Pop(to, buffer_, sizeof(buffer_))) {
        if (to.kind == net::Address::Kind::Ip4) {
            SendTo(static_cast<std::uint32_t>(to.host), to.port, size);
        } else if (!to.Valid()) { // everybody
            SendTo(SCE_NET_INADDR_BROADCAST, to.port, size);
            if (broadcastIp_ != 0 && broadcastIp_ != SCE_NET_INADDR_BROADCAST) {
                SendTo(broadcastIp_, to.port, size);
            }
        }
    }
}

void UdpTransport::SendTo(std::uint32_t ip, std::uint16_t port, std::size_t size) {
    const SceNetSockaddrIn address = SocketAddress(ip, port);
    const int status = sceNetSendto(socket_, buffer_, static_cast<unsigned int>(size), 0,
                                    reinterpret_cast<const SceNetSockaddr *>(&address), sizeof(address));
    if (status < 0 && Dead(status, "sceNetSendto")) {
        End(net::TransportError::NoNetwork);
    } // any other error: this datagram is lost, which the protocol copes with
}

void UdpTransport::ReceiveWaiting() {
    for (int i = 0; i < kMaxPerRound; ++i) {
        SceNetSockaddrIn from;
        std::memset(&from, 0, sizeof(from));
        unsigned int length = sizeof(from);
        const int size = sceNetRecvfrom(socket_, buffer_, sizeof(buffer_), 0, reinterpret_cast<SceNetSockaddr *>(&from), &length);
        if (size < 0) {
            if (Dead(size, "sceNetRecvfrom")) {
                End(net::TransportError::NoNetwork);
            }
            return;
        }
        const std::uint32_t ip = sceNetNtohl(from.sin_addr.s_addr);
        const std::uint16_t port = sceNetNtohs(from.sin_port);
        if (size == 0 || (ip == ip_ && port == BoundPort())) { // empty, or our own broadcast
            continue;
        }
        in_.Push(Ip4Address(ip, port), buffer_, static_cast<std::size_t>(size));
    }
}

void UdpTransport::CheckLink() {
    if (NetSuspendCount() != suspends_) {
        NetLog("udp: the console slept, the socket is given up");
        End(net::TransportError::NoNetwork);
        return;
    }
    const std::uint64_t nowUs = MonotonicMicros();
    if (nowUs < nextCheckUs_) {
        return;
    }
    nextCheckUs_ = nowUs + kCheckMicros;
    const NetInfo info = NetReadInfo();
    if (info.wifi != WifiState::Connected) {
        if (++misses_ >= 2) { // one odd answer does not end a session
            NetLog("udp: Wi-Fi gone (state %d)", static_cast<int>(info.wifi));
            End(net::TransportError::NoNetwork);
        }
        return;
    }
    misses_ = 0;
    if (info.ip != ip_) {
        NetLog("udp: another own address, the socket is given up");
        End(net::TransportError::NoNetwork);
    }
}

void UdpTransport::LookUp() {
    std::uint32_t ip = 0;
    std::uint16_t ignored = 0;
    bool found = ParseIp4(lookupHost_, ip, ignored) && std::strchr(lookupHost_, ':') == nullptr;
    if (!found) {
        const int resolver = sceNetResolverCreate("game_dns", nullptr, 0);
        if (resolver >= 0) {
            resolver_.store(resolver, std::memory_order_release);
            SceNetInAddr address;
            address.s_addr = 0;
            int status = SCE_NET_EINTR;
            if (!Quit()) {
                // Zeros: the system's own time-out and retries, as the VitaSDK's gethostbyname does. The unit of the
                // time-out is not documented; Update() ends a lookup that takes too long.
                status = sceNetResolverStartNtoa(resolver, lookupHost_, &address, 0, 0, 0);
            }
            resolver_.store(-1, std::memory_order_release);
            sceNetResolverDestroy(resolver);
            found = status == 0 && address.s_addr != 0;
            ip = sceNetNtohl(address.s_addr);
            NetLog("udp: name lookup 0x%08X", static_cast<unsigned>(status));
        } else {
            NetLog("FAIL sceNetResolverCreate 0x%08X", static_cast<unsigned>(resolver));
        }
    }
    if (found) {
        lookupAddress_.kind = net::Address::Kind::Ip4;
        lookupAddress_.host = ip;
    }
    lookup_.store(found ? LookupState::Found : LookupState::NotFound, std::memory_order_release);
}

// True when the error says that the socket itself is gone. Everything else (nothing waiting, no buffer, an unreachable or
// refusing peer) concerns one datagram; whether the network is still there is CheckLink's question.
bool UdpTransport::Dead(int status, const char *call) {
    const unsigned code = static_cast<unsigned>(status);
    if (code == SCE_NET_ERROR_EAGAIN) {
        return false;
    }
    if (status != lastError_) { // each new kind once, not 500 lines a second
        lastError_ = status;
        NetLog("udp: %s 0x%08X", call, code);
    }
    return code == SCE_NET_ERROR_EBADF || code == SCE_NET_ERROR_ENOTSOCK || code == SCE_NET_ERROR_ERESUME ||
           code == SCE_NET_ERROR_EADHOC || code == SCE_NET_ERROR_EDISABLEDIF || code == SCE_NET_ERROR_ENOTINIT;
}

} // namespace platform
