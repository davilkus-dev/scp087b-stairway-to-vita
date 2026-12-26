#pragma once

// SipHash-2-4 (Aumasson and Bernstein, 2012): a short keyed hash. Without the 128-bit key nobody can work out or steer
// the result, which is what the online server's cookies and its hash tables need. Checked against the paper's vectors.

#include <cstddef>
#include <cstdint>

namespace net {

struct SipKey {
    std::uint64_t k0 = 0, k1 = 0;
};

inline std::uint64_t SipHash24(const SipKey &key, const std::uint8_t *data, std::size_t size) {
    const auto rotl = [](std::uint64_t x, int b) { return (x << b) | (x >> (64 - b)); };
    std::uint64_t v0 = key.k0 ^ 0x736f6d6570736575ull, v1 = key.k1 ^ 0x646f72616e646f6dull;
    std::uint64_t v2 = key.k0 ^ 0x6c7967656e657261ull, v3 = key.k1 ^ 0x7465646279746573ull;
    const auto round = [&] {
        v0 += v1;
        v1 = rotl(v1, 13) ^ v0;
        v0 = rotl(v0, 32);
        v2 += v3;
        v3 = rotl(v3, 16) ^ v2;
        v0 += v3;
        v3 = rotl(v3, 21) ^ v0;
        v2 += v1;
        v1 = rotl(v1, 17) ^ v2;
        v2 = rotl(v2, 32);
    };
    const auto absorb = [&](std::uint64_t m) {
        v3 ^= m;
        round();
        round();
        v0 ^= m;
    };
    std::size_t i = 0;
    for (; i + 8 <= size; i += 8) {
        std::uint64_t m = 0;
        for (std::size_t b = 0; b < 8; ++b) {
            m |= static_cast<std::uint64_t>(data[i + b]) << (8 * b);
        }
        absorb(m);
    }
    std::uint64_t last = static_cast<std::uint64_t>(size & 0xFF) << 56;
    for (std::size_t b = 0; i + b < size; ++b) {
        last |= static_cast<std::uint64_t>(data[i + b]) << (8 * b);
    }
    absorb(last);
    v2 ^= 0xFF;
    round();
    round();
    round();
    round();
    return v0 ^ v1 ^ v2 ^ v3;
}

} // namespace net
