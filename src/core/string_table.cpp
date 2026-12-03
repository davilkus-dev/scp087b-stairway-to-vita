#include "core/string_table.h"

#include "core/utf8.h"

#include <algorithm>
#include <cstring>

namespace core {
namespace {

constexpr char kEnterPlaceholder[] = "{enter}";
constexpr std::size_t kEnterLength = sizeof(kEnterPlaceholder) - 1;
constexpr char kStartPlaceholder[] = "{start}"; // M3 step 3.6 (D-138): the Start button symbol
constexpr std::size_t kStartLength = sizeof(kStartPlaceholder) - 1;

bool IsKeyChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
}

bool IsSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

bool ValidUtf8(const char *text, std::size_t length) {
    for (std::size_t i = 0; i < length;) {
        const std::size_t start = i;
        DecodeUtf8(text, length, i);
        if (i == start + 1 && static_cast<unsigned char>(text[start]) >= 0x80) { // one byte that did not decode
            return false;
        }
    }
    return true;
}

} // namespace

const char *StringTable::StatusText(Status status) {
    switch (status) {
    case Status::Ok:
        return "ok";
    case Status::MissingEquals:
        return "line has no '='";
    case Status::BadKey:
        return "key is empty or has a character outside [a-z0-9_.]";
    case Status::DuplicateKey:
        return "duplicate key";
    case Status::BadPlaceholder:
        return "'{' that is not {enter} or {start}";
    case Status::NotUtf8:
        return "not valid UTF-8";
    }
    return "?";
}

StringTable::Status StringTable::Parse(const char *data, std::size_t size, unsigned &errorLine) {
    entries_.clear();
    errorLine = 0;
    unsigned lineNumber = 0;
    std::size_t pos = 0;
    // A UTF-8 byte order mark at the start is skipped (Windows editors add it).
    if (size >= 3 && static_cast<unsigned char>(data[0]) == 0xEF && static_cast<unsigned char>(data[1]) == 0xBB &&
        static_cast<unsigned char>(data[2]) == 0xBF) {
        pos = 3;
    }
    const auto fail = [&](Status status) {
        entries_.clear();
        errorLine = lineNumber;
        return status;
    };
    while (pos < size) {
        std::size_t end = pos;
        while (end < size && data[end] != '\n') {
            ++end;
        }
        ++lineNumber;
        std::size_t begin = pos;
        std::size_t stop = end;
        pos = end + 1;
        while (begin < stop && IsSpace(data[begin])) {
            ++begin;
        }
        while (stop > begin && IsSpace(data[stop - 1])) {
            --stop;
        }
        if (begin == stop || data[begin] == '#') {
            continue;
        }
        const char *equals = static_cast<const char *>(std::memchr(data + begin, '=', stop - begin));
        if (equals == nullptr) {
            return fail(Status::MissingEquals);
        }
        std::size_t keyEnd = static_cast<std::size_t>(equals - data);
        std::size_t valueBegin = keyEnd + 1;
        while (keyEnd > begin && IsSpace(data[keyEnd - 1])) {
            --keyEnd;
        }
        while (valueBegin < stop && IsSpace(data[valueBegin])) {
            ++valueBegin;
        }
        if (keyEnd == begin) {
            return fail(Status::BadKey);
        }
        for (std::size_t i = begin; i < keyEnd; ++i) {
            if (!IsKeyChar(data[i])) {
                return fail(Status::BadKey);
            }
        }
        if (!ValidUtf8(data + valueBegin, stop - valueBegin)) {
            return fail(Status::NotUtf8);
        }
        Entry entry;
        entry.line = lineNumber;
        entry.key.assign(data + begin, keyEnd - begin);
        entry.raw.assign(data + valueBegin, stop - valueBegin);
        for (std::size_t i = 0; i < entry.raw.size(); ++i) {
            if (entry.raw[i] == '{' && entry.raw.compare(i, kEnterLength, kEnterPlaceholder) != 0 &&
                entry.raw.compare(i, kStartLength, kStartPlaceholder) != 0) {
                return fail(Status::BadPlaceholder);
            }
        }
        entries_.push_back(static_cast<Entry &&>(entry));
    }
    std::sort(entries_.begin(), entries_.end(), [](const Entry &a, const Entry &b) { return a.key < b.key; });
    for (std::size_t i = 1; i < entries_.size(); ++i) {
        if (entries_[i].key == entries_[i - 1].key) {
            lineNumber = std::max(entries_[i].line, entries_[i - 1].line); // the second occurrence
            return fail(Status::DuplicateKey);
        }
    }
    Expand();
    return Status::Ok;
}

void StringTable::SetEnterSymbol(const char *utf8) {
    enter_ = utf8;
    Expand();
}

void StringTable::Expand() {
    for (Entry &e : entries_) {
        e.text.clear();
        for (std::size_t i = 0; i < e.raw.size();) {
            if (e.raw.compare(i, kEnterLength, kEnterPlaceholder) == 0) {
                e.text += enter_;
                i += kEnterLength;
            } else if (e.raw.compare(i, kStartLength, kStartPlaceholder) == 0) {
                e.text += kSymbolStart;
                i += kStartLength;
            } else {
                e.text += e.raw[i++];
            }
        }
    }
}

const char *StringTable::Get(const char *key) const {
    std::size_t low = 0;
    std::size_t high = entries_.size();
    while (low < high) {
        const std::size_t mid = (low + high) / 2;
        const int order = entries_[mid].key.compare(key);
        if (order == 0) {
            return entries_[mid].text.c_str();
        }
        if (order < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return nullptr;
}

} // namespace core
