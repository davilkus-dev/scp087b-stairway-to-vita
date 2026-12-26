#pragma once

// Where the game looks for the online server. PLACEHOLDER: the name does not exist (example.com is reserved for
// examples); the owner puts the real one here when the server runs (server/README.md). A name and not a number, so that
// the server can move without a new version of the game.

#include <cstdint>

namespace net {

constexpr const char *kOnlineServerHost = "scp087b.example.com";
constexpr std::uint16_t kOnlineServerPort = 8731; // UDP

} // namespace net
