// CANDIDATE 1:1 versions of the Blitz3D text and number functions (research, not game code). Checked by check_strings.cpp.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

namespace blitz_exact {

// a / 2^k with a CONSTANT power-of-two divisor: `sar` (codegen_x86.cpp munchArith), rounds down. Every other `/` is C's.
inline std::int32_t DivPow2(std::int32_t a, int k) { return a >> k; }

// Add, Sub, Mul, Neg, Abs wrap; shift counts use their low five bits.
inline std::int32_t Wrap(std::uint32_t v) { return static_cast<std::int32_t>(v); }
inline std::int32_t Add(std::int32_t a, std::int32_t b) { return Wrap(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b)); }
inline std::int32_t Mul(std::int32_t a, std::int32_t b) { return Wrap(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b)); }
inline std::int32_t Abs(std::int32_t a) { return a >= 0 ? a : Wrap(0u - static_cast<std::uint32_t>(a)); }
inline std::int32_t Shl(std::int32_t a, std::int32_t n) { return Wrap(static_cast<std::uint32_t>(a) << (n & 31)); }
inline std::int32_t Shr(std::int32_t a, std::int32_t n) { return Wrap(static_cast<std::uint32_t>(a) >> (n & 31)); }
inline std::int32_t Sar(std::int32_t a, std::int32_t n) { return a >> (n & 31); }
inline float Abs(float n) { return n >= 0 ? n : -n; }
inline float Sgn(float n) { return n > 0 ? 1.0f : (n < 0 ? -1.0f : 0.0f); }

inline bool IsSpace(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// atoi: blanks, one sign, digits; a 32-bit total that wraps.
inline std::int32_t StringToInt(std::string_view s) {
    std::size_t i = 0;
    while (i < s.size() && IsSpace(s[i])) ++i;
    const bool negative = i < s.size() && s[i] == '-';
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
    std::uint32_t total = 0;
    for (; i < s.size() && IsDigit(s[i]); ++i) total = total * 10u + static_cast<std::uint32_t>(s[i] - '0');
    return Wrap(negative ? 0u - total : total);
}

// atof: decimal numbers only (no inf, nan or hex). `dExponent`: whether 1d3 is 1000 (Microsoft's CRT) or 1 (C99).
inline float StringToFloat(std::string_view s, bool dExponent = true) {
    std::size_t i = 0;
    while (i < s.size() && IsSpace(s[i])) ++i;
    std::string n;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) n += s[i++];
    std::size_t digits = 0;
    for (; i < s.size() && IsDigit(s[i]); ++i, ++digits) n += s[i];
    if (i < s.size() && s[i] == '.') {
        n += s[i++];
        for (; i < s.size() && IsDigit(s[i]); ++i, ++digits) n += s[i];
    }
    if (digits == 0) return 0.0f;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E' || (dExponent && (s[i] == 'd' || s[i] == 'D')))) {
        std::string e = "e";
        ++i;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) e += s[i++];
        const std::size_t before = e.size();
        for (; i < s.size() && IsDigit(s[i]); ++i) e += s[i];
        if (e.size() > before) n += e;
    }
    return static_cast<float>(std::strtod(n.c_str(), nullptr));
}

// bbstring.cpp. Bytes, one character each (Windows-1252 in the original).
inline std::string String(std::string_view s, int n) { std::string t; while (n-- > 0) t += s; return t; }
inline std::string Replace(std::string s, std::string_view from, std::string_view to) {
    if (from.empty()) return s; // the original never returns here (it inserts for ever) unless s is empty
    for (std::size_t n = 0; n < s.size() && (n = s.find(from, n)) != std::string::npos; n += to.size()) s.replace(n, from.size(), to);
    return s;
}
inline std::string LSet(std::string_view s, int n) { std::string t(s.substr(0, static_cast<std::size_t>(n))); t.resize(static_cast<std::size_t>(n), ' '); return t; }
inline std::string RSet(std::string_view s, int n) {
    const std::size_t w = static_cast<std::size_t>(n);
    return s.size() > w ? std::string(s.substr(s.size() - w)) : std::string(w - s.size(), ' ') + std::string(s);
}
inline std::string Chr(int n) { return std::string(1, static_cast<char>(n)); }
inline int Asc(std::string_view s) { return s.empty() ? -1 : s[0] & 255; }
inline int Len(std::string_view s) { return static_cast<int>(s.size()); }
inline std::string Hex(std::int32_t n) { std::string t(8, '0'); for (int k = 7; k >= 0; --k, n >>= 4) t[k] = "0123456789ABCDEF"[n & 15]; return t; }
inline std::string Bin(std::int32_t n) { std::string t(32, '0'); for (int k = 31; k >= 0; --k, n >>= 1) t[k] = static_cast<char>('0' + (n & 1)); return t; }

} // namespace blitz_exact
