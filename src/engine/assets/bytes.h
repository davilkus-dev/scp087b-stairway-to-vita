#pragma once

// Little-endian field readers for the entry parsers (texture_entry, mesh_entry, font_entry). The
// pack format is little endian and the Vita's ARM is too, but the readers go through memcpy so
// that a field never has to be aligned. Plain C++17.

#include <cstdint>
#include <cstring>

namespace assets {

inline std::uint16_t ReadU16(const std::uint8_t *p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

inline std::int16_t ReadI16(const std::uint8_t *p) {
    return static_cast<std::int16_t>(ReadU16(p));
}

inline std::uint32_t ReadU32(const std::uint8_t *p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

inline float ReadF32(const std::uint8_t *p) {
    const std::uint32_t bits = ReadU32(p);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

} // namespace assets
