#include "file_reader.h"

#include <psp2/io/fcntl.h>

namespace platform {

FileReader::~FileReader() {
    Close();
}

void FileReader::Close() {
    if (fd_ >= 0) {
        sceIoClose(fd_);
    }
    fd_ = -1;
    size_ = 0;
    position_ = 0;
}

bool FileReader::Open(const char *path) {
    Close();
    const SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (fd < 0) {
        return false;
    }
    const SceOff end = sceIoLseek(fd, 0, SCE_SEEK_END);
    if (end < 0 || sceIoLseek(fd, 0, SCE_SEEK_SET) != 0) {
        sceIoClose(fd);
        return false;
    }
    fd_ = fd;
    size_ = static_cast<std::uint64_t>(end);
    position_ = 0;
    return true;
}

bool FileReader::ReadAt(std::uint64_t offset, void *destination, std::size_t size, std::size_t requestBytes) {
    if (fd_ < 0 || requestBytes == 0 || offset > size_ || size > size_ - offset) {
        return false;
    }
    if (size == 0) {
        return true;
    }
    if (offset != position_) {
        const SceOff moved = sceIoLseek(fd_, static_cast<SceOff>(offset), SCE_SEEK_SET);
        if (moved != static_cast<SceOff>(offset)) {
            position_ = ~std::uint64_t{0}; // unknown: the next call seeks again
            return false;
        }
        position_ = offset;
    }
    auto *out = static_cast<std::uint8_t *>(destination);
    std::size_t remaining = size;
    while (remaining != 0) {
        const std::size_t ask = remaining < requestBytes ? remaining : requestBytes;
        const SceSSize got = sceIoRead(fd_, out, static_cast<SceSize>(ask));
        if (got <= 0) {
            position_ = ~std::uint64_t{0};
            return false;
        }
        // A short read is legal for the kernel; keep going until the request is complete.
        out += got;
        remaining -= static_cast<std::size_t>(got);
        position_ += static_cast<std::uint64_t>(got);
    }
    return true;
}

} // namespace platform
