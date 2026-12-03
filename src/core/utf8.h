#pragma once

// UTF-8 decoding for text drawn with the baked fonts (M3 step 3.5, D-137 Proposed). Plain C++17, header only.
//
// Texts of the engine are UTF-8: ASCII is one byte, Cyrillic two, the button symbols U+E000/U+E001 three. A byte
// sequence that is not valid UTF-8 (a lone 0x80..0xFF, a truncated or overlong sequence, a surrogate, a value above
// U+10FFFF) is read as one character per byte with the byte value as the code, so every ASCII text and every text of
// the old one-byte-per-character kind measures and draws as before. Python twin: tests/loader_port.py (decode_utf8).

#include <cstddef>
#include <cstdint>

namespace core {

// Decodes the character that starts at text[i] (i < length) and advances `i` past it.
inline std::uint32_t DecodeUtf8(const char *text, std::size_t length, std::size_t &i) {
    const std::uint32_t b0 = static_cast<std::uint8_t>(text[i]);
    if (b0 < 0x80) {
        ++i;
        return b0;
    }
    unsigned extra = 0;
    std::uint32_t code = 0;
    std::uint32_t minimum = 0;
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        extra = 1;
        code = b0 & 0x1F;
        minimum = 0x80;
    } else if (b0 >= 0xE0 && b0 <= 0xEF) {
        extra = 2;
        code = b0 & 0x0F;
        minimum = 0x800;
    } else if (b0 >= 0xF0 && b0 <= 0xF4) {
        extra = 3;
        code = b0 & 0x07;
        minimum = 0x10000;
    } else {
        ++i; // a continuation byte or an invalid lead byte on its own
        return b0;
    }
    if (i + extra >= length) {
        ++i; // truncated
        return b0;
    }
    for (unsigned k = 1; k <= extra; ++k) {
        const std::uint32_t b = static_cast<std::uint8_t>(text[i + k]);
        if ((b & 0xC0) != 0x80) {
            ++i;
            return b0;
        }
        code = (code << 6) | (b & 0x3F);
    }
    if (code < minimum || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
        ++i;
        return b0;
    }
    i += extra + 1;
    return code;
}

} // namespace core
