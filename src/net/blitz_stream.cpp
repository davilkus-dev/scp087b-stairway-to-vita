#include "net/blitz_stream.h"

namespace net {

std::uint32_t BlitzReader::Raw(std::size_t want) {
    std::size_t n = size_ - pos_;
    if (n < want) {
        short_ = true;
    } else {
        n = want;
    }
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < n; ++i) {
        value |= static_cast<std::uint32_t>(data_[pos_ + i]) << (8 * i);
    }
    pos_ += n;
    return value;
}

float BlitzReader::ReadFloat() {
    const std::uint32_t bits = Raw(4);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

void BlitzReader::ReadLine(RawLine &line) {
    line.length = 0;
    line.cut = false;
    for (;;) {
        if (pos_ == size_) {
            short_ = true; // no end of line: Blitz gives what there was (bbstream.cpp:77)
            return;
        }
        const char c = static_cast<char>(data_[pos_++]);
        if (c == '\n') {
            return;
        }
        if (c == '\r') {
            continue; // every CR is dropped, not only the one before the LF (bbstream.cpp:79)
        }
        if (line.length < kMaxRawLine) {
            line.s[line.length++] = c;
        } else {
            line.cut = true;
        }
    }
}

void BlitzWriter::Raw(std::uint32_t v, std::size_t n) {
    std::uint8_t bytes[4];
    for (std::size_t i = 0; i < n; ++i) {
        bytes[i] = static_cast<std::uint8_t>(v >> (8 * i));
    }
    WriteBytes(bytes, n);
}

void BlitzWriter::WriteBytes(const void *bytes, std::size_t n) {
    if (overflow_ || n > capacity_ - pos_) {
        overflow_ = true;
        return;
    }
    if (n > 0) {
        std::memcpy(data_ + pos_, bytes, n);
        pos_ += n;
    }
}

void BlitzWriter::WriteFloat(float v) {
    std::uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    Raw(bits, 4);
}

void BlitzWriter::WriteLine(std::string_view text) {
    WriteBytes(text.data(), text.size());
    WriteBytes("\r\n", 2);
}

void BlitzWriter::WriteLine(std::int32_t v) {
    IntText text;
    WriteLine(BlitzStr(v, text));
}

std::int32_t BlitzInt(std::string_view s) {
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || (s[i] >= '\t' && s[i] <= '\r'))) {
        ++i;
    }
    bool negative = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
        negative = s[i] == '-';
        ++i;
    }
    std::uint32_t value = 0;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) {
        value = value * 10u + static_cast<std::uint32_t>(s[i] - '0');
    }
    return static_cast<std::int32_t>(negative ? 0u - value : value);
}

std::string_view BlitzMid(std::string_view s, int start, int count) {
    std::size_t from = start < 1 ? 0 : static_cast<std::size_t>(start - 1);
    if (from > s.size()) {
        from = s.size();
    }
    return count < 0 ? s.substr(from) : s.substr(from, static_cast<std::size_t>(count));
}

std::string_view BlitzStr(std::int32_t n, IntText &out) {
    std::uint32_t rest = static_cast<std::uint32_t>(n);
    if (n < 0) {
        rest = 0u - rest;
    }
    std::size_t at = sizeof(out.s);
    do {
        out.s[--at] = static_cast<char>('0' + rest % 10u);
        rest /= 10u;
    } while (rest != 0);
    if (n < 0) {
        out.s[--at] = '-';
    }
    return {out.s + at, sizeof(out.s) - at};
}

} // namespace net
