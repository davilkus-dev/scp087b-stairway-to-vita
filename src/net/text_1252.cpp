#include "net/text_1252.h"

#include "core/utf8.h"

#include <cstdint>
#include <cstring>

namespace net {

namespace {

// Windows-1252 0x80..0x9F; 0 = undefined. Everything else is the same as Latin-1.
constexpr std::uint16_t kHigh[32] = {0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
                                     0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0,      0x017D, 0,
                                     0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
                                     0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178};

// U+0410..U+042F and U+0430..U+044F, small letters.
constexpr const char *kCyrillic[32] = {"a",  "b",  "v",  "g",    "d", "e", "zh", "z", "i",  "y", "k",
                                       "l",  "m",  "n",  "o",    "p", "r", "s",  "t", "u",  "f", "kh",
                                       "ts", "ch", "sh", "shch", "",  "y", "",   "e", "yu", "ya"};

struct Extra {
    std::uint16_t upper, lower;
    const char *text;
};
constexpr Extra kExtra[] = {
    {0x0401, 0x0451, "yo"}, // Russian yo
    {0x0404, 0x0454, "ye"}, // Ukrainian ye
    {0x0406, 0x0456, "i"},  // Ukrainian and Belarusian i
    {0x0407, 0x0457, "yi"}, // Ukrainian yi
    {0x040E, 0x045E, "u"},  // Belarusian short u
    {0x0490, 0x0491, "g"},  // Ukrainian g
};

// The Latin text of a Cyrillic letter, or null.
const char *Transliterate(std::uint32_t code, bool &upper) {
    if (code >= 0x0410 && code <= 0x044F) {
        upper = code < 0x0430;
        return kCyrillic[(code - 0x0410) & 31];
    }
    for (const Extra &e : kExtra) {
        if (code == e.upper || code == e.lower) {
            upper = code == e.upper;
            return e.text;
        }
    }
    return nullptr;
}

bool IsUpperCyrillic(std::uint32_t code) {
    bool upper = false;
    return Transliterate(code, upper) != nullptr && upper;
}

bool IsControl(std::uint32_t code) {
    return code < 0x20 || (code >= 0x7F && code < 0xA0);
}

// Zero width, direction marks, line and paragraph separators, byte order mark, variation selectors.
bool IsInvisible(std::uint32_t code) {
    return (code >= 0x200B && code <= 0x200F) || (code >= 0x2028 && code <= 0x202E) ||
           (code >= 0x2060 && code <= 0x206F) || (code >= 0xFE00 && code <= 0xFE0F) || code == 0xFEFF;
}

bool IsSpace(std::uint32_t code) {
    return (code >= 0x2000 && code <= 0x200A) || code == 0x202F || code == 0x3000;
}

} // namespace

std::size_t Utf8To1252(const char *in, char *out, std::size_t capacity, bool *changed) {
    const std::size_t length = std::strlen(in);
    std::size_t n = 0;
    bool lossy = false;
    bool previousUpper = false;
    if (capacity == 0) {
        return 0;
    }
    for (std::size_t i = 0; i < length;) {
        const std::uint32_t code = core::DecodeUtf8(in, length, i);
        char text[8];
        std::size_t size = 0;
        bool upper = false;
        const char *latin = nullptr;
        if (IsControl(code) || IsInvisible(code)) {
            lossy = true;
            continue;
        }
        if (code < 0x100) {
            text[size++] = static_cast<char>(code);
        } else if ((latin = Transliterate(code, upper)) != nullptr) {
            lossy = true;
            // A capital of two letters is "Sh" at the start of a word and "SH" inside a word of capitals.
            bool all = previousUpper;
            if (i < length) {
                std::size_t peek = i;
                const std::uint32_t next = core::DecodeUtf8(in, length, peek);
                bool nextUpper = false;
                if (Transliterate(next, nextUpper) != nullptr) {
                    all = nextUpper;
                }
            }
            for (; latin[size] != '\0'; ++size) {
                const bool capital = upper && (size == 0 || all);
                text[size] = static_cast<char>(capital ? latin[size] - 'a' + 'A' : latin[size]);
            }
        } else if (IsSpace(code)) {
            lossy = true;
            text[size++] = ' ';
        } else {
            for (std::size_t h = 0; h < 32 && size == 0; ++h) {
                if (kHigh[h] == code) {
                    text[size++] = static_cast<char>(0x80 + h);
                }
            }
            if (size == 0) {
                lossy = true;
                text[size++] = '?';
            }
        }
        previousUpper = IsUpperCyrillic(code);
        if (size > capacity - 1 - n) {
            lossy = true;
            break;
        }
        std::memcpy(out + n, text, size);
        n += size;
    }
    out[n] = '\0';
    if (lossy && changed != nullptr) {
        *changed = true;
    }
    return n;
}

std::size_t Cp1252ToUtf8(const char *in, std::size_t length, char *out, std::size_t capacity, bool *changed) {
    std::size_t n = 0;
    bool lossy = false;
    if (capacity == 0) {
        return 0;
    }
    for (std::size_t i = 0; i < length; ++i) {
        std::uint32_t code = static_cast<std::uint8_t>(in[i]);
        if (code >= 0x80 && code < 0xA0) {
            code = kHigh[code - 0x80];
        }
        if (IsControl(code)) {
            lossy = true;
            continue;
        }
        char text[3];
        std::size_t size = 0;
        if (code < 0x80) {
            text[size++] = static_cast<char>(code);
        } else if (code < 0x800) {
            text[size++] = static_cast<char>(0xC0 | (code >> 6));
            text[size++] = static_cast<char>(0x80 | (code & 0x3F));
        } else {
            text[size++] = static_cast<char>(0xE0 | (code >> 12));
            text[size++] = static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            text[size++] = static_cast<char>(0x80 | (code & 0x3F));
        }
        if (size > capacity - 1 - n) {
            lossy = true;
            break;
        }
        std::memcpy(out + n, text, size);
        n += size;
    }
    out[n] = '\0';
    if (lossy && changed != nullptr) {
        *changed = true;
    }
    return n;
}

} // namespace net
