#pragma once

// A network for the tests (D-200): several endpoints, a clock that only moves when told to, and seeded loss, delay with
// jitter, reordering and duplicates. The same seed and the same calls give the same run on every machine. Not part of the
// game. All memory is taken in the constructor.

#include "net/random.h"
#include "net/transport.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace net {

// How a datagram travels. Times in milliseconds, chances in thousandths.
struct LinkQuality {
    std::uint32_t delayMs = 0;
    std::uint32_t jitterMs = 0;         // 0..jitterMs more, drawn per datagram: more than the sending gap reorders
    std::uint32_t lossPerMille = 0;
    std::uint32_t duplicatePerMille = 0; // sent twice, each with its own jitter
    std::uint32_t reorderPerMille = 0;   // held back by reorderMs, so that later ones overtake it
    std::uint32_t reorderMs = 0;
};

struct TrafficCount {
    std::uint64_t sentPackets = 0, sentBytes = 0;         // given to Send, before any loss
    std::uint64_t receivedPackets = 0, receivedBytes = 0; // handed out by Receive
    std::uint64_t lostPackets = 0;                        // sent by this endpoint and never delivered
    std::size_t largestSent = 0;
};

class VirtualNet {
  public:
    // At most `maxInFlight` datagrams travel or wait at once; what does not fit counts as lost.
    VirtualNet(std::uint64_t seed, int maxEndpoints, int maxInFlight);
    ~VirtualNet();
    VirtualNet(const VirtualNet &) = delete;
    VirtualNet &operator=(const VirtualNet &) = delete;

    // The next free endpoint, Ready at once. nullptr: all are in use, or the address is taken. Valid as long as the net.
    Transport *Open(const Address &address);
    // The usual address of the tests: 10.0.0.(n + 1):8730.
    static Address DefaultAddress(int n);

    void SetQuality(const LinkQuality &quality) { quality_ = quality; } // for datagrams sent from now on
    void Advance(std::uint32_t ms) { now_ += ms; }
    std::uint32_t NowMs() const { return static_cast<std::uint32_t>(now_); }

    // Nothing passes between the two (both ways) until it is undone. Datagrams under way still arrive.
    void SetCut(const Address &a, const Address &b, bool cut);
    // Makes an endpoint fail (Wi-Fi off, suspend) or work again. What waits for it is thrown away.
    void SetState(const Address &address, TransportState state, TransportError error);
    void SetOriginalPeersPossible(bool possible) { originalPeers_ = possible; }

    TrafficCount Traffic(const Address &address) const;
    int InFlight() const;

  private:
    class Endpoint;
    struct Datagram;
    void Deliver(int from, int to, const std::uint8_t *data, std::size_t size);
    void Enqueue(int from, int to, const std::uint8_t *data, std::size_t size);
    bool SendFrom(int from, const Address &to, const std::uint8_t *data, std::size_t size);
    bool BroadcastFrom(int from, const std::uint8_t *data, std::size_t size, std::uint16_t port);
    std::size_t ReceiveAt(int at, Address &from, std::uint8_t *buffer, std::size_t capacity);
    void Forget(int endpoint);
    int Find(const Address &address) const;
    char &Cut(int a, int b) { return cut_[static_cast<std::size_t>(a * maxEndpoints_ + b)]; }

    SeededRandom random_;
    int maxEndpoints_;
    int open_ = 0;
    std::uint64_t now_ = 0;
    std::uint64_t order_ = 0;
    bool originalPeers_ = false;
    LinkQuality quality_;
    std::vector<std::unique_ptr<Endpoint>> endpoints_;
    std::vector<Datagram> datagrams_;
    std::vector<std::uint8_t> bytes_; // kMaxReceive for each datagram
    std::vector<char> cut_;
};

} // namespace net
