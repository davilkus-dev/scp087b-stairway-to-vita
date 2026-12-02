#include "pack.h"

#include <cstdlib>
#include <cstring>

namespace assets {
namespace {

constexpr std::uint32_t kHeaderSize = 64;
constexpr std::uint32_t kEntrySize = 32;
constexpr std::uint32_t kAlign = 4096;
constexpr std::uint32_t kVersion = 1;
constexpr std::uint64_t kMaxFileSize = 0x7FFFFFFFu; // fseek and ftell use a 32-bit long on the Vita
constexpr std::uint32_t kTocChunk = 64;             // TOC records read per fread

std::uint32_t Le16(const std::uint8_t *p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8);
}

std::uint32_t Le32(const std::uint8_t *p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

// The path alphabet of tools/assets/paths.py.
bool PathByteOk(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-' || c == '/';
}

// Byte-wise order, a shorter path first when it is a prefix of the other (Python bytes order).
int CompareNames(const char *a, std::size_t aLength, const char *b, std::size_t bLength) {
    const std::size_t common = aLength < bLength ? aLength : bLength;
    const int result = common == 0 ? 0 : std::memcmp(a, b, common);
    if (result != 0) {
        return result;
    }
    return aLength < bLength ? -1 : (aLength > bLength ? 1 : 0);
}

bool SeekTo(std::FILE *file, std::uint64_t offset) {
    return std::fseek(file, static_cast<long>(offset), SEEK_SET) == 0;
}

struct Crc32Table {
    std::uint32_t value[256];
};

constexpr Crc32Table MakeCrc32Table() {
    Crc32Table table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit) {
            c = (c & 1u) != 0 ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        table.value[i] = c;
    }
    return table;
}

constexpr Crc32Table kCrc32Table = MakeCrc32Table();

constexpr std::uint32_t Crc32Update(const unsigned char *data, std::size_t size, std::uint32_t crc) {
    std::uint32_t c = ~crc;
    for (std::size_t i = 0; i < size; ++i) {
        c = kCrc32Table.value[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return ~c;
}

// Compile-time check of the polynomial: the standard CRC-32 test vector, and continuing a result.
constexpr unsigned char kCheckText[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
static_assert(Crc32Update(kCheckText, 9, 0) == 0xCBF43926u, "CRC-32 (zlib) of \"123456789\"");
static_assert(Crc32Update(kCheckText + 4, 5, Crc32Update(kCheckText, 4, 0)) == 0xCBF43926u,
              "CRC-32 continues from a previous result");
static_assert(Crc32Update(kCheckText, 0, 0) == 0u, "CRC-32 of nothing is 0");

} // namespace

const char *StatusText(Status status) {
    switch (status) {
    case Status::Ok:
        return "ok";
    case Status::OpenFailed:
        return "open failed";
    case Status::IoError:
        return "read error";
    case Status::OutOfMemory:
        return "out of memory";
    case Status::BadMagic:
        return "bad magic";
    case Status::BadVersion:
        return "bad version";
    case Status::BadHeaderSize:
        return "bad header size";
    case Status::BadHeaderPadding:
        return "bad header padding";
    case Status::BadPackId:
        return "bad pack id";
    case Status::BadFileSize:
        return "bad file size";
    case Status::BadAlignment:
        return "bad alignment";
    case Status::BadTableLayout:
        return "bad table layout";
    case Status::BadEntryPath:
        return "bad entry path";
    case Status::BadEntryFlags:
        return "bad entry flags";
    case Status::BadEntryAlignment:
        return "bad entry alignment";
    case Status::BadEntryRange:
        return "bad entry range";
    case Status::NotSorted:
        return "entries not sorted";
    case Status::NotOpen:
        return "pack not open";
    case Status::BadIndex:
        return "bad entry index";
    case Status::BufferTooSmall:
        return "buffer too small";
    }
    return "unknown status";
}

std::uint32_t Crc32(const void *data, std::size_t size, std::uint32_t crc) {
    return Crc32Update(static_cast<const unsigned char *>(data), size, crc);
}

Pack::~Pack() {
    Close();
}

void Pack::Release() {
    if (file_ != nullptr) {
        std::fclose(file_);
        file_ = nullptr;
    }
    std::free(block_);
    block_ = nullptr;
    entries_ = nullptr;
    strings_ = nullptr;
}

void Pack::Close() {
    Release();
    entryCount_ = 0;
    fileSize_ = 0;
}

Status Pack::Open(const char *path, std::uint32_t expectedPackId) {
    Close();
    file_ = std::fopen(path, "rb");
    if (file_ == nullptr) {
        return Status::OpenFailed;
    }
    const Status status = Load(expectedPackId);
    if (status != Status::Ok) {
        Release(); // entryCount_ and fileSize_ stay for the caller's log
    }
    return status;
}

// Rules and their order are mirrored by tests/pack_reader_port.py: keep the two in step.
Status Pack::Load(std::uint32_t expectedPackId) {
    if (std::fseek(file_, 0, SEEK_END) != 0) {
        return Status::IoError;
    }
    const long measured = std::ftell(file_);
    if (measured < 0) {
        return Status::IoError;
    }
    const std::uint64_t actualSize = static_cast<std::uint64_t>(measured);
    if (actualSize < kHeaderSize || actualSize > kMaxFileSize) {
        return Status::BadFileSize;
    }
    fileSize_ = static_cast<std::uint32_t>(actualSize);

    std::uint8_t header[kHeaderSize];
    if (!SeekTo(file_, 0) || std::fread(header, 1, kHeaderSize, file_) != kHeaderSize) {
        return Status::IoError;
    }
    if (std::memcmp(header, "VPAK", 4) != 0) {
        return Status::BadMagic;
    }
    if (Le16(header + 4) != kVersion) {
        return Status::BadVersion;
    }
    if (Le16(header + 6) != kHeaderSize) {
        return Status::BadHeaderSize;
    }
    for (std::size_t i = 40; i < kHeaderSize; ++i) {
        if (header[i] != 0) {
            return Status::BadHeaderPadding;
        }
    }
    const std::uint32_t packId = Le32(header + 8);
    const std::uint32_t count = Le32(header + 12);
    const std::uint64_t tocOffset = Le32(header + 16);
    const std::uint64_t stringsOffset = Le32(header + 20);
    const std::uint64_t stringsSize = Le32(header + 24);
    const std::uint64_t dataStart = Le32(header + 28);
    const std::uint64_t fileSize = Le32(header + 32);
    entryCount_ = count;
    if (packId != expectedPackId) {
        return Status::BadPackId;
    }
    if (fileSize != actualSize) {
        return Status::BadFileSize;
    }
    if (fileSize % kAlign != 0 || dataStart % kAlign != 0) {
        return Status::BadAlignment;
    }
    // Header, TOC, strings, then data; each part inside the file (sums in 64 bits cannot wrap).
    if (tocOffset < kHeaderSize || tocOffset + static_cast<std::uint64_t>(count) * kEntrySize > stringsOffset ||
        stringsOffset + stringsSize > dataStart || dataStart > fileSize) {
        return Status::BadTableLayout;
    }

    // One block: the decoded entries, then the path strings.
    const std::uint64_t blockSize = static_cast<std::uint64_t>(count) * sizeof(Entry) + stringsSize;
    if (blockSize > kMaxFileSize) {
        return Status::OutOfMemory;
    }
    block_ = std::malloc(blockSize == 0 ? 1 : static_cast<std::size_t>(blockSize));
    if (block_ == nullptr) {
        return Status::OutOfMemory;
    }
    entries_ = static_cast<Entry *>(block_);
    char *strings = reinterpret_cast<char *>(entries_ + count);
    strings_ = strings;
    if (stringsSize != 0 &&
        (!SeekTo(file_, stringsOffset) || std::fread(strings, 1, static_cast<std::size_t>(stringsSize), file_) !=
                                              static_cast<std::size_t>(stringsSize))) {
        return Status::IoError;
    }

    std::uint8_t raw[kTocChunk * kEntrySize];
    if (count != 0 && !SeekTo(file_, tocOffset)) {
        return Status::IoError;
    }
    for (std::uint32_t first = 0; first < count; first += kTocChunk) {
        const std::uint32_t inChunk = count - first < kTocChunk ? count - first : kTocChunk;
        if (std::fread(raw, kEntrySize, inChunk, file_) != inChunk) {
            return Status::IoError;
        }
        for (std::uint32_t k = 0; k < inChunk; ++k) {
            const std::uint8_t *r = raw + k * kEntrySize;
            const std::uint32_t index = first + k;
            Entry &e = entries_[index];
            e.pathOffset = Le32(r);
            e.pathLength = static_cast<std::uint16_t>(Le16(r + 4));
            e.type = r[6];
            e.reserved = 0;
            const std::uint8_t flags = r[7];
            e.dataOffset = Le32(r + 8);
            e.dataSize = Le32(r + 12);
            e.crc32 = Le32(r + 16);
            e.sourceSize = Le32(r + 20);
            e.meta0 = Le32(r + 24);
            e.meta1 = Le32(r + 28);

            if (e.pathLength == 0 || static_cast<std::uint64_t>(e.pathOffset) + e.pathLength > stringsSize) {
                return Status::BadEntryPath;
            }
            for (std::uint32_t c = 0; c < e.pathLength; ++c) {
                if (!PathByteOk(strings[e.pathOffset + c])) {
                    return Status::BadEntryPath;
                }
            }
            if (flags != 0) {
                return Status::BadEntryFlags;
            }
            if (e.dataOffset % kAlign != 0) {
                return Status::BadEntryAlignment;
            }
            if (e.dataOffset < dataStart || static_cast<std::uint64_t>(e.dataOffset) + e.dataSize > fileSize) {
                return Status::BadEntryRange;
            }
            if (index != 0) {
                const Entry &previous = entries_[index - 1];
                if (CompareNames(strings + previous.pathOffset, previous.pathLength, strings + e.pathOffset,
                                 e.pathLength) >= 0) {
                    return Status::NotSorted;
                }
            }
        }
    }
    return Status::Ok;
}

const Entry *Pack::At(std::uint32_t index) const {
    if (entries_ == nullptr || index >= entryCount_) {
        return nullptr;
    }
    return entries_ + index;
}

Name Pack::PathOf(const Entry &entry) const {
    return Name{strings_ + entry.pathOffset, entry.pathLength};
}

std::uint32_t Pack::Find(const char *path) const {
    if (entries_ == nullptr || path == nullptr) {
        return kNotFound;
    }
    const std::size_t length = std::strlen(path);
    std::uint32_t low = 0;
    std::uint32_t high = entryCount_;
    while (low < high) {
        const std::uint32_t middle = low + (high - low) / 2;
        const Entry &e = entries_[middle];
        const int order = CompareNames(strings_ + e.pathOffset, e.pathLength, path, length);
        if (order == 0) {
            return middle;
        }
        if (order < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return kNotFound;
}

Status Pack::Read(std::uint32_t index, void *buffer, std::size_t capacity) {
    if (file_ == nullptr || entries_ == nullptr) {
        return Status::NotOpen;
    }
    if (index >= entryCount_) {
        return Status::BadIndex;
    }
    const Entry &e = entries_[index];
    if (e.dataSize > capacity) {
        return Status::BufferTooSmall;
    }
    if (e.dataSize == 0) {
        return Status::Ok;
    }
    if (!SeekTo(file_, e.dataOffset) || std::fread(buffer, 1, e.dataSize, file_) != e.dataSize) {
        return Status::IoError;
    }
    return Status::Ok;
}

} // namespace assets
