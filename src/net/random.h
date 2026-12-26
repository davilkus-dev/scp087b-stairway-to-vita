#pragma once

// Random numbers for the network code (D-200): connection numbers, nonces, room secrets. The platform supplies them (the
// console's own generator, the operating system on the server); src/net only holds the function pointer. NEVER use the
// game's Blitz generator for this: its order is part of the game, and it can be guessed.

#include <cstddef>
#include <cstdint>

namespace net {

// Fills `size` bytes. False: there were no random numbers; the caller must not go on with what is in the buffer.
using RandomFill = bool (*)(void *user, std::uint8_t *out, std::size_t size);

struct RandomSource {
    RandomFill fill = nullptr;
    void *user = nullptr;

    bool Fill(std::uint8_t *out, std::size_t size) const { return fill != nullptr && fill(user, out, size); }
    // A number that is never 0 (0 means "none" for connection numbers and nonces). 0 only when the source failed.
    std::uint32_t NonZero32() const {
        for (int tries = 0; tries < 8; ++tries) {
            std::uint8_t b[4] = {};
            if (!Fill(b, sizeof b)) {
                return 0;
            }
            const std::uint32_t v = b[0] | static_cast<std::uint32_t>(b[1]) << 8 | static_cast<std::uint32_t>(b[2]) << 16 |
                                    static_cast<std::uint32_t>(b[3]) << 24;
            if (v != 0) {
                return v;
            }
        }
        return 0;
    }
};

// The same numbers from the same seed on every machine (splitmix64). For tests and the virtual network ONLY.
class SeededRandom {
  public:
    explicit SeededRandom(std::uint64_t seed) : state_(seed) {}
    std::uint64_t Next64() {
        state_ += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = state_;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    std::uint32_t Next32() { return static_cast<std::uint32_t>(Next64() >> 32); }
    // 0 .. limit-1; 0 for a limit of 0.
    std::uint32_t Below(std::uint32_t limit) {
        return static_cast<std::uint32_t>((static_cast<std::uint64_t>(Next32()) * limit) >> 32);
    }
    RandomSource Source() { return {&SeededRandom::FillFrom, this}; }

  private:
    static bool FillFrom(void *user, std::uint8_t *out, std::size_t size) {
        SeededRandom &self = *static_cast<SeededRandom *>(user);
        for (std::size_t i = 0; i < size; ++i) {
            out[i] = static_cast<std::uint8_t>(self.Next64() >> 56);
        }
        return true;
    }
    std::uint64_t state_;
};

} // namespace net
