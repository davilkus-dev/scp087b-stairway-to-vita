#include "net/relay_wire.h"

#include <cstring>

namespace net::relay {
namespace {

constexpr char kCodeAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static_assert(sizeof(kCodeAlphabet) == 32 + 1, "five bits a character");

class Writer {
  public:
    Writer(std::uint8_t *out, Type type) : out_(out) {
        U8(kMagic0);
        U8(kMagic1);
        U8(kVersion);
        U8(static_cast<std::uint8_t>(type));
    }
    void U8(std::uint8_t v) { out_[size_++] = v; }
    void U16(std::uint16_t v) { Number(v, 2); }
    void U32(std::uint32_t v) { Number(v, 4); }
    void U64(std::uint64_t v) { Number(v, 8); }
    void Bytes(const char *from, std::size_t n) {
        std::memcpy(out_ + size_, from, n);
        size_ += n;
    }
    void ShortName(const Name &name) {
        const std::size_t n = std::strlen(name.s);
        U8(static_cast<std::uint8_t>(n));
        Bytes(name.s, n);
    }
    void ZerosTo(std::size_t end) {
        while (size_ < end) {
            U8(0);
        }
    }
    std::size_t Size() const { return size_; }

  private:
    void Number(std::uint64_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) {
            U8(static_cast<std::uint8_t>(v >> (8 * i)));
        }
    }
    std::uint8_t *out_;
    std::size_t size_ = 0;
};

// Reading past the end or a wrong value makes it bad for good; Done() is the one question at the end.
class Reader {
  public:
    Reader(const std::uint8_t *data, std::size_t size, Type type, bool anyVersion = false) : data_(data), size_(size) {
        std::uint8_t version = 0;
        Type found{};
        good_ = ReadHeader(data, size, version, found) && found == type && (anyVersion || version == kVersion);
        at_ = kHeaderSize;
    }
    std::uint8_t U8() { return static_cast<std::uint8_t>(Number(1)); }
    std::uint16_t U16() { return static_cast<std::uint16_t>(Number(2)); }
    std::uint32_t U32() { return static_cast<std::uint32_t>(Number(4)); }
    std::uint64_t U64() { return Number(8); }
    bool Flag() {
        const std::uint8_t v = U8();
        Need(v <= 1);
        return v == 1;
    }
    void Need(bool ok) { good_ = good_ && ok; }
    void Bytes(char *to, std::size_t n) {
        if (!good_ || size_ - at_ < n) {
            good_ = false;
            return;
        }
        std::memcpy(to, data_ + at_, n);
        at_ += n;
    }
    // Refuses a name that CleanName would change: the server sends no other, and a game cleans its own first.
    void ShortName(Name &name) {
        char raw[kMaxName] = {};
        const std::size_t n = U8();
        Need(n < static_cast<std::size_t>(kMaxName));
        if (good_) {
            Bytes(raw, n);
        }
        Need(good_ && CleanName(raw, n, name));
    }
    void Code(char out[kCodeLength + 1]) {
        char raw[kCodeLength + 1] = {};
        Bytes(raw, kCodeLength);
        Need(good_ && CleanCode(raw, out) && std::memcmp(raw, out, kCodeLength) == 0);
    }
    void ZerosTo(std::size_t end) {
        while (good_ && at_ < end) {
            Need(U8() == 0);
        }
    }
    void Room(RoomInfo &room) {
        room.id = U32();
        room.gameProtocol = U8();
        room.players = U8();
        room.maxPlayers = U8();
        Need(room.maxPlayers >= 2 && room.maxPlayers <= kMaxRoomPlayers && room.players <= room.maxPlayers);
        ShortName(room.name);
    }
    bool Done() const { return good_ && at_ == size_; }
    bool Good() const { return good_; }

  private:
    std::uint64_t Number(std::size_t bytes) {
        if (!good_ || size_ - at_ < bytes) {
            good_ = false;
            return 0;
        }
        std::uint64_t v = 0;
        for (std::size_t i = 0; i < bytes; ++i) {
            v |= static_cast<std::uint64_t>(data_[at_ + i]) << (8 * i);
        }
        at_ += bytes;
        return v;
    }
    const std::uint8_t *data_;
    std::size_t size_;
    std::size_t at_ = 0;
    bool good_ = false;
};

void PutRoom(Writer &w, const RoomInfo &room) {
    w.U32(room.id);
    w.U8(room.gameProtocol);
    w.U8(room.players);
    w.U8(room.maxPlayers);
    w.ShortName(room.name);
}

// One character of UTF-8 at `at`: its length, or 0 when the bytes are not valid (overlong, surrogate, cut, too high).
std::size_t DecodeUtf8(const std::uint8_t *s, std::size_t size, std::size_t at, std::uint32_t &cp) {
    const std::uint8_t a = s[at];
    std::size_t length = 0;
    if (a < 0x80) {
        cp = a;
        return 1;
    }
    if (a >= 0xC2 && a <= 0xDF) {
        length = 2;
        cp = a & 0x1Fu;
    } else if (a >= 0xE0 && a <= 0xEF) {
        length = 3;
        cp = a & 0x0Fu;
    } else if (a >= 0xF0 && a <= 0xF4) {
        length = 4;
        cp = a & 0x07u;
    } else {
        return 0;
    }
    if (size - at < length) {
        return 0;
    }
    for (std::size_t i = 1; i < length; ++i) {
        const std::uint8_t c = s[at + i];
        if ((c & 0xC0) != 0x80) {
            return 0;
        }
        cp = (cp << 6) | (c & 0x3Fu);
    }
    if ((length == 3 && cp < 0x800) || (length == 4 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        return 0;
    }
    return length;
}

bool IsBlank(std::uint32_t c) {
    return c == 0x20 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x205F ||
           c == 0x3000;
}

bool IsUnwanted(std::uint32_t c) {
    return c < 0x20 || (c >= 0x7F && c < 0xA0) ||                                  // control
           c == 0xAD || c == 0x034F || c == 0x061C || c == 0x115F || c == 0x1160 || // invisible, Arabic direction mark
           c == 0x17B4 || c == 0x17B5 || (c >= 0x180B && c <= 0x180F) ||
           (c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) || // zero width, direction, line ends
           (c >= 0x2060 && c <= 0x206F) || c == 0x3164 || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF || c == 0xFFA0 ||
           (c >= 0xFFF0 && c <= 0xFFFF) || (c >= 0xE000 && c <= 0xF8FF) || (c >= 0xFDD0 && c <= 0xFDEF) ||
           c >= 0xE0000 || (c & 0xFFFE) == 0xFFFE; // tags, private use, not characters
}

} // namespace

bool ReadHeader(const std::uint8_t *data, std::size_t size, std::uint8_t &version, Type &type) {
    if (size < kHeaderSize || size > kMaxPacket || data[0] != kMagic0 || data[1] != kMagic1) {
        return false;
    }
    version = data[2];
    type = static_cast<Type>(data[3]);
    return true;
}

std::size_t Write(std::uint8_t *out, const Hello &m) {
    Writer w(out, Type::Hello);
    w.U32(m.request);
    w.ZerosTo(kHelloSize);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Cookie &m) {
    Writer w(out, Type::Cookie);
    w.U32(m.request);
    w.U64(m.cookie);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const List &m) {
    Writer w(out, Type::List);
    w.U32(m.request);
    w.U64(m.cookie);
    w.U16(m.start);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const ListPage &m) {
    Writer w(out, Type::ListPage);
    w.U32(m.request);
    w.U16(m.start);
    w.U16(m.next);
    w.U16(m.total);
    w.U8(static_cast<std::uint8_t>(m.count));
    for (int i = 0; i < m.count; ++i) {
        PutRoom(w, m.rooms[i]);
    }
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Create &m) {
    Writer w(out, Type::Create);
    w.U32(m.request);
    w.U64(m.cookie);
    w.U8(m.gameProtocol);
    w.U8(m.maxPlayers);
    w.U8(m.isPublic ? 1 : 0);
    w.ShortName(m.name);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Created &m) {
    Writer w(out, Type::Created);
    w.U32(m.request);
    w.U64(m.token);
    w.U32(m.roomId);
    w.Bytes(m.code, kCodeLength);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Join &m) {
    Writer w(out, Type::Join);
    w.U32(m.request);
    w.U64(m.cookie);
    w.U8(m.byCode ? 1 : 0);
    if (m.byCode) {
        w.Bytes(m.code, kCodeLength);
    } else {
        w.U32(m.roomId);
        w.U32(0); // both kinds have one length
    }
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Joined &m) {
    Writer w(out, Type::Joined);
    w.U32(m.request);
    w.U64(m.token);
    w.U16(m.peer);
    PutRoom(w, m.room);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Rebind &m) {
    Writer w(out, Type::Rebind);
    w.U32(m.request);
    w.U64(m.cookie);
    w.U32(m.roomId);
    w.U64(m.token);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Rebound &m) {
    Writer w(out, Type::Rebound);
    w.U32(m.request);
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Error &m) {
    Writer w(out, Type::Error);
    w.U32(m.request);
    w.U8(static_cast<std::uint8_t>(m.code));
    return w.Size();
}
std::size_t Write(std::uint8_t *out, const Closed &m) {
    Writer w(out, Type::Closed);
    w.U64(m.token);
    w.U8(static_cast<std::uint8_t>(m.reason));
    return w.Size();
}
std::size_t WriteKick(std::uint8_t *out, Type type, const Kick &m) {
    Writer w(out, type);
    w.U64(m.token);
    w.U16(m.peer);
    return w.Size();
}
std::size_t WriteToken(std::uint8_t *out, Type type, std::uint64_t token) {
    Writer w(out, type);
    w.U64(token);
    return w.Size();
}
void WriteDataHeader(std::uint8_t *out, const DataHeader &m) {
    Writer w(out, Type::Data);
    w.U64(m.token);
    w.U16(m.peer);
}

bool Read(const std::uint8_t *data, std::size_t size, Hello &m) {
    Reader r(data, size, Type::Hello);
    m.request = r.U32();
    r.ZerosTo(kHelloSize);
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Cookie &m) {
    Reader r(data, size, Type::Cookie);
    m.request = r.U32();
    m.cookie = r.U64();
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, List &m) {
    Reader r(data, size, Type::List);
    m.request = r.U32();
    m.cookie = r.U64();
    m.start = r.U16();
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, ListPage &m) {
    Reader r(data, size, Type::ListPage);
    m.request = r.U32();
    m.start = r.U16();
    m.next = r.U16();
    m.total = r.U16();
    m.count = r.U8();
    r.Need(m.count <= kMaxListEntries);
    r.Need(m.next > m.start); // the pages only go forward, so a list always ends
    if (!r.Good()) {
        m.count = 0;
        return false;
    }
    for (int i = 0; i < m.count; ++i) {
        r.Room(m.rooms[i]);
    }
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Create &m) {
    Reader r(data, size, Type::Create);
    m.request = r.U32();
    m.cookie = r.U64();
    m.gameProtocol = r.U8();
    m.maxPlayers = r.U8();
    r.Need(m.maxPlayers >= 2 && m.maxPlayers <= kMaxRoomPlayers);
    m.isPublic = r.Flag();
    r.ShortName(m.name);
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Created &m) {
    Reader r(data, size, Type::Created);
    m.request = r.U32();
    m.token = r.U64();
    m.roomId = r.U32();
    r.Code(m.code);
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Join &m) {
    Reader r(data, size, Type::Join);
    m.request = r.U32();
    m.cookie = r.U64();
    m.byCode = r.Flag();
    if (m.byCode) {
        r.Code(m.code);
    } else {
        m.roomId = r.U32();
        r.Need(r.U32() == 0);
    }
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Joined &m) {
    Reader r(data, size, Type::Joined);
    m.request = r.U32();
    m.token = r.U64();
    m.peer = r.U16();
    r.Need(m.peer != kHostPeer);
    r.Room(m.room);
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Rebind &m) {
    Reader r(data, size, Type::Rebind);
    m.request = r.U32();
    m.cookie = r.U64();
    m.roomId = r.U32();
    m.token = r.U64();
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Rebound &m) {
    Reader r(data, size, Type::Rebound);
    m.request = r.U32();
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Error &m) {
    Reader r(data, size, Type::Error, true);
    m.request = r.U32();
    const std::uint8_t code = r.U8();
    r.Need(code >= static_cast<std::uint8_t>(ErrorCode::Version) && code <= static_cast<std::uint8_t>(ErrorCode::RoomFull));
    m.code = static_cast<ErrorCode>(code);
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, Closed &m) {
    Reader r(data, size, Type::Closed);
    m.token = r.U64();
    const std::uint8_t reason = r.U8();
    r.Need(reason >= static_cast<std::uint8_t>(ClosedReason::HostLeft) &&
           reason <= static_cast<std::uint8_t>(ClosedReason::ServerStopped));
    m.reason = static_cast<ClosedReason>(reason);
    return r.Done();
}
bool ReadKick(const std::uint8_t *data, std::size_t size, Type type, Kick &m) {
    Reader r(data, size, type);
    m.token = r.U64();
    m.peer = r.U16();
    r.Need(m.peer != kHostPeer);
    return r.Done();
}
bool ReadToken(const std::uint8_t *data, std::size_t size, Type type, std::uint64_t &token) {
    Reader r(data, size, type);
    token = r.U64();
    return r.Done();
}
bool Read(const std::uint8_t *data, std::size_t size, DataHeader &m) {
    Reader r(data, size, Type::Data);
    m.token = r.U64();
    m.peer = r.U16();
    return r.Good() && size > kDataHeaderSize; // ReadHeader has checked the upper bound
}

bool CleanCode(const char *typed, char out[kCodeLength + 1]) {
    int n = 0;
    for (; *typed != '\0'; ++typed) {
        char c = *typed;
        if (c == ' ' || c == '-') {
            continue;
        }
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
        c = c == 'O' ? '0' : c == 'I' || c == 'L' ? '1' : c;
        if (n == kCodeLength || std::strchr(kCodeAlphabet, c) == nullptr) {
            return false;
        }
        out[n++] = c;
    }
    out[n] = '\0';
    return n == kCodeLength;
}

std::uint64_t CodeToNumber(const char code[kCodeLength + 1]) {
    std::uint64_t number = 0;
    for (int i = 0; i < kCodeLength; ++i) {
        const char *at = std::strchr(kCodeAlphabet, code[i]);
        number = (number << 5) | static_cast<std::uint64_t>(at != nullptr ? (at - kCodeAlphabet) & 31 : 0);
    }
    return number;
}

void NumberToCode(std::uint64_t number, char out[kCodeLength + 1]) {
    for (int i = kCodeLength - 1; i >= 0; --i) {
        out[i] = kCodeAlphabet[number & 31];
        number >>= 5;
    }
    out[kCodeLength] = '\0';
}

bool CleanName(const char *from, std::size_t size, Name &out) {
    out = Name{};
    const auto *s = reinterpret_cast<const std::uint8_t *>(from);
    std::size_t n = 0;
    bool blankWaiting = false;
    for (std::size_t at = 0; at < size;) {
        std::uint32_t cp = 0;
        const std::size_t length = DecodeUtf8(s, size, at, cp);
        if (length == 0) {
            ++at; // not UTF-8: this byte goes, the next may start a character again
            continue;
        }
        if (IsBlank(cp)) {
            blankWaiting = n > 0;
        } else if (!IsUnwanted(cp)) {
            if (n + (blankWaiting ? 1 : 0) + length > static_cast<std::size_t>(kMaxName) - 1) {
                break;
            }
            if (blankWaiting) {
                out.s[n++] = ' ';
                blankWaiting = false;
            }
            std::memcpy(out.s + n, from + at, length);
            n += length;
        }
        at += length;
    }
    return n == size && std::memcmp(out.s, from, size) == 0;
}

} // namespace net::relay
