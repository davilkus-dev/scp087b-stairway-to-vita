# Blitz3D UDP streams: exact behaviour, and a C++ reader and writer (2026-12-26)

Question: what exactly do the Blitz3D UDP commands do on the wire and on bad input, so that our client and host can
talk to the original game?

**How this was checked.** Read from the Blitz3D source in `reference/blitz3d/`. The C++ of section 9 was compiled and
run on Linux with address and undefined-behaviour checks. Nothing was run on Windows, against the original game, or on a Vita.

Marks: **read** = seen in the source. **Windows** = depends on Winsock or the Microsoft C runtime, from general
knowledge, not in `reference/`, not verified. One limit covers everything: we assume the original `.exe` was built with
a runtime that behaves like this source.

Short names: `sock:N` = `bbruntime/bbsockets.cpp:N`, `stream:N` = `bbruntime/bbstream.cpp:N`,
`str:N` = `bbruntime/bbstring.cpp:N`, `basic:N` = `bbruntime/basic.cpp:N`. `server.bb` and `game.bb` are the originals.

## 1. Main facts

1. One `SendUDPMsg` is one datagram. One successful `RecvUDPMsg` is one datagram. No header, no length, no checksum,
   no sequence number, no coalescing (sock:105, sock:119).
2. All numbers are little-endian. Floats are raw IEEE 754 32-bit. Strings are raw bytes (stream:84-117).
3. `WriteLine` ends with CR LF. `ReadLine` ends at LF only and drops every CR (stream:72-82, 112-117).
4. Reading past the end never fails. It returns 0, 0.0 or "" (stream:30-82).
5. A new datagram throws away all unread bytes of the old one (sock:103).
6. `RecvUDPMsg` does not block in this game: the timeout is 0 (sock:468) and `UDPTimeouts` is never called.
7. A failed **receive** is skipped. A failed **send** kills the stream for good (sock:106, sock:120).

## 2. Commands

| Command | Exact behaviour | Source |
|---|---|---|
| `CreateUDPStream(port=0)` | IPv4 UDP socket bound to all interfaces. Port 0: the system picks a free one. Returns 0 if the bind fails | sock:312-325, 487 |
| `CloseUDPStream` | Closes the socket. Sends nothing to the other side | sock:327-331, 11-17 |
| `WriteXxx` | Appends to a growing output buffer. Nothing is sent yet | sock:70-74 |
| `SendUDPMsg(s,ip,port=0)` | Sends the whole output buffer as one datagram, then empties it. Port 0: see below | sock:114-123 |
| `RecvUDPMsg(s)` | Takes one datagram. Returns the sender's IP as an integer, 0 if there is none | sock:86-111 |
| `UDPMsgIP`, `UDPMsgPort` | Sender of the last datagram. Before the first one: the socket's own address | sock:133-139, 54 |
| `UDPStreamIP` | Local address from `getsockname`; 0 here, since the bind is to all interfaces | sock:51-55, 125, 316 |
| `UDPStreamPort` | The real local port, also when the system picked it | sock:53, 129 |
| `ReadAvail` | Unread bytes of the current datagram | sock:76-79 |
| `Eof` | 1 = all read (or no datagram yet), 0 = bytes left, -1 = stream dead | sock:81-83 |
| `CountHostIPs(name)` | Blocking `gethostbyname`. Returns the number of addresses, 0 on failure | sock:294-301 |
| `HostIP(n)` | Address `n`, from 1. Index 0 or too large is checked only in a debug build | sock:303-310 |
| `DottedIP(ip)` | Highest byte first: `0x7F000001` gives `127.0.0.1` | sock:367-371 |
| `UDPTimeouts(ms)` | Global wait for `RecvUDPMsg`. Default 0 | sock:363-365, 468 |

The help pages for `Eof`, `ReadAvail`, `ReadLine` and `WriteLine` (`_release/help/commands/2d_commands/`) only describe
files and TCP. No page for a UDP command was found in that folder. The source is the authority.

**IP integer.** Host order, first octet in the top byte (`ntohl`, sock:134, 299; `htonl`, sock:117). `192.168.0.5` is
`0xC0A80005`, a **negative** Blitz integer. `While getconn` (server.bb:703, 1405) tests non-zero, so that is fine.
Never test `ip > 0`. Ports are plain numbers 0..65535 (sock:118, 138).

**Port 0 does not mean "my own port".** `htons( port ? port : addr.sin_port )` (sock:118) swaps a value that is already in
network order. The datagram goes to the **byte-swapped** own port: own port 8730 (`0x221A`) sends to 6690 (`0x1A22`). The
game always passes a port. The value is 0 only for player 0 on the host (server.bb:575), for example `kick0`
(server.bb:752). Never rely on port 0.

**Consequences in the original game**

| Case | Result |
|---|---|
| Port 8730 already in use on the host | `CreateUDPStream` returns 0. server.bb:572 does not check it. The next `RecvUDPMsg(0)` uses a null pointer (sock:333-336): crash expected, not verified |
| Unknown host name on the client | `CountHostIPs` returns 0, its result is ignored, then `HostIP(1)` reads an empty list (server.bb:138-139, sock:309): crash expected in a release build, not verified |
| Empty address field | `CountHostIPs("")`: Winsock is said to return the local machine. Not verified |
| Server address | The client uses only the first address (`HostIP(1)`, server.bb:139). It then adopts the IP **and port** of whoever answers first (server.bb:171-172), and never checks a sender again (server.bb:1402-1406) |
| Client port | Any free port (server.bb:122). The host must answer to `UDPMsgPort`, never to 8730 |

## 3. Receiving, step by step (sock:86-111)

1. Stream dead (`e` set): return 0.
2. `select` with the remaining timeout (here 0). Nothing there: return 0. **The old buffer stays as it was.**
3. `FIONREAD` gives a size. The input buffer gets that size and the read position goes to 0.
4. One `recvfrom`. On an error: go back to step 2. On success: cut the buffer to the real size, return the sender's IP.

| Case | Result | Mark |
|---|---|---|
| Unread bytes when the next datagram arrives | Lost, silently | read |
| No new datagram | Unread bytes of the last one can still be read | read |
| Several datagrams waiting | One per call, in arrival order. The game loops until 0 (server.bb:703/901, 1405/1686) | read |
| Datagram larger than the buffer (`WSAEMSGSIZE`) | Should not happen: the buffer follows `FIONREAD`, which covers at least the first datagram. If it did: error, datagram lost, loop goes on | read + Windows |
| ICMP port unreachable (`WSAECONNRESET`) | Reported by `recvfrom` after a send to a closed port. Skipped by `continue`. The stream survives | read + Windows |
| After such an error with nothing else waiting | Returns 0, but the buffer was already resized: old unread bytes are gone. Up to `FIONREAD` bytes of old or zero data can then be read as if they were a message | read |
| Error that never clears | Endless loop, the game hangs (`continue`, sock:106) | read; no known trigger |
| `select` or `FIONREAD` fails | `e=-1`: stream dead | read |
| Empty datagram (0 bytes) | Counts as a message (returns the IP); every read gives 0 or "" | read; Winsock with a 0-byte buffer not verified |
| Datagram from any stranger | Accepted. There is no filter on the sender | read |

The release notes confirm the intent: "removed UDP stream closing down if there is an ICMP 'port not found' error"
(`reference/blitz3d/_release/versions.txt:667`). A game built with an older Blitz version would die there instead.

A burst is limited only by the system's socket buffer; the game never sets `SO_RCVBUF`. Its Windows size was not verified.

## 4. Sending (sock:114-123)

- The output buffer is per stream, not per player. Bytes written but not sent go in front of the **next** datagram.
- If `sendto` does not take all bytes, `e=-1`. It is never reset. From then on `RecvUDPMsg` returns 0, reads return 0,
  writes do nothing, `Eof` returns -1 (sock:62, 71, 77, 82, 87, 115). The game never checks `Eof` on this stream.
- So one failed send ends the session in the original: the client then hits its own timeout (server.bb:1736-1737).
- Causes on Windows (not verified): no route or cable pulled, more than 65,507 bytes, IP 0 as the target, a send to a
  broadcast address (`SO_BROADCAST` is never set, so the original cannot search the LAN itself). Microsoft also lists
  `WSAECONNRESET` for `sendto`; whether a departed client can kill the host's stream this way was not checked.
- The output buffer is **not** emptied on a failed send (sock:120-121), but nothing can be sent any more anyway.
- The socket stays in blocking mode. Only the receive side is protected by `select`; `sendto` could block (sock:119).
- **Do not copy this.** Our code should drop the datagram and go on. DEVIATION entry needed (D-126 presentation or
  D-127 bug: the owner decides).

**Size.** Blitz has no limit of its own. UDP over IPv4 carries at most 65,507 bytes. Above 1,472 bytes (Ethernet, MTU
1,500) IP splits the datagram; losing one piece loses all of it. Counted with the writer of section 9:

| Datagram | Bytes |
|---|---|
| `connected` + version, name `Player` (server.bb:135-137) | 24 |
| Client update (server.bb:1715-1733), ID 1-9 / 10-31, empty chat | 318 / 319 |
| Host snapshot (server.bb:931-991), `N` players incl. host, 12-letter names, no chat waiting | 41 + 50 x N |
| The same for 2 / 8 / 28 / 29 / 32 players | 141 / 441 / 1,441 / 1,491 / 1,641 |
| Each waiting chat line in a snapshot (server.bb:983-987) | 9 + text; text up to 200 (server.bb:2047-2049) |

Waiting chat lines are repeated in every snapshot until the client confirms them (server.bb:981). A few long lines push a
small game over 1,472 bytes too. Names are cut to 12 only in the menu (game.bb:214-215); the wire has no limit.

## 5. Reads and writes

| Command | Bytes | Value | Past the end | Partly there |
|---|---|---|---|---|
| `ReadByte` | 1 | 0..255, never negative | 0 | - |
| `ReadShort` | 2 | 0..65535, **no** sign extension | 0 | low byte only |
| `ReadInt` | 4 | signed 32-bit | 0 | low bytes filled, the rest 0 |
| `ReadFloat` | 4 | raw bits | 0.0 | low bytes filled: a tiny wrong number |
| `ReadLine` | to LF | text without CR and LF | "" | text so far, no error |
| `ReadString` | 4 + n | n bytes | "" | uninitialised memory; a wild length can crash (stream:58-70) |
| `WriteByte` / `WriteShort` | 1 / 2 | low 8 / 16 bits, silently cut | | |
| `WriteInt` / `WriteFloat` | 4 | little-endian, as is | | |
| `WriteLine` | n + 2 | bytes, then `0D 0A` | | |
| `WriteString` | 4 + n | length, then bytes | | |

Source: stream:30-117 with sock:61-74. x86 stores the lowest byte first; the code copies memory directly.

- **The protocol uses only Byte, Int, Float and Line.** `ReadString`, `WriteString` and the Short pair do not occur in
  `server.bb`, nor on this stream in `game.bb`.
- `ReadLine` keeps a NUL byte inside the text (stream:79) and gives up at the end of the datagram (stream:77).
- The `ReadLine` help page says a single CR also ends a line. The source says no.
- An LF inside a name or chat text ends the line early and shifts every later field. **Remove CR and LF from all text
  before writing it.** Text is one byte per character; which code page the original draws was not checked here.
- A NaN or infinity from the wire is accepted by the original. Our code should refuse it before it reaches a position.

## 6. Conversions used by the protocol

| Conversion | Rule | Source |
|---|---|---|
| text to int, `Int(s)` and implicit | C `atoi`: skip blanks, one sign, digits, stop at the first other byte | basic:145-148, stdutil.cpp:138 |
| int to text | Decimal, `-` if negative, no padding | basic:150, stdutil.cpp:146 |
| float to int | Nearest, ties to even (`fistp`); 2.5 is 2, 3.5 is 4 | codegen_x86.cpp:393-395, bbruntime_dll.cpp:103 |
| float to int out of range or NaN | `0x80000000` (x87 rule, not verified here) | - |
| text to float | C `atof`; not used by the protocol | basic:154 |
| `a = b` on texts | Exact, byte by byte, case-sensitive | basic:140-143 |

| Text | `Int` | Text | `Int` |
|---|---|---|---|
| `"12abc"` | 12 | `" 12"` | 12 |
| `""` | 0 | `"-5"`, `"+5"` | -5, 5 |
| `"abc"` | 0 | `"- 5"` | 0 |
| `"1e5"` | 1 | `"0x10"` | 0 |
| `"3.7"` | 3 | `"4294967297"` | 1 if `atoi` wraps (assumed, see `../BLITZ_TEXT_NUMBERS.md` row 5) |

`Mid(s, start, count)` (str:42-48): start counts from 1. A start past the end gives "". A count past the end is cut.
A negative count (the default is -1) means "to the end". `start <= 0` raises a runtime error, also in a release build
(str:7, 43). `Left` with a negative count does too (str:6, 16). `Len` counts bytes (str:114).

**Where the protocol converts**

| Place | Effect |
|---|---|
| `TempID = Int(TempRead)` (server.bb:707) | The first line of a client update is the ID as text. `"5"` gives 5, any command gives 0 |
| `temp = Mid(TempRead,4,2)` (server.bb:711, also 738-762) | At most 2 digits. `"act"` with no number is 0 |
| `IsFlying = ReadLine(Server)` (server.bb:1433), written at 945 and 960 | An integer sent as text: `"0"` or `"1"` + CR LF |
| `WriteByte(Server, x > 0)` (server.bb:940) | 1 or 0 |
| `WriteByte(Server, giveID)` (server.bb:851) | The byte after `version...`. `giveID` is a local: 0 normally, else left over from an earlier join in the same tick (-1 arrives as 255). The client ignores it |

Our `src/core/blitz_primitives.h` already has `ToInt`, `Mid`, `Left`, `IntToString` and `StringToInt`. `StringToInt` clamps
beyond 32 bits where `atoi` is assumed to wrap (`blitz_primitives.cpp:177-178`). No valid message reaches that.

## 7. What this means in the original's message loops

1. **A command replaces the whole update.** The client puts `kick3`, `act2` and so on in the first line instead of its ID
   (server.bb:1714-1720). The host then gets `TempID = 0`, and player 0 has IP 0 (server.bb:574), so the test at 867
   fails and the message number, movement, chat and chat confirmation behind it are never read. Unread bytes are dropped
   by the next receive. Harmless. `fly`, `chat...` and `disconnect` are different: they go out at once as a **short**
   datagram of their own, text + CR LF + ID byte, nothing behind it (server.bb:481-487, 604; game.bb:1312, 1412).
2. **Short messages are normal.** `"KICK"` on join has no ID byte (server.bb:846); `ReadByte` at 175 returns 0. Our reader
   must not reject a message only because it is short.
3. **A cut snapshot is accepted.** The client applies it field by field; missing players read as ID 0, "empty slot"
   (server.bb:1418-1421). Our client should parse the whole snapshot first and apply it only if complete.
4. **Join bug on a slow link.** In the map loop the client waits 200 ms, then reads even when nothing came
   (server.bb:214-219). `ReadLine` gives "", so `MapString` becomes "". The next request is a bare `map`. If the late
   `"1"` for the first request arrives now, the loop ends with an empty map (server.bb:202, 219). So an original client
   with a round trip near or above 200 ms can join with a broken map. This matters for remote play. Found by reading,
   not reproduced. Our client must ignore "no datagram" and keep the map text.
   A **lost** packet heals itself: the bare `map` is answered with the full map, the next request with `"1"`.
   A **late or doubled** answer is worse. It is read by the main loop as a snapshot (server.bb:1405-1416):
   - Late `"1"` CR LF: `ReadInt` gives `0x000A0D31` = 658,737. That becomes `LastMsgID`. Every real snapshot with a lower
     number is then ignored, and the client ends with "Lost connection" after the time-out (30 s in `options.ini:16`).
   - Late map text: the first integer is up to 960,051,513 (`"9999"`), and the fifth byte is a digit, so the client
     uses `Players(47..56)` before its Null test (server.bb:1423). No such player exists: crash expected in a release build.
   - Help for our host: count snapshots from a high number such as `0x40000000`. The host uses `SentMsgID` only as that
     label (server.bb:931, 1398), so a late `"1"` no longer blocks anything. This does not repair the empty map.
   - Our client: a snapshot has at least 41 bytes. Drop anything shorter that is not exactly a 4-byte 100000 or 100001.
5. **Retry of `connected`.** The client repeats it every 3 s until answered (server.bb:153-159). A repeat that finds a
   slot not yet `Connected` leaves the loop with that slot number, then looks for a new free slot
   (server.bb:783-799). So a repeat takes a **second** slot. Send it again only after a real wait.
   A repeat from a player already `Connected`, and a join on a full server, both give `giveID = -1`. The test
   `Players(-1)=Null` (server.bb:798) then reads memory in front of the array: a release build has no index check
   (`compiler/varnode.cpp:91-94`) and the comparison follows the pointer (basic.cpp `_bbObjCompare`). So the `"KICK"`
   answer is what the code intends; a crash of the original host is possible. Not verified.
6. **A free probe for LAN search and ping.** Any first line that starts with `connected` but is not exactly
   `connectedv4.1` is answered with `version` + the host's version + CR LF + one byte, and takes no slot
   (server.bb:782, 849-852; version at game.bb:12). Example to send: `connected?` CR LF, byte 0, empty line. An original
   host is bound to all interfaces, so it should also hear a broadcast (Windows, not verified). An unknown version must
   be answered the same way by our host.
7. **Who is the sender?** Updates are checked by IP only, not port (server.bb:867); `disconnect` by IP and port (856);
   commands (`kick`, `rights_...`, `act`) not at all (710-780). Several players behind one relay address would pass each
   other's IP test. A relay should give each player an own address or keep the check itself. A relay must also answer an
   original client from one fixed IP and port, since the client sends everything to the address of the first answer.
8. **Bad IDs.** The ID byte is used as an array index (server.bb:712, 768). `Dim Players(60)` (server.bb:114) has room for
   0..60, the byte goes to 255. Our host must check the range and the null slot.

## 8. Rules for our netcode

| Rule | Why |
|---|---|
| Check the size of a message before applying it (section 7, items 3 and 4) | A late text answer looks like a snapshot |
| One `sceNetSendto` per message, one `sceNetRecvfrom` per message, loop until "would block" | Same as the original |
| Non-blocking: flag `SCE_NET_MSG_DONTWAIT` or option `SCE_NET_SO_NBIO` (`psp2common/net.h:340`, `:322`) | Timeout 0 |
| Fixed receive buffer of 65,536 bytes, allocated once | No `FIONREAD` was found in the Vita headers; a snapshot has no fixed upper size |
| Treat any receive error except "would block" as "skip this one", but limit the loop per tick | sock:106 could loop for ever |
| Never kill the socket because one send failed | Differs from sock:120 on purpose |
| Clear the writer before each message, also after a failed send | Avoids old bytes in front (section 4) |
| Keep IP and port in network order inside the platform layer; use them only as an opaque peer key | No sign or byte order trouble |
| Do not add fields, magic numbers or extra bytes to messages for original peers | Trailing bytes are ignored, but every message has a fixed layout |
| Own extensions (ad-hoc, backend) go in an outer envelope that is removed before the reader | Keeps one parser |

"Would block" on the Vita is `SCE_NET_ERROR_EAGAIN` = `0x80410123` (`psp2common/net.h:52-53`). Not verified on the console:
the largest datagram, IP fragments, broadcast, the default buffer size, whether port unreachable shows up as an error.

Layering (AGENTS.md rule 8): reader and writer are plain C++ for `src/core/`; the socket belongs in `src/platform/`.

## 9. C++ reader and writer

Compiled with `-std=c++17 -Wall -Wextra` and sanitizers; the join message round-trips, reads past the end, partial reads,
CR/NUL handling, the `Int` table and the sizes of section 4 were run. Not compiled with the VitaSDK.

```cpp
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

// One received datagram. Every read is total: it never fails, it returns what Blitz returns.
class BlitzReader {
public:
    void Reset(const std::uint8_t *data, std::size_t size) { data_ = data; size_ = size; pos_ = 0; short_ = false; }
    std::size_t Avail() const { return size_ - pos_; }          // ReadAvail
    bool Eof() const { return pos_ == size_; }                  // Eof
    bool ReadPastEnd() const { return short_; }                 // ours, not in Blitz

    std::int32_t ReadByte() { return static_cast<std::int32_t>(Raw(1)); }   // 0..255
    std::int32_t ReadShort() { return static_cast<std::int32_t>(Raw(2)); }  // 0..65535, no sign extension
    std::int32_t ReadInt() { return static_cast<std::int32_t>(Raw(4)); }
    float ReadFloat() { const std::uint32_t bits = Raw(4); float f; std::memcpy(&f, &bits, 4); return f; }
    std::string ReadLine() {
        std::string line;
        for (;;) {
            if (pos_ == size_) { short_ = true; break; }        // no terminator: keep what was read
            const char c = static_cast<char>(data_[pos_++]);
            if (c == '\n') break;
            if (c != '\r') line += c;                           // every CR is dropped, NUL is kept
        }
        return line;
    }
private:
    std::uint32_t Raw(std::size_t want) {                       // partial read fills the low bytes only
        const std::size_t n = std::min(want, size_ - pos_);
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < n; ++i) value |= std::uint32_t{data_[pos_ + i]} << (8 * i);
        pos_ += n;
        if (n < want) short_ = true;
        return value;
    }
    const std::uint8_t *data_ = nullptr;
    std::size_t size_ = 0, pos_ = 0;
    bool short_ = false;
};

// Collects one datagram. Send it with one sendto, then Clear().
class BlitzWriter {
public:
    void WriteByte(std::int32_t v) { Raw(static_cast<std::uint32_t>(v), 1); }   // low 8 bits
    void WriteShort(std::int32_t v) { Raw(static_cast<std::uint32_t>(v), 2); }  // low 16 bits
    void WriteInt(std::int32_t v) { Raw(static_cast<std::uint32_t>(v), 4); }
    void WriteFloat(float v) { std::uint32_t bits; std::memcpy(&bits, &v, 4); Raw(bits, 4); }
    void WriteLine(std::string_view s) { out_.insert(out_.end(), s.begin(), s.end()); out_.push_back('\r'); out_.push_back('\n'); }
    void WriteLine(std::int32_t v) { WriteLine(std::to_string(v)); }            // implicit int -> string
    const std::vector<std::uint8_t> &Bytes() const { return out_; }
    void Clear() { out_.clear(); }                              // keeps the capacity: no allocation per tick
private:
    void Raw(std::uint32_t v, int n) { for (int i = 0; i < n; ++i) out_.push_back(static_cast<std::uint8_t>(v >> (8 * i))); }
    std::vector<std::uint8_t> out_;
};

// atoi of the original C runtime: blanks, one sign, digits; stops at the first other byte; wraps at 32 bits.
inline std::int32_t BlitzInt(std::string_view s) {
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || (s[i] >= '\t' && s[i] <= '\r'))) ++i;
    const bool negative = i < s.size() && s[i] == '-';
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
    std::uint32_t value = 0;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) value = value * 10u + static_cast<std::uint32_t>(s[i] - '0');
    return static_cast<std::int32_t>(negative ? 0u - value : value);
}
```

Socket loop (pseudo-code):

```cpp
// Receive: at most kMaxPerTick messages, so a flood cannot stop the game.
for (int i = 0; i < kMaxPerTick; ++i) {
    const int n = RecvFrom(buffer, sizeof buffer, &peer);   // non-blocking, one datagram
    if (n == kWouldBlock) break;
    if (n < 0) continue;                                    // as sock:106; includes "connection reset"
    reader.Reset(buffer, n);                                // n == 0 is a valid, empty message
    HandleMessage(peer, reader);                            // unread bytes are dropped by the next Reset
}
// Send: the whole message or nothing. An error is counted, the socket stays open.
SendTo(peer, writer.Bytes().data(), writer.Bytes().size());
writer.Clear();
```

Bytes to test against:

| Message | Bytes (hex) |
|---|---|
| Late `"1"` read as an integer | `31 0D 0A` gives 658737 |
| Join, name `Player` | `63 6F 6E 6E 65 63 74 65 64 76 34 2E 31 0D 0A 00 50 6C 61 79 65 72 0D 0A` |
| Kick, 100001 (server.bb:19, 751) | `A1 86 01 00` |
| Host closed, 100000 (server.bb:18) | `A0 86 01 00` |
| Map is right (server.bb:775) | `31 0D 0A` |
| Float 1.5 | `00 00 C0 3F` |

## 10. Not verified

- Everything marked **Windows**: `FIONREAD` on UDP, `WSAECONNRESET`, broadcast receive, buffer sizes, `atoi` overflow.
- The crashes in section 2 and the join bug in section 7.4: read, not reproduced.
- All Vita network behaviour. Whether the shipped `.exe` uses exactly this runtime.
- One capture of an original host and client (Wireshark on a LAN) would settle most wire questions at once.

## 11. Checked

Second reading, 2026-12-26, against `bbsockets.cpp`, `bbstream.cpp`, `bbstring.cpp`, `basic.cpp`, `stdutil.cpp`, the code
generator, `server.bb` and `game.bb`. The C++ of section 9 was extracted, compiled and run again on Linux with address and
undefined-behaviour checks: join bytes, sizes of section 4 (318, 319, 141, 441, 1,441, 1,491, 1,641), short reads and
the `Int` table all agree. Nothing was run on Windows or on a Vita.

Corrected or added:

1. `SendUDPMsg` with port 0 goes to the byte-swapped own port, not to the own port (section 2).
2. The byte after `version...` is normally 0, not -1 (section 6).
3. A late or doubled map answer blocks or crashes an original client (section 7, item 4). New.
4. A full server or a repeated join reads `Players(-1)` in the original host (section 7, item 5). New.
5. `fly`, `chat` and `disconnect` are short datagrams of their own; the other commands ride on an update (item 1).
6. The client adopts the address of the first answer and never checks a sender (sections 2 and 7, item 7). New.
7. Wording: stale bytes after a failed receive, buffer after a failed send, `sendto` can block (sections 3, 4).
