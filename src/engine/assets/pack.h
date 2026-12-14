#pragma once

// Reader for the asset packs written by tools/assets (format: docs/ASSETS.md, "Packs and
// manifest"; the host-side twin of these rules is tests/pack_reader_port.py).
//
// Plain C++17: no Vita headers, no vitaGL, no SoLoud (layering rule 8). All file access goes
// through platform::FileReader (sceIoOpen / sceIoRead in large requests, M3 step 3.2, D-134
// Proposed; M2 used <cstdio>). The caller passes the path ("app0:assets/game.pak"). No exceptions
// leave this module: every failure is a Status. Not thread-safe: one thread at a time per Pack.

#include "platform/file_reader.h"

#include <cstddef>
#include <cstdint>

namespace assets {

enum class Status : std::uint8_t {
    Ok = 0,
    // Environment.
    OpenFailed,  // the file could not be opened
    IoError,     // a read failed, or fewer bytes than the header and TOC promise
    OutOfMemory, // the one allocation Open makes failed
    // Header.
    BadMagic,         // not "VPAK"
    BadVersion,       // not format version 1
    BadHeaderSize,    // header_size field is not 64
    BadHeaderPadding, // header bytes 40..63 are not zero
    BadPackId,        // pack id differs from the one the caller expects
    BadFileSize,      // real file size differs from the header, is over 2 GiB, or is below 64
    BadAlignment,     // file size or data start is not a multiple of 4096
    BadTableLayout,   // TOC, strings and data do not follow each other inside the file
    // Table of contents.
    BadEntryPath,      // empty path, outside the string table, or a byte outside [a-z0-9_.-/]
    BadEntryFlags,     // flags byte is not 0
    BadEntryAlignment, // data offset is not a multiple of 4096
    BadEntryRange,     // data lies before the data start or past the end of the file
    NotSorted,         // paths are not in strictly ascending byte order
    // Use of an open pack.
    NotOpen,
    BadIndex,
    BufferTooSmall,
};

// Short fixed text for logs, e.g. "bad magic".
const char *StatusText(Status status);

// One TOC entry, decoded. Layout of the file fields: docs/ASSETS.md.
struct Entry {
    std::uint32_t pathOffset; // into the string table (use Pack::Name)
    std::uint32_t dataOffset; // from the start of the file, multiple of 4096
    std::uint32_t dataSize;   // stored bytes, uncompressed
    std::uint32_t crc32;      // CRC-32 of the stored bytes (not checked by Open or Read)
    std::uint32_t sourceSize; // size of the original file
    std::uint32_t meta0;      // converter fields: width, frame count, vertex count, ...
    std::uint32_t meta1;
    std::uint16_t pathLength;
    std::uint8_t type; // 0 raw, 1 texture, 2 pcm, 3 ogg, 4 mesh, 5 font, 6 ogg_stream (D-176)
    std::uint8_t reserved;
};
static_assert(sizeof(Entry) == 32, "Entry is meant to be as small as a TOC record");

// A path inside the string table: not NUL terminated, valid while the Pack is open.
struct Name {
    const char *data;
    std::uint32_t length;
};

class Pack {
  public:
    static constexpr std::uint32_t kNotFound = 0xFFFFFFFFu;

    Pack() = default;
    ~Pack();
    Pack(const Pack &) = delete;
    Pack &operator=(const Pack &) = delete;

    // Opens the file, checks the header and every TOC record against docs/ASSETS.md, and keeps
    // the file open for Read. The only heap allocation of this class is made here: one block of
    // 32 bytes per entry plus the string table (the paths), freed by Close. Opening again closes
    // first. On failure nothing stays open.
    Status Open(const char *path, std::uint32_t expectedPackId);
    void Close();
    bool IsOpen() const { return file_.IsOpen(); }

    // While open: the header's entry count and the file size. After a failed Open: what was
    // read before the failure (0 if nothing), for diagnostics.
    std::uint32_t EntryCount() const { return entryCount_; }
    std::uint32_t FileSize() const { return fileSize_; }

    // nullptr if the pack is not open or the index is out of range. Entries are sorted by path.
    const Entry *At(std::uint32_t index) const;
    Name PathOf(const Entry &entry) const;

    // Binary search. `path` is NUL terminated and already normalised (lowercase, '/', see
    // docs/ASSETS.md). Returns the entry index or kNotFound.
    std::uint32_t Find(const char *path) const;

    // Copies the entry's stored bytes (entry.dataSize) to `buffer`. BufferTooSmall if `capacity`
    // is less; nothing is read then. Does not check the CRC: compare Crc32() with entry.crc32.
    Status Read(std::uint32_t index, void *buffer, std::size_t capacity);

    // M7 step 7.4 (D-156): `size` bytes of the entry starting `offset` bytes into its stored data, so that the loader can read an
    // entry in requests of its own (and look at the pause state between them). BadIndex / BufferTooSmall if the range is outside the
    // entry. Consecutive parts of one entry are sequential reads (no seek).
    Status ReadPart(std::uint32_t index, std::uint32_t offset, void *buffer, std::size_t size);

  private:
    Status Load(std::uint32_t expectedPackId);
    void Release();

    platform::FileReader file_;
    void *block_ = nullptr; // entries_ followed by the string table
    Entry *entries_ = nullptr;
    const char *strings_ = nullptr;
    std::uint32_t entryCount_ = 0;
    std::uint32_t fileSize_ = 0;
};

// CRC-32 with the zlib polynomial (0xEDB88320, reflected), the same as Python's zlib.crc32.
// Pass the previous result as `crc` to continue over more data (start with 0).
std::uint32_t Crc32(const void *data, std::size_t size, std::uint32_t crc = 0);

} // namespace assets
