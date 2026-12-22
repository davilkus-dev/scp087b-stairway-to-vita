#pragma once

// Read-only access to one file through the Vita's own I/O calls (sceIoOpen / sceIoRead), in large
// requests. The only product read path of the engine (M3 step 3.2, D-134 Proposed): assets::Pack
// reads its header, table and entries through it, so no other module includes <psp2/io/...>.
//
// The platform layer is the only place that includes <psp2/...> (layering rule 8); this header is
// plain C++. One thread at a time per FileReader. All offsets and sizes are 64-bit in the API and
// limited by the file system (the packs are under 2 GiB).
//
// D-134 (accepted): sceIoRead in 1 MiB requests is the one read path, measured at 11.8 MB/s on the owner's
// SD2Vita against 3.0 MB/s for stdio.
//
// M7 step 7.4 (D-156): the read pump of M6 step 6.6 (a frame of the loading screen called back after every request) is gone. Reads of
// the loading phases run on the loader thread (engine/assets/pack_loader.h), which does nothing else, so a read is never interleaved
// with frames or uploads and never calls back into the caller.

#include <cstddef>
#include <cstdint>

namespace platform {

class FileReader {
  public:
    // Bytes asked from the kernel per sceIoRead call. A multiple of 4096: pack entries start on
    // 4 KiB boundaries and are padded to 4 KiB, so an entry read is a whole number of requests
    // (plus the entry's own tail).
    static constexpr std::size_t kRequestBytes = 1024 * 1024;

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
    // `kRequestBytes`. A sequential read that continues where the previous one ended issues no
    // seek. False on any error or a short file (the contents of `destination` are then undefined).
    bool ReadAt(std::uint64_t offset, void *destination, std::size_t size);

  private:
    int fd_ = -1;
    char name_[48] = {}; // the path's tail, for the report of a slow access (io_watch.h, D-187)
    std::uint64_t size_ = 0;
    std::uint64_t position_ = 0; // where the kernel's file pointer is, valid while IsOpen
};

} // namespace platform
