#pragma once

// Read-only access to one file through the Vita's own I/O calls (sceIoOpen / sceIoRead), in large
// requests. The only product read path of the engine (M3 step 3.2, D-134 Proposed): assets::Pack
// reads its header, table and entries through it, so no other module includes <psp2/io/...>.
//
// The platform layer is the only place that includes <psp2/...> (layering rule 8); this header is
// plain C++. One thread at a time per FileReader. All offsets and sizes are 64-bit in the API and
// limited by the file system (the packs are under 2 GiB).
//
// D-134 comparison (debug module only): `ReadAt` takes the request size so that the debug test can
// log MB/s for several sizes next to plain stdio. If the owner's numbers pick stdio, this file and
// file_reader.cpp are deleted and assets::Pack goes back to <cstdio> (see D-134).

#include <cstddef>
#include <cstdint>

namespace platform {

class FileReader {
  public:
    // Bytes asked from the kernel per sceIoRead call. A multiple of 4096: pack entries start on
    // 4 KiB boundaries and are padded to 4 KiB, so an entry read is a whole number of requests
    // (plus the entry's own tail).
    static constexpr std::size_t kDefaultRequestBytes = 1024 * 1024;

    FileReader() = default;
    ~FileReader();
    FileReader(const FileReader &) = delete;
    FileReader &operator=(const FileReader &) = delete;

    // Opens `path` read-only and measures its size. False if it cannot be opened or measured; the
    // reader is closed then. Opening again closes first.
    bool Open(const char *path);
    void Close();
    bool IsOpen() const { return fd_ >= 0; }

    // Size in bytes after a successful Open, else 0.
    std::uint64_t Size() const { return size_; }

    // Reads exactly `size` bytes starting at `offset` into `destination`, in requests of at most
    // `requestBytes`. A sequential read that continues where the previous one ended issues no
    // seek. False on any error or a short file (the contents of `destination` are then undefined).
    bool ReadAt(std::uint64_t offset, void *destination, std::size_t size,
                std::size_t requestBytes = kDefaultRequestBytes);

  private:
    int fd_ = -1;
    std::uint64_t size_ = 0;
    std::uint64_t position_ = 0; // where the kernel's file pointer is, valid while IsOpen
};

} // namespace platform
