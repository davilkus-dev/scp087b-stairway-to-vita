#include "file_reader.h"

#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>

namespace platform {
namespace {

// The read pump (file_reader.h). Written by the main thread before the loads start and after they end; read by the thread that
// loads (the same one), so nothing here is shared between running threads.
constexpr std::size_t kPumpRequestBytes = 256 * 1024; // a multiple of 4096
ReadPump g_pump = nullptr;
void *g_pumpUser = nullptr;
int g_pumpThread = 0;
bool g_inPump = false;

void RunPump() {
    if (g_pump == nullptr || g_inPump || sceKernelGetThreadId() != g_pumpThread) {
        return;
    }
    g_inPump = true;
    g_pump(g_pumpUser);
    g_inPump = false;
}

} // namespace

void SetReadPump(ReadPump pump, void *user) {
    g_pump = pump;
    g_pumpUser = user;
    g_pumpThread = pump != nullptr ? sceKernelGetThreadId() : 0;
}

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

bool FileReader::ReadAt(std::uint64_t offset, void *destination, std::size_t size) {
    if (fd_ < 0 || offset > size_ || size > size_ - offset) {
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
        // The thread that has the read pump asks for smaller pieces, so a frame can come at least every ~25-40 ms of reading (M6 step 6.6);
        // every other thread keeps the 1 MiB requests of D-134.
        const std::size_t limit = (g_pump != nullptr && sceKernelGetThreadId() == g_pumpThread) ? kPumpRequestBytes : kRequestBytes;
        const std::size_t ask = remaining < limit ? remaining : limit;
        const SceSSize got = sceIoRead(fd_, out, static_cast<SceSize>(ask));
        if (got <= 0) {
            position_ = ~std::uint64_t{0};
            return false;
        }
        // A short read is legal for the kernel; keep going until the request is complete.
        out += got;
        remaining -= static_cast<std::size_t>(got);
        position_ += static_cast<std::uint64_t>(got);
        RunPump(); // M6 step 6.6: a frame of the boot between two requests (a no-op unless the boot set a pump)
    }
    return true;
}

} // namespace platform
