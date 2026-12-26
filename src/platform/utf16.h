#pragma once

// UTF-8 <-> UTF-16 for the system keyboard (platform/keyboard.*: SceImeDialog takes and gives 16-bit characters). Plain
// C++17 without <psp2/...>; tests/test_net_platform.py runs it on the host.

#include "core/utf8.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace platform {

// Writes at most `capacity` units with the ending 0 and never half a surrogate pair. Returns the units without the 0.
// A byte that is not UTF-8 becomes the character with its value (core/utf8.h).
inline std::size_t Utf8ToUtf16(const char *utf8, std::uint16_t *out, std::size_t capacity) {
    if (capacity == 0) {
        return 0;
    }
    const std::size_t length = std::strlen(utf8);
    std::size_t n = 0;
    for (std::size_t i = 0; i < length;) {
        const std::uint32_t code = core::DecodeUtf8(utf8, length, i);
        const std::size_t units = code >= 0x10000 ? 2 : 1;
        if (n + units >= capacity) {
            break;
        }
        if (units == 2) {
            out[n++] = static_cast<std::uint16_t>(0xD800 + ((code - 0x10000) >> 10));
            out[n++] = static_cast<std::uint16_t>(0xDC00 + ((code - 0x10000) & 0x3FF));
        } else {
            out[n++] = static_cast<std::uint16_t>(code);
        }
    }
    out[n] = 0;
    return n;
}

// Writes at most `capacity` bytes with the ending 0 and never half a character. Returns the bytes without the 0. A
// surrogate without its partner becomes '?'.
inline std::size_t Utf16ToUtf8(const std::uint16_t *utf16, char *out, std::size_t capacity) {
    if (capacity == 0) {
        return 0;
    }
    std::size_t n = 0;
    for (std::size_t i = 0; utf16[i] != 0; ++i) {
        std::uint32_t code = utf16[i];
        if (code >= 0xD800 && code <= 0xDFFF) {
            const std::uint32_t low = utf16[i + 1]; // the ending 0 at the latest
            if (code <= 0xDBFF && low >= 0xDC00 && low <= 0xDFFF) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            } else {
                code = '?';
            }
        }
        char bytes[4];
        std::size_t count = 0;
        if (code < 0x80) {
            bytes[count++] = static_cast<char>(code);
        } else if (code < 0x800) {
            bytes[count++] = static_cast<char>(0xC0 | code >> 6);
            bytes[count++] = static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            bytes[count++] = static_cast<char>(0xE0 | code >> 12);
            bytes[count++] = static_cast<char>(0x80 | (code >> 6 & 0x3F));
            bytes[count++] = static_cast<char>(0x80 | (code & 0x3F));
        } else {
            bytes[count++] = static_cast<char>(0xF0 | code >> 18);
            bytes[count++] = static_cast<char>(0x80 | (code >> 12 & 0x3F));
            bytes[count++] = static_cast<char>(0x80 | (code >> 6 & 0x3F));
            bytes[count++] = static_cast<char>(0x80 | (code & 0x3F));
        }
        if (n + count >= capacity) {
            break;
        }
        std::memcpy(out + n, bytes, count);
        n += count;
    }
    out[n] = '\0';
    return n;
}

} // namespace platform
