#include "log.h"

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

#include <cstdarg>

namespace platform {
namespace {

constexpr char kDataDirectory[] = "ux0:data/DAVG00087";
constexpr long kRotationBytes = 256 * 1024;

} // namespace

Log::Log(const char *name, Mode mode) : mode_(mode) {
    sceIoMkdir(kDataDirectory, 0777);
    std::snprintf(path_, sizeof(path_), "%s/%s", kDataDirectory, name);
    Open();
}

Log::~Log() {
    Close();
}

void Log::Open() {
    const bool append = mode_ == Mode::AppendRotating;
    file_ = std::fopen(path_, append ? "a" : "w");
    if (file_ != nullptr) {
        std::setvbuf(file_, buffer_, _IOFBF, sizeof(buffer_));
        if (append) {
            if (std::fseek(file_, 0, SEEK_END) != 0) {
                Close();
                return;
            }
            CheckSize();
        }
    }
}

void Log::Close() {
    if (file_ != nullptr) {
        std::fclose(file_);
        file_ = nullptr;
    }
}

void Log::CheckSize() {
    const long size = std::ftell(file_);
    if (size < 0) {
        Close();
        return;
    }
    rotationPending_ = size >= kRotationBytes;
}

void Log::Rotate() {
    Close();
    rotationPending_ = false;
    char previousPath[sizeof(path_) + 2];
    std::snprintf(previousPath, sizeof(previousPath), "%s.1", path_);
    sceIoRemove(previousPath);
    // Keep the current file in place if rotation fails, and stop appending to it.
    if (sceIoRename(path_, previousPath) >= 0) {
        Open();
    }
}

void Log::Write(const char *format, ...) {
    // Rotate before the next event so each flushed event stays together in one file.
    if (rotationPending_) {
        Rotate();
    }
    if (file_ != nullptr) {
        std::va_list args;
        va_start(args, format);
        std::vfprintf(file_, format, args);
        va_end(args);
    }
}

void Log::Flush() {
    if (file_ != nullptr) {
        const int result = std::fflush(file_);
        if (mode_ == Mode::AppendRotating) {
            if (result == 0) {
                CheckSize();
            } else {
                Close();
            }
        }
    }
}

} // namespace platform
