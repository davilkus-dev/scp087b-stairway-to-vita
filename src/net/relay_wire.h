#pragma once

// The online server's protocol (D-200), shared by the server (server/) and the game's side of it (relay_transport).
// UDP, little-endian. Every packet starts with E8 87, the protocol number and the type; every message has one exact
// length (or a length that follows from its own fields), and a reader refuses anything else.
//
//   game                                   server
//   Hello  request, zeros to 32 bytes  ->
//                                      <-  Cookie  request, cookie        (16 bytes: never more than was asked with)
//   List / Create / Join / Rebind      ->                                  each with the cookie
//                                      <-  ListPage / Created / Joined / Rebound / Error, with the request number
//   Data  token, peer, bytes           <->                                 passed on at once, one for one
//   Keepalive, Leave, Kick, Close      ->                                  each with the token
//                                      <-  KeepaliveAck, KickAck, Closed, Unknown, each with the receiver's token
//
// The request number and the token come back in every answer, so somebody who cannot read the traffic cannot forge one.
// The first four bytes, Hello and Error keep their shape in every later version: that is how an old game learns that it
// is too old.

#include "net/messages.h"
#include "net/transport.h"

#include <cstddef>
#include <cstdint>

namespace net::relay {

constexpr std::uint8_t kMagic0 = 0xE8, kMagic1 = 0x87;
constexpr std::uint8_t kVersion = 1;

enum class Type : std::uint8_t {
    Hello = 1, List, Create, Join, Rebind, Data, Keepalive, Leave, Kick, Close,
    Cookie = 65, ListPage, Created, Joined, Rebound, Error, KeepaliveAck, KickAck, Closed, Unknown
};

enum class ErrorCode : std::uint8_t {
    Version = 1,  // the server speaks another version of this protocol
    BadCookie,    // too old, or not for this address: say Hello again
    BadRequest,   // a value that makes no sense
    Busy,         // over a limit: try again later
    ServerFull,   // no room left on the server, or for this address
    RoomNotFound, // with a code also: the room is full (the same answer, so that a code cannot be tested)
    RoomFull      // a public room, joined by its number
};
enum class ClosedReason : std::uint8_t { HostLeft = 1, Kicked, TimedOut, ServerStopped };

constexpr std::size_t kHeaderSize = 4;
constexpr std::size_t kHelloSize = 32;
constexpr std::size_t kCookieSize = 16;
constexpr std::size_t kErrorSize = 9;
constexpr std::size_t kTokenOnlySize = 12;                  // Keepalive, Leave, Close, KeepaliveAck, Unknown
constexpr std::size_t kDataHeaderSize = 14;                 // header, token (8), peer (2)
constexpr std::size_t kMaxPacket = kDataHeaderSize + kMaxDatagram; // 1214: fits every normal path unbroken
constexpr int kMaxRoomPlayers = kMaxPlayers;                // the host counts
constexpr int kCodeLength = 8;                              // 8 characters of 32: 40 bits
constexpr int kMaxListEntries = 24;                         // in one ListPage: at most 951 bytes
constexpr std::uint16_t kNoMorePages = 0xFFFF;
constexpr std::uint16_t kHostPeer = 0;

struct RoomInfo {
    std::uint32_t id = 0;
    std::uint8_t gameProtocol = 0; // the version of the game's own protocol (ee_wire)
    std::uint8_t players = 0, maxPlayers = 0;
    Name name; // cleaned by the server; may be empty
};

struct Hello {
    std::uint32_t request = 0;
};
struct Cookie {
    std::uint32_t request = 0;
    std::uint64_t cookie = 0;
};
struct List {
    std::uint32_t request = 0;
    std::uint64_t cookie = 0;
    std::uint16_t start = 0; // 0, then ListPage::next
};
struct ListPage {
    std::uint32_t request = 0;
    std::uint16_t start = 0, next = kNoMorePages, total = 0; // total: all public rooms
    int count = 0;
    RoomInfo rooms[kMaxListEntries];
};
struct Create {
    std::uint32_t request = 0;
    std::uint64_t cookie = 0;
    std::uint8_t gameProtocol = 0, maxPlayers = 0;
    bool isPublic = false;
    Name name;
};
struct Created {
    std::uint32_t request = 0;
    std::uint64_t token = 0;
    std::uint32_t roomId = 0;
    char code[kCodeLength + 1] = {};
};
struct Join {
    std::uint32_t request = 0;
    std::uint64_t cookie = 0;
    bool byCode = false;
    std::uint32_t roomId = 0;        // !byCode
    char code[kCodeLength + 1] = {}; // byCode
};
struct Joined {
    std::uint32_t request = 0;
    std::uint64_t token = 0;
    std::uint16_t peer = 0; // the number the host sees; never used twice in a room (until 65535 joins)
    RoomInfo room;
};
struct Rebind { // the same member from a new address (a router gave it another port)
    std::uint32_t request = 0;
    std::uint64_t cookie = 0;
    std::uint32_t roomId = 0;
    std::uint64_t token = 0;
};
struct Rebound {
    std::uint32_t request = 0;
};
struct Error {
    std::uint32_t request = 0;
    ErrorCode code = ErrorCode::BadRequest;
};
struct Kick { // Kick and KickAck
    std::uint64_t token = 0;
    std::uint16_t peer = 0;
};
struct Closed {
    std::uint64_t token = 0;
    ClosedReason reason = ClosedReason::HostLeft;
};
struct DataHeader {
    std::uint64_t token = 0;
    std::uint16_t peer = 0; // to the server: who it is for; from the server: who it is from
};

// The first four bytes: false when this is not a packet of any version of this protocol.
bool ReadHeader(const std::uint8_t *data, std::size_t size, std::uint8_t &version, Type &type);

// Writers return the length. `out` holds kMaxPacket bytes.
std::size_t Write(std::uint8_t *out, const Hello &m);
std::size_t Write(std::uint8_t *out, const Cookie &m);
std::size_t Write(std::uint8_t *out, const List &m);
std::size_t Write(std::uint8_t *out, const ListPage &m);
std::size_t Write(std::uint8_t *out, const Create &m);
std::size_t Write(std::uint8_t *out, const Created &m);
std::size_t Write(std::uint8_t *out, const Join &m);
std::size_t Write(std::uint8_t *out, const Joined &m);
std::size_t Write(std::uint8_t *out, const Rebind &m);
std::size_t Write(std::uint8_t *out, const Rebound &m);
std::size_t Write(std::uint8_t *out, const Error &m);
std::size_t Write(std::uint8_t *out, const Closed &m);
std::size_t WriteKick(std::uint8_t *out, Type type, const Kick &m);           // Kick, KickAck
std::size_t WriteToken(std::uint8_t *out, Type type, std::uint64_t token);    // the kTokenOnlySize types
void WriteDataHeader(std::uint8_t *out, const DataHeader &m);                 // the bytes follow at kDataHeaderSize

// Readers check the type, the exact length and every value. False: the packet is to be dropped whole.
bool Read(const std::uint8_t *data, std::size_t size, Hello &m);
bool Read(const std::uint8_t *data, std::size_t size, Cookie &m);
bool Read(const std::uint8_t *data, std::size_t size, List &m);
bool Read(const std::uint8_t *data, std::size_t size, ListPage &m);
bool Read(const std::uint8_t *data, std::size_t size, Create &m);
bool Read(const std::uint8_t *data, std::size_t size, Created &m);
bool Read(const std::uint8_t *data, std::size_t size, Join &m);
bool Read(const std::uint8_t *data, std::size_t size, Joined &m);
bool Read(const std::uint8_t *data, std::size_t size, Rebind &m);
bool Read(const std::uint8_t *data, std::size_t size, Rebound &m);
bool Read(const std::uint8_t *data, std::size_t size, Error &m); // of any version
bool Read(const std::uint8_t *data, std::size_t size, Closed &m);
bool ReadKick(const std::uint8_t *data, std::size_t size, Type type, Kick &m);
bool ReadToken(const std::uint8_t *data, std::size_t size, Type type, std::uint64_t &token);
bool Read(const std::uint8_t *data, std::size_t size, DataHeader &m); // 1 to kMaxDatagram bytes follow it

// Room codes: 0-9 and A-Z without I, L, O and U (Crockford). CleanCode takes what a player typed: small letters, spaces
// and dashes are fine, O is read as 0, I and L as 1. False when it is not a code.
bool CleanCode(const char *typed, char out[kCodeLength + 1]);
std::uint64_t CodeToNumber(const char code[kCodeLength + 1]); // of a clean code: 40 bits
void NumberToCode(std::uint64_t number, char out[kCodeLength + 1]);

// A room's name as others may see it: valid UTF-8 without control, direction, invisible or private characters, runs of
// blanks as one space, none at the ends, cut on a character. May come out empty. Returns true when nothing was changed.
bool CleanName(const char *from, std::size_t size, Name &out);

} // namespace net::relay
