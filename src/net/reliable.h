#pragma once

// A short numbered list of messages that must arrive (D-200): chat lines, names, commands. It rides on packets that are
// sent anyway: every packet carries the oldest messages that are not acknowledged yet, as many as fit, and the number of
// the next message its sender wants. Lost packets need no special handling, and the other side takes each message once
// and in order. At most kMaxWaiting wait at a time; when the list is full the caller tries again later.
//
// The class knows bytes only; ee_wire.cpp knows what they mean. No allocation: 32 fixed places.

#include <cstddef>
#include <cstdint>

namespace net {

constexpr int kMaxWaiting = 32;
constexpr std::size_t kMaxReliable = 264; // a chat line: kind 1, number 4, colour 3, length 1, 255 bytes

class ReliableSender {
  public:
    // `next`: the number of the first message; both sides start at 0 (tests start just before the wrap).
    void Reset(std::uint16_t next = 0);
    // False: the list is full, or the message is empty or too long.
    bool Queue(const std::uint8_t *data, std::size_t size);
    bool Full() const { return count_ == kMaxWaiting; }
    int Waiting() const { return count_; }
    // The number of the message `i` places behind the oldest waiting one, and its bytes.
    std::uint16_t OldestNumber() const { return oldest_; }
    const std::uint8_t *Bytes(int i) const { return items_[(first_ + i) % kMaxWaiting].bytes; }
    std::size_t Size(int i) const { return items_[(first_ + i) % kMaxWaiting].size; }
    // Could the other side honestly ask for this number next? Then Acknowledge may be called with it.
    bool PossibleAck(std::uint16_t wanted) const;
    // Everything before `wanted` has arrived.
    void Acknowledge(std::uint16_t wanted);

  private:
    struct Item {
        std::uint16_t size = 0;
        std::uint8_t bytes[kMaxReliable] = {};
    };
    Item items_[kMaxWaiting];
    int first_ = 0, count_ = 0;
    std::uint16_t oldest_ = 0;
};

class ReliableReceiver {
  public:
    void Reset(std::uint16_t next = 0) { wanted_ = next; }
    // The number that goes back to the sender as the acknowledgement.
    std::uint16_t Wanted() const { return wanted_; }
    // True for the one message that is next. Call Taken() once it has been stored; one that cannot be stored is simply not
    // taken and comes again.
    bool IsNext(std::uint16_t number) const { return number == wanted_; }
    void Taken() { ++wanted_; }

  private:
    std::uint16_t wanted_ = 0;
};

// Is `a` newer than `b`, for numbers that wrap around at 65536?
inline bool NewerNumber(std::uint16_t a, std::uint16_t b) {
    const std::uint16_t ahead = static_cast<std::uint16_t>(a - b);
    return ahead != 0 && ahead < 0x8000;
}

} // namespace net
