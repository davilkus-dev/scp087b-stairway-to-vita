#include "net/virtual_net.h"

#include <cstring>

namespace net {

struct VirtualNet::Datagram {
    bool used = false;
    int from = 0, to = 0;
    std::size_t size = 0;
    std::uint64_t due = 0;   // when it can be received
    std::uint64_t order = 0; // among those with the same time: as sent
};

class VirtualNet::Endpoint final : public Transport {
  public:
    Endpoint(VirtualNet &net, int index) : net_(net), index_(index) {}
    TransportState State() const override { return state; }
    TransportError Error() const override { return error; }
    void Update(std::uint32_t) override {} // the clock is the net's
    bool Send(const Address &to, const std::uint8_t *data, std::size_t size) override {
        return net_.SendFrom(index_, to, data, size);
    }
    std::size_t Receive(Address &from, std::uint8_t *buffer, std::size_t capacity) override {
        return net_.ReceiveAt(index_, from, buffer, capacity);
    }
    bool Broadcast(const std::uint8_t *data, std::size_t size, std::uint16_t port) override {
        return net_.BroadcastFrom(index_, data, size, port);
    }
    bool OriginalPeersPossible() const override { return net_.originalPeers_; }
    void DropPeer(const Address &peer) override {
        const int other = net_.Find(peer);
        if (other >= 0) {
            net_.Cut(index_, other) = 1;
            net_.Cut(other, index_) = 1;
        }
    }
    void Close() override {
        state = TransportState::Lost;
        error = TransportError::None;
        net_.Forget(index_);
    }

    Address address;
    TransportState state = TransportState::Ready;
    TransportError error = TransportError::None;
    TrafficCount traffic;

  private:
    VirtualNet &net_;
    int index_;
};

VirtualNet::VirtualNet(std::uint64_t seed, int maxEndpoints, int maxInFlight)
    : random_(seed), maxEndpoints_(maxEndpoints), datagrams_(static_cast<std::size_t>(maxInFlight)),
      bytes_(static_cast<std::size_t>(maxInFlight) * kMaxReceive),
      cut_(static_cast<std::size_t>(maxEndpoints) * static_cast<std::size_t>(maxEndpoints)) {
    for (int i = 0; i < maxEndpoints; ++i) {
        endpoints_.push_back(std::make_unique<Endpoint>(*this, i));
    }
}

VirtualNet::~VirtualNet() = default;

Address VirtualNet::DefaultAddress(int n) {
    Address a;
    a.kind = Address::Kind::Ip4;
    a.host = (10ull << 24) + static_cast<std::uint64_t>(n) + 1;
    a.port = kGamePort;
    return a;
}

int VirtualNet::Find(const Address &address) const {
    for (int i = 0; i < open_; ++i) {
        if (endpoints_[static_cast<std::size_t>(i)]->address == address) {
            return i;
        }
    }
    return -1;
}

Transport *VirtualNet::Open(const Address &address) {
    if (open_ == maxEndpoints_ || !address.Valid() || Find(address) >= 0) {
        return nullptr;
    }
    Endpoint &e = *endpoints_[static_cast<std::size_t>(open_++)];
    e.address = address;
    return &e;
}

void VirtualNet::SetCut(const Address &a, const Address &b, bool cut) {
    const int i = Find(a), j = Find(b);
    if (i >= 0 && j >= 0) {
        Cut(i, j) = cut ? 1 : 0;
        Cut(j, i) = cut ? 1 : 0;
    }
}

void VirtualNet::SetState(const Address &address, TransportState state, TransportError error) {
    const int i = Find(address);
    if (i >= 0) {
        endpoints_[static_cast<std::size_t>(i)]->state = state;
        endpoints_[static_cast<std::size_t>(i)]->error = error;
        Forget(i);
    }
}

TrafficCount VirtualNet::Traffic(const Address &address) const {
    const int i = Find(address);
    return i >= 0 ? endpoints_[static_cast<std::size_t>(i)]->traffic : TrafficCount{};
}

int VirtualNet::InFlight() const {
    int n = 0;
    for (const Datagram &d : datagrams_) {
        n += d.used ? 1 : 0;
    }
    return n;
}

void VirtualNet::Forget(int endpoint) {
    for (Datagram &d : datagrams_) {
        if (d.used && d.to == endpoint) {
            d.used = false;
        }
    }
}

void VirtualNet::Enqueue(int from, int to, const std::uint8_t *data, std::size_t size) {
    for (std::size_t i = 0; i < datagrams_.size(); ++i) {
        Datagram &d = datagrams_[i];
        if (!d.used) {
            d.used = true;
            d.from = from;
            d.to = to;
            d.size = size;
            d.due = now_ + quality_.delayMs + (quality_.jitterMs > 0 ? random_.Below(quality_.jitterMs + 1) : 0);
            if (random_.Below(1000) < quality_.reorderPerMille) {
                d.due += quality_.reorderMs;
            }
            d.order = order_++;
            std::memcpy(&bytes_[i * kMaxReceive], data, size);
            return;
        }
    }
    ++endpoints_[static_cast<std::size_t>(from)]->traffic.lostPackets;
}

void VirtualNet::Deliver(int from, int to, const std::uint8_t *data, std::size_t size) {
    if (Cut(from, to) != 0 || endpoints_[static_cast<std::size_t>(to)]->state != TransportState::Ready ||
        random_.Below(1000) < quality_.lossPerMille) {
        ++endpoints_[static_cast<std::size_t>(from)]->traffic.lostPackets;
        return;
    }
    Enqueue(from, to, data, size);
    if (random_.Below(1000) < quality_.duplicatePerMille) {
        Enqueue(from, to, data, size);
    }
}

bool VirtualNet::SendFrom(int from, const Address &to, const std::uint8_t *data, std::size_t size) {
    Endpoint &e = *endpoints_[static_cast<std::size_t>(from)];
    if (e.state != TransportState::Ready || size == 0 || size > kMaxReceive) {
        return false;
    }
    ++e.traffic.sentPackets;
    e.traffic.sentBytes += size;
    e.traffic.largestSent = size > e.traffic.largestSent ? size : e.traffic.largestSent;
    const int target = Find(to);
    if (target < 0) {
        ++e.traffic.lostPackets; // nobody is there; a UDP sender is not told either
        return true;
    }
    Deliver(from, target, data, size);
    return true;
}

bool VirtualNet::BroadcastFrom(int from, const std::uint8_t *data, std::size_t size, std::uint16_t port) {
    Endpoint &e = *endpoints_[static_cast<std::size_t>(from)];
    if (e.address.kind == Address::Kind::Relay || e.state != TransportState::Ready || size == 0 || size > kMaxReceive) {
        return false;
    }
    ++e.traffic.sentPackets;
    e.traffic.sentBytes += size;
    e.traffic.largestSent = size > e.traffic.largestSent ? size : e.traffic.largestSent;
    for (int i = 0; i < open_; ++i) {
        if (i != from && endpoints_[static_cast<std::size_t>(i)]->address.port == port) {
            Deliver(from, i, data, size);
        }
    }
    return true;
}

std::size_t VirtualNet::ReceiveAt(int at, Address &from, std::uint8_t *buffer, std::size_t capacity) {
    Endpoint &e = *endpoints_[static_cast<std::size_t>(at)];
    if (e.state != TransportState::Ready) {
        return 0;
    }
    std::size_t best = datagrams_.size();
    for (std::size_t i = 0; i < datagrams_.size(); ++i) {
        const Datagram &d = datagrams_[i];
        if (d.used && d.to == at && d.due <= now_ &&
            (best == datagrams_.size() || d.due < datagrams_[best].due ||
             (d.due == datagrams_[best].due && d.order < datagrams_[best].order))) {
            best = i;
        }
    }
    if (best == datagrams_.size()) {
        return 0;
    }
    Datagram &d = datagrams_[best];
    const std::size_t n = d.size < capacity ? d.size : capacity;
    std::memcpy(buffer, &bytes_[best * kMaxReceive], n);
    from = endpoints_[static_cast<std::size_t>(d.from)]->address;
    d.used = false;
    ++e.traffic.receivedPackets;
    e.traffic.receivedBytes += n;
    return n;
}

} // namespace net
