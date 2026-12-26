#pragma once

// IPv4 addresses as text and as numbers (host byte order, a.b.c.d = a << 24 | b << 16 | c << 8 | d, as in net::Address).
// Plain C++17 without <psp2/...>: the menus use it for a typed address, net_system.cpp for the system's texts.

#include "net/transport.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace platform {

constexpr std::size_t kIp4TextBytes = 22; // "255.255.255.255:65535" and the zero

// Reads "a.b.c.d" or "a.b.c.d:port", nothing before or behind it. `port` keeps its value when the text has none.
inline bool ParseIp4(const char *text, std::uint32_t &ip, std::uint16_t &port) {
    std::uint32_t value = 0;
    const char *p = text;
    const auto number = [&p](std::uint32_t limit, std::uint32_t &out) {
        const char *const start = p;
        out = 0;
        while (*p >= '0' && *p <= '9' && p - start < 5) {
            out = out * 10 + static_cast<std::uint32_t>(*p++ - '0');
        }
        return p != start && out <= limit;
    };
    for (int i = 0; i < 4; ++i) {
        std::uint32_t part = 0;
        if ((i > 0 && *p++ != '.') || !number(255, part)) {
            return false;
        }
        value = value << 8 | part;
    }
    std::uint32_t typed = port;
    if (*p == ':') {
        ++p;
        if (!number(65535, typed) || typed == 0) {
            return false;
        }
    }
    if (*p != '\0') {
        return false;
    }
    ip = value;
    port = static_cast<std::uint16_t>(typed);
    return true;
}

// "a.b.c.d", with ":port" when port is not 0.
inline void FormatIp4(std::uint32_t ip, std::uint16_t port, char (&out)[kIp4TextBytes]) {
    const unsigned a = ip >> 24, b = ip >> 16 & 255, c = ip >> 8 & 255, d = ip & 255;
    if (port != 0) {
        std::snprintf(out, sizeof(out), "%u.%u.%u.%u:%u", a, b, c, d, static_cast<unsigned>(port));
    } else {
        std::snprintf(out, sizeof(out), "%u.%u.%u.%u", a, b, c, d);
    }
}

inline net::Address Ip4Address(std::uint32_t ip, std::uint16_t port) {
    net::Address address;
    address.kind = net::Address::Kind::Ip4;
    address.port = port;
    address.host = ip;
    return address;
}

} // namespace platform
