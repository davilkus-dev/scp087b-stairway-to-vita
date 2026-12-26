#pragma once

// One UDP message as Blitz3D's streams write and read it (bbsockets.cpp:61-111, bbstream.cpp:30-117), and the two text
// functions the protocol of server.bb leans on (Int and Mid). Little-endian on every computer, no allocation.
//
// Reading NEVER fails, as in Blitz: past the end a byte or an integer is 0, a float 0.0, a line "". A number that is
// only partly there has its low bytes filled and the rest 0 (bbstream.cpp:33: `int n=0; read( &n,4 )`). What Blitz does
// not tell and we want to know (did a read go past the end?) is Short().

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace net {

// The longest line that is kept while reading; the longest one the original writes is "map" and 272 digits. The rest of
// a longer line is read and thrown away, so that the fields behind it stay where Blitz finds them.
constexpr std::size_t kMaxRawLine = 1024;

// A line as it came: bytes of the original's code page, without CR and LF; may hold zeros, as in Blitz.
struct RawLine {
    char s[kMaxRawLine];
    std::size_t length = 0;
    bool cut = false; // it was longer than kMaxRawLine
    std::string_view View() const { return {s, length}; }
};

class BlitzReader {
  public:
    BlitzReader(const std::uint8_t *data, std::size_t size) : data_(data), size_(size) {}

    std::size_t Avail() const { return size_ - pos_; } // ReadAvail
    bool Short() const { return short_; }              // a read wanted more than there was (ours, not in Blitz)
    const std::uint8_t *Rest() const { return data_ + pos_; }

    std::int32_t ReadByte() { return static_cast<std::int32_t>(Raw(1)); } // 0..255
    std::int32_t ReadInt() { return static_cast<std::int32_t>(Raw(4)); }
    float ReadFloat(); // the bits as they are: may be a NaN or infinite
    void ReadLine(RawLine &line);

  private:
    std::uint32_t Raw(std::size_t want);

    const std::uint8_t *data_;
    std::size_t size_;
    std::size_t pos_ = 0;
    bool short_ = false;
};

// Writes into the caller's buffer. What does not fit is dropped and Size() is 0 from then on: a message goes out whole
// or not at all.
class BlitzWriter {
  public:
    BlitzWriter(std::uint8_t *data, std::size_t capacity) : data_(data), capacity_(capacity) {}

    void WriteByte(std::int32_t v) { Raw(static_cast<std::uint32_t>(v), 1); } // the low 8 bits (bbstream.cpp:84)
    void WriteInt(std::int32_t v) { Raw(static_cast<std::uint32_t>(v), 4); }
    void WriteFloat(float v);
    void WriteLine(std::string_view text); // the bytes, then CR LF
    void WriteLine(std::int32_t v);        // an integer given to WriteLine becomes its decimal text (basic.cpp:150)
    void WriteBytes(const void *bytes, std::size_t n);

    std::size_t Left() const { return overflow_ ? 0 : capacity_ - pos_; }
    std::size_t Size() const { return overflow_ ? 0 : pos_; }

  private:
    void Raw(std::uint32_t v, std::size_t n);

    std::uint8_t *data_;
    std::size_t capacity_;
    std::size_t pos_ = 0;
    bool overflow_ = false;
};

// Int(s$), also where a text is given to an integer (basic.cpp:145: atoi): blanks, one sign, digits up to the first
// other byte; no digits: 0. Beyond 32 bits it wraps (docs/research/BLITZ_TEXT_NUMBERS.md, row 5).
std::int32_t BlitzInt(std::string_view s);

// Mid(s$, start, count) (bbstring.cpp:42): `start` counts from 1, a negative count means to the end. (Blitz stops with
// an error below 1; the protocol never does that, here it is taken as 1.)
std::string_view BlitzMid(std::string_view s, int start, int count = -1);

// Str(n) into `out`; returns the text.
struct IntText {
    char s[12];
};
std::string_view BlitzStr(std::int32_t n, IntText &out);

} // namespace net
