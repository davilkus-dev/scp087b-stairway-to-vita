#pragma once

// The part of the Vita's transports that needs no Vita (D-200): the two rings of datagrams between a transport's own
// thread and the simulation thread, and RingedTransport, the half of net::Transport that is the same for UDP and ad-hoc.
// Plain C++17, no <psp2/...>, so tests/test_net_platform.py runs it on the host with two threads under ThreadSanitizer.
//
// One thread puts in, one thread takes out, nobody ever waits: the positions are two atomics, there is no lock. A full
// ring drops the NEW datagram, as a full socket buffer does. Datagrams lie one behind the other in a byte ring, so many
// small ones or a few of the original's large ones fit in the same memory.

#include "net/transport.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace platform {

template <std::uint32_t Bytes> class DatagramRing {
    static_assert(Bytes >= 64 && (Bytes & (Bytes - 1)) == 0, "a power of two: the positions wrap at 2^32");
    static_assert(std::is_trivially_copyable<net::Address>::value, "copied as bytes");

  public:
    // The producer. False: no room (or an empty or oversized datagram), nothing was changed.
    bool Push(const net::Address &address, const std::uint8_t *data, std::size_t size) {
        if (size == 0 || size > net::kMaxReceive) {
            return false;
        }
        const std::uint32_t write = write_.load(std::memory_order_relaxed);
        const std::uint32_t used = write - read_.load(std::memory_order_acquire);
        if (sizeof(Head) + size > Bytes - used) {
            return false;
        }
        const Head head{address, static_cast<std::uint32_t>(size)};
        Put(write, &head, sizeof(head));
        Put(write + static_cast<std::uint32_t>(sizeof(head)), data, static_cast<std::uint32_t>(size));
        write_.store(write + static_cast<std::uint32_t>(sizeof(head) + size), std::memory_order_release);
        return true;
    }

    // The consumer. The number of bytes copied (a longer datagram is cut to `capacity`), 0 when the ring is empty.
    std::size_t Pop(net::Address &address, std::uint8_t *buffer, std::size_t capacity) {
        const std::uint32_t read = read_.load(std::memory_order_relaxed);
        if (read == write_.load(std::memory_order_acquire)) {
            return 0;
        }
        Head head;
        Get(read, &head, sizeof(head));
        const std::uint32_t copied = head.size < capacity ? head.size : static_cast<std::uint32_t>(capacity);
        Get(read + static_cast<std::uint32_t>(sizeof(head)), buffer, copied);
        address = head.address;
        read_.store(read + static_cast<std::uint32_t>(sizeof(head)) + head.size, std::memory_order_release);
        return copied;
    }

    bool Empty() const { return read_.load(std::memory_order_acquire) == write_.load(std::memory_order_acquire); }

  private:
    struct Head {
        net::Address address;
        std::uint32_t size = 0;
    };
    void Put(std::uint32_t at, const void *from, std::uint32_t size) {
        const std::uint32_t start = at & (Bytes - 1);
        const std::uint32_t first = size < Bytes - start ? size : Bytes - start;
        std::memcpy(bytes_ + start, from, first);
        std::memcpy(bytes_, static_cast<const std::uint8_t *>(from) + first, size - first);
    }
    void Get(std::uint32_t at, void *to, std::uint32_t size) const {
        const std::uint32_t start = at & (Bytes - 1);
        const std::uint32_t first = size < Bytes - start ? size : Bytes - start;
        std::memcpy(to, bytes_ + start, first);
        std::memcpy(static_cast<std::uint8_t *>(to) + first, bytes_, size - first);
    }

    std::atomic<std::uint32_t> write_{0}; // only the producer changes it
    std::atomic<std::uint32_t> read_{0};  // only the consumer changes it
    std::uint8_t bytes_[Bytes] = {};
};

// What the simulation thread sees of a transport with a thread of its own. State(), Error() may be asked by any thread;
// Send, Broadcast, Receive and Close belong to ONE thread (the simulation's). An object is used once: a transport that
// is Failed, Lost or closed stays so, the owner makes a new one.
class RingedTransport : public net::Transport {
  public:
    // At 60 ticks of an original server's largest messages the first holds more than half a second.
    static constexpr std::uint32_t kInBytes = 64 * 1024;
    static constexpr std::uint32_t kOutBytes = 32 * 1024;

    net::TransportState State() const override {
        const net::TransportState state = state_.load(std::memory_order_acquire);
        return quit_.load(std::memory_order_acquire) && state != net::TransportState::Failed ? net::TransportState::Lost : state;
    }
    // None after a Close() of our own.
    net::TransportError Error() const override { return error_.load(std::memory_order_acquire); }

    bool Send(const net::Address &to, const std::uint8_t *data, std::size_t size) override {
        return to.Valid() && State() == net::TransportState::Ready && out_.Push(to, data, size);
    }
    bool Broadcast(const std::uint8_t *data, std::size_t size, std::uint16_t port) override {
        net::Address everybody; // Kind::None stands for "everybody" inside the ring
        everybody.port = port;
        return State() == net::TransportState::Ready && out_.Push(everybody, data, size);
    }
    // What arrived before the link was lost can still be read; after Close() nothing.
    std::size_t Receive(net::Address &from, std::uint8_t *buffer, std::size_t capacity) override {
        return quit_.load(std::memory_order_relaxed) ? 0 : in_.Pop(from, buffer, capacity);
    }

  protected:
    // The transport's own thread. SetReady does nothing once the state has left Opening.
    void SetReady() {
        net::TransportState expected = net::TransportState::Opening;
        state_.compare_exchange_strong(expected, net::TransportState::Ready, std::memory_order_acq_rel);
    }
    // Failed when it never was ready, Lost when it was. The first reason stays.
    void End(net::TransportError why) {
        const net::TransportState state = state_.load(std::memory_order_acquire);
        if (state == net::TransportState::Failed || state == net::TransportState::Lost) {
            return;
        }
        error_.store(why, std::memory_order_release);
        state_.store(state == net::TransportState::Ready ? net::TransportState::Lost : net::TransportState::Failed,
                     std::memory_order_release);
    }
    bool Quit() const { return quit_.load(std::memory_order_acquire); }
    void AskToQuit() { quit_.store(true, std::memory_order_release); }

    DatagramRing<kInBytes> in_;   // the transport's thread -> the simulation
    DatagramRing<kOutBytes> out_; // the simulation -> the transport's thread

  private:
    std::atomic<net::TransportState> state_{net::TransportState::Opening};
    std::atomic<net::TransportError> error_{net::TransportError::None};
    std::atomic<bool> quit_{false};
};

} // namespace platform
