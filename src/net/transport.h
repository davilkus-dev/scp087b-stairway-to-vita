#pragma once

// The one interface every way to connect implements (D-200): LAN (UDP over Wi-Fi), ad-hoc between consoles, online
// through the relay server, and the virtual network of the tests. Portable C++17: no Vita header here or anywhere in
// src/net (rule 8); the sockets are in src/platform/net_*.
//
// THREADS: Send and Receive are called by the simulation thread once per tick and NEVER block and never allocate: a
// transport that needs system calls that may wait runs them on a thread of its own and hands datagrams over in rings.
// A datagram may be lost, delayed, doubled or reordered; the protocol above copes with all four.

#include <cstddef>
#include <cstdint>

namespace net {

// Where a datagram came from or goes to. Compared as a whole; what the numbers mean is the transport's business.
struct Address {
    enum class Kind : std::uint8_t { None, Ip4, Adhoc, Relay };
    Kind kind = Kind::None;
    std::uint16_t port = 0;  // UDP or PDP port, host byte order; 0 for Relay
    std::uint64_t host = 0;  // Ip4: a.b.c.d as (a << 24 | b << 16 | c << 8 | d); Adhoc: the MAC, first byte highest;
                             // Relay: the peer number in the room (0 = the host player)
    bool operator==(const Address &o) const { return kind == o.kind && port == o.port && host == o.host; }
    bool operator!=(const Address &o) const { return !(*this == o); }
    bool Valid() const { return kind != Kind::None; }
};

constexpr std::uint16_t kGamePort = 8730; // server.bb:139, 572
// The largest datagram we ever send, on every transport. (The original's own messages can be larger: receivers use
// kMaxReceive.)
constexpr std::size_t kMaxDatagram = 1200;
constexpr std::size_t kMaxReceive = 8192;

enum class TransportState : std::uint8_t {
    Opening, // the network is being set up, a name is being looked up, a room is being made or joined
    Ready,   // Send and Receive work
    Failed,  // it never got ready; Error() says why
    Lost     // it was ready and is gone (Wi-Fi off, the room closed, a suspend); Error() says why
};

enum class TransportError : std::uint8_t {
    None,
    NoNetwork,     // Wi-Fi is off or not connected
    AddressInUse,  // the port is taken
    BadAddress,    // the name or address cannot be used
    ServerSilent,  // the online server does not answer
    ServerFull,    // the online server has no room left
    RoomNotFound,  // wrong code, or the room is gone
    RoomFull,
    VersionTooOld, // the online server speaks a newer protocol
    Kicked,        // removed from the room
    RoomClosed,    // the host left
    AdhocOff,      // the ad-hoc mode could not be started
    Internal
};

class Transport {
  public:
    virtual ~Transport() = default;
    virtual TransportState State() const = 0;
    virtual TransportError Error() const = 0;
    // Once per tick, before the Receives: timers and handshakes of the transport itself. `nowMs` is a free-running
    // millisecond clock (it may wrap; only differences are used).
    virtual void Update(std::uint32_t nowMs) = 0;
    // Copies the datagram out at once. False: it was dropped (not ready, too long, the ring is full).
    virtual bool Send(const Address &to, const std::uint8_t *data, std::size_t size) = 0;
    // The next waiting datagram: its size, or 0 when nothing waits. A datagram longer than `capacity` is cut.
    virtual std::size_t Receive(Address &from, std::uint8_t *buffer, std::size_t capacity) = 0;
    // To everybody who can be reached without knowing an address (the LAN broadcast address, all ad-hoc peers).
    // False where there is no such thing (online).
    virtual bool Broadcast(const std::uint8_t *data, std::size_t size, std::uint16_t port) = 0;
    // True only on the LAN: an original Blitz3D game may be on the other side.
    virtual bool OriginalPeersPossible() const = 0;
    // The host player removes a peer for good (online: the server drops the peer's token). Others ignore it.
    virtual void DropPeer(const Address &) {}
    // A clean end: tells the relay server, closes sockets. Safe to call twice.
    virtual void Close() = 0;
};

} // namespace net
