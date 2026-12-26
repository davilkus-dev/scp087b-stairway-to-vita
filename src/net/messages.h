#pragma once

// What the two sides of a session tell each other, independent of how it is written on the wire (D-200). Two codecs
// carry these structs: classic_wire (byte for byte the original's, server.bb) for an original game on the other side,
// and ee_wire (compact, checked, 20 packets a second) between our own players. The session logic (game/multiplayer/)
// only ever sees these structs, so there is one netcode.
//
// Fixed arrays, no allocation. Texts are bytes as the original writes them (Windows-1252) on the classic wire and
// UTF-8 on ours; the codecs convert, so a Text here is always UTF-8.

#include <cstdint>
#include <cstring>

namespace net {

constexpr int kMaxPlayers = 32;      // slots 0..31, 0 is the host player (server.bb:112, 474)
constexpr int kInputHistory = 60;    // server.bb:879: every classic input message carries the last 60 ticks
constexpr int kMaxChatPerState = 24; // the original keeps at most 20 chat lines (server.bb:1965)
constexpr int kMaxName = 32;         // bytes with the zero; names are cut on a character
constexpr int kMaxText = 256;        // bytes with the zero (the original cuts chat at 200 characters)
constexpr int kMaxMap = 512;         // the map string is 272 characters (136 floors, two digits each)

template <int N> struct Text {
    char s[N] = {};
    void Set(const char *from) {
        std::size_t n = std::strlen(from);
        if (n > N - 1) {
            n = N - 1;
            while (n > 0 && (static_cast<unsigned char>(from[n]) & 0xC0) == 0x80) {
                --n; // never cut a UTF-8 character in half
            }
        }
        std::memcpy(s, from, n);
        std::memset(s + n, 0, static_cast<std::size_t>(N) - n);
    }
    bool Empty() const { return s[0] == '\0'; }
};
using Name = Text<kMaxName>;
using Line = Text<kMaxText>;

// The bits of one tick's keys (game.bb:1214).
enum : std::uint8_t {
    kKeyForward = 1, kKeyBack = 2, kKeyLeft = 4, kKeyRight = 8, kKeyAttack = 16, kKeyScare = 32, kKeyShift = 64
};

// A one-off request of a client. The classic wire has it as text in place of the slot number ("act3", "kick12", ...;
// server.bb:705-770); ours sends it again until it is acknowledged.
enum class Command : std::uint8_t {
    None, Act, RightsAdmin, RightsMonster, RightsClassD, Kick, Teleport, Chat, Fly, Disconnect
};
struct CommandMessage {
    Command what = Command::None;
    std::uint8_t arg = 0; // the act, or the slot it is about
    Line text;            // Chat only
};

// Client -> host, every tick (classic) or every third (ours).
struct ClientInput {
    std::int32_t messageId = 0; // SentMsgID: one per tick, counts up
    int count = 0;              // how many of the entries below are there (classic: always 60)
    std::uint8_t keys[kInputHistory] = {}; // [0] is the newest tick
    float yaw[kInputHistory] = {};
    std::int32_t receivedChatId = 0; // RecvChatID: the newest chat line it has
    std::int32_t sentChatId = 0;     // SentChatMsgID / SentChatMsg: always 0 and "" in the original
    Line sentChat;
};

struct PlayerSnapshot {
    bool present = false;
    std::int32_t lastClientMessage = 0; // the newest input of this player that the host has applied
    std::uint8_t keys = 0;              // forward, back, left, right as above; shift is bit 16 HERE (server.bb:943)
    std::uint8_t playingAs = 0, rights = 0, act = 0;
    bool dead = false, flying = false;
    std::int32_t visibilityTimer = 0, spookCount = 0;
    Name name;
    float x = 0, y = 0, z = 0, yaw = 0;
};

struct ChatLine {
    std::int32_t id = 0;
    Line text;
    std::uint8_t r = 255, g = 255, b = 255;
};

// Host -> client.
struct ServerState {
    enum class Kind : std::uint8_t { State, Closed, Kicked }; // server.bb:21-22: 100000 and 100001
    Kind kind = Kind::State;
    std::int32_t messageId = 0;
    PlayerSnapshot players[kMaxPlayers];
    std::int32_t lastSpook = 0;
    int chatCount = 0;
    ChatLine chat[kMaxChatPerState];
};

// The join: the client's request and the host's answer.
struct JoinRequest {
    Line version;     // "v4.1"
    Name name;
    bool ours = false; // the trailer of our own game was there (ignored by the original, which reads no further)
    std::uint8_t protocol = 0;
    std::uint16_t capabilities = 0;
    std::uint32_t nonce = 0;
};
struct JoinReply {
    enum class Kind : std::uint8_t { Accepted, Full, WrongVersion };
    Kind kind = Kind::Accepted;
    Text<kMaxMap> map;
    Line version; // WrongVersion: the host's
    std::uint8_t slot = 0;
    std::int32_t scareCooldown = 0; // ticks
    bool ours = false;
    std::uint8_t protocol = 0;
    std::uint16_t capabilities = 0;
    std::uint32_t nonce = 0;      // the request's, so that an old answer is not taken for a new one
    std::uint32_t connection = 0; // random; in every later packet of our wire, both ways
    bool newBalance = false;
};

} // namespace net
