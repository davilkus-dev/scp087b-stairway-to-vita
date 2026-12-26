#include "net/reliable.h"

#include <cstring>

namespace net {

void ReliableSender::Reset(std::uint16_t next) {
    first_ = 0;
    count_ = 0;
    oldest_ = next;
}

bool ReliableSender::Queue(const std::uint8_t *data, std::size_t size) {
    if (Full() || size == 0 || size > kMaxReliable) {
        return false;
    }
    Item &item = items_[(first_ + count_) % kMaxWaiting];
    item.size = static_cast<std::uint16_t>(size);
    std::memcpy(item.bytes, data, size);
    ++count_;
    return true;
}

bool ReliableSender::PossibleAck(std::uint16_t wanted) const {
    return static_cast<std::uint16_t>(wanted - oldest_) <= count_;
}

void ReliableSender::Acknowledge(std::uint16_t wanted) {
    if (!PossibleAck(wanted)) {
        return;
    }
    const int arrived = static_cast<std::uint16_t>(wanted - oldest_);
    first_ = (first_ + arrived) % kMaxWaiting;
    count_ -= arrived;
    oldest_ = wanted;
}

} // namespace net
