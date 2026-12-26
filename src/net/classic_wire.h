#pragma once

// The messages of the original game, byte for byte as server.bb writes and reads them, to and from the structs of
// messages.h (D-200). Both directions of both sides, so a host and a client can be built on it. Pure translation: who
// may do what, and what an answer means, is the session's business (game/multiplayer/). Texts are Windows-1252 on the
// wire and UTF-8 in the structs (text_1252.h).
//
// ENCODING returns the size of the datagram, or 0 when it does not fit into `capacity` (give kMaxReceive: a state for
// 32 players with chat is longer than kMaxDatagram). A message to an original game has exactly the original's bytes;
// the bytes of our own (the trailers) are written only where `ours` is set.
//
// DECODING takes any bytes, never reads outside them, and gives the values an original game would get, zeros past the
// end included. The session decides with the WireInfo whether it wants a message; it must also check slot numbers and
// the digits of a map before it uses them: the original does not (a "kick" without a number is slot 0, the host
// itself).
//
//   client -> host                                            line            byte     then
//     connect              server.bb:135-137                  connectedv4.1   0        line name [request trailer]
//     look for games       (ours)                             connected?      0        line ""   [request trailer]
//     map check            server.bb:203-205                  map0099...      0        line name
//     tick                 server.bb:1714-1733                5               slot     int id, 60 x (byte, float),
//                                                                                      int chat id, line chat, int got
//                                                                                      chat
//     command in a tick    game.bb:1509-1722                  act3, kick12... slot     the same; the host does not read
//     it command by itself    server.bb:481-487                  chat..., fly, disconnect   slot
//   host -> client
//     accepted             server.bb:840-842                  0099...         slot     int cooldown [reply trailer]
//     full                 server.bb:846                      KICK                     [byte 0, reply trailer]
//     another version      server.bb:850-851                  versionv4.1     slot     [version trailer]
//     map check            server.bb:775-777                  1 or 0099...
//     state                server.bb:931-987                  int id, 32 x (byte 0 or a player), int spook, byte n, n x
//     chat closed, kicked       server.bb:494, 751                 int 100000 or 100001
//
// The trailers (little-endian): "S2V1", protocol (1), capabilities (2), nonce (4); then in a reply connection (4) and
// balance (1); in a version answer players (1), slots (1), length of the name (1) and the name in UTF-8.

#include "net/messages.h"

#include <cstddef>
#include <cstdint>

namespace net::classic {

constexpr char kVersion[] = "v4.1";         // GAME_VERSION (game.bb:12)
constexpr char kSearchVersion[] = "?";      // "connected?": an original host answers with its version and makes no slot
constexpr std::int32_t kMsgClosed = 100000; // SERVER_MESSAGE_DISCONNECT (server.bb:18)
constexpr std::int32_t kMsgKicked = 100001; // SERVER_MESSAGE_KICK (server.bb:19)

struct WireInfo {
    // Every field the original always writes was there. (An unfinished chat list does not count, see chatOpen.)
    bool complete = false;
    // A float was a NaN or infinite. It is 0 in the struct; the original would have used it. Drop the message.
    bool badFloat = false;
    // State only: a player number above 32. Its fields were read past; the original would write outside its players.
    bool badSlot = false;
    // A text was longer than its place, or held a control character: the struct has it cut or cleaned.
    bool textChanged = false;
    // State only: more chat lines were announced than are in the struct. Normal: an original host counts the lines for
    // all players together (server.bb:704, 978), and one that joins late gets every line since the start. Confirming
    // the newest line that IS there brings the next ones.
    bool chatOpen = false;
    // Bytes behind the last field that was read. The original ignores them.
    std::size_t left = 0;

    bool Good() const { return complete && !badFloat && !badSlot; }
};

// ---- client -> host -------------------------------------------------------------------------------------------------

struct ClientMessage {
    enum class Kind : std::uint8_t {
        Connect,      // "connected" and exactly our version (server.bb:782): `join`
        OtherVersion, // "connected" and anything else (server.bb:849): `join`, no name
        MapCheck,     // server.bb:773: `map`
        Command,      // server.bb:710-770 and 853: `command`, from the player `slotByte`
        Input         // everything else (server.bb:865): `input`, from the player `slotText`
    };
    Kind kind = Kind::Input;
    std::uint8_t slotByte = 0; // PlayerID: commands and "disconnect" go by it, 0..255
    std::int32_t slotText = 0; // TempID = Int(line): the ticks go by it; any number, 0 for a line that is not one
    JoinRequest join;
    Text<kMaxMap> map;      // equal only when !textChanged as well
    CommandMessage command; // arg: the low 8 bits of the number; the original takes two characters of it
    ClientInput input;      // count is always 60, with zeros past the end

    // "connected?": somebody looks for games. (An original host sees just another version.)
    bool IsSearch() const { return kind == Kind::OtherVersion && std::strcmp(join.version.s, kSearchVersion) == 0; }
};
WireInfo DecodeClientMessage(const std::uint8_t *data, std::size_t size, ClientMessage &out);

// `join.version` empty means kVersion. The trailer is written when `join.ours`.
std::size_t EncodeJoinRequest(const JoinRequest &join, std::uint8_t *out, std::size_t capacity);
std::size_t EncodeSearch(std::uint8_t protocol, std::uint16_t capabilities, std::uint32_t nonce, std::uint8_t *out,
                         std::size_t capacity);
std::size_t EncodeMapCheck(const char *map, const Name &name, std::uint8_t *out, std::size_t capacity);
// The message of every tick. A command (what != None) takes the place of the slot number; the host then does not read
// the keys of this tick, the next message has them again. Fewer than 60 entries are filled up with zeros, the content
// of the original's arrays at the start.
std::size_t EncodeInput(std::uint8_t slot, const ClientInput &input, const CommandMessage &command, std::uint8_t *out,
                        std::size_t capacity);
// A command by itself (SendToServer): the original sends Chat, Fly and Disconnect this way. 0 for None.
std::size_t EncodeCommand(std::uint8_t slot, const CommandMessage &command, std::uint8_t *out, std::size_t capacity);

// ---- host -> client -------------------------------------------------------------------------------------------------

// The original takes the first datagram of any kind for the answer to its "connected". Kind Accepted therefore only
// says "neither KICK nor version": check the digits of the map.
WireInfo DecodeJoinReply(const std::uint8_t *data, std::size_t size, JoinReply &out);
// `reply.version` empty means kVersion. With `ours` a trailer is added.
std::size_t EncodeJoinReply(const JoinReply &reply, std::uint8_t *out, std::size_t capacity);

struct MapReply {
    bool same = false; // the line was "1" (server.bb:202)
    Text<kMaxMap> map; // otherwise the host's map (server.bb:219)
};
// WireInfo::left > 0: not an answer to the map check but, for example, a doubled join reply.
WireInfo DecodeMapReply(const std::uint8_t *data, std::size_t size, MapReply &out);
std::size_t EncodeMapReply(const MapReply &reply, std::uint8_t *out, std::size_t capacity);

// The answer to EncodeSearch: the original's version answer, from our own host with what the list shows.
struct SearchReply {
    Line version;
    bool ours = false; // the rest is there
    std::uint8_t protocol = 0;
    std::uint16_t capabilities = 0;
    std::uint32_t nonce = 0;
    std::uint8_t players = 0, slots = 0;
    Name name;
};
// Good() only for a version answer.
WireInfo DecodeSearchReply(const std::uint8_t *data, std::size_t size, SearchReply &out);
std::size_t EncodeSearchReply(const SearchReply &reply, std::uint8_t *out, std::size_t capacity);

// How the two numbers 100000 and 100001 are told from the counter of a running game, which passes them after 28
// minutes.
enum class CloseRule : std::uint8_t {
    Original, // by the number alone: the original's client ends there (server.bb:1407-1412)
    Alone     // only when nothing follows it: the original's host never sends more with it
};
// The keys come out as the original takes them apart (server.bb:1435-1460): above 31 all five are down.
WireInfo DecodeState(const std::uint8_t *data, std::size_t size, CloseRule rule, ServerState &out);
// Chat lines that do not fit into `capacity` are left out (the count says how many are in): they go with a later state,
// because the client has not confirmed them. A State with one of the two closing numbers as its messageId ends an
// original client: the host must step over them.
std::size_t EncodeState(const ServerState &state, std::uint8_t *out, std::size_t capacity);

} // namespace net::classic
