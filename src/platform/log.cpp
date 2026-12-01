#include "log.h"

#include <psp2/io/stat.h>

#include <cstdarg>

namespace platform {

Log::Log(const char *name) {
    constexpr char kDataDirectory[] = "ux0:data/DAVG00087";
    sceIoMkdir(kDataDirectory, 0777);
    char path[64];
    std::snprintf(path, sizeof(path), "%s/%s", kDataDirectory, name);
    file_ = std::fopen(path, "w");
    if (file_ != nullptr) {
        std::setvbuf(file_, buffer_, _IOFBF, sizeof(buffer_));
    }
}

Log::~Log() {
    if (file_ != nullptr) {
        std::fclose(file_);
    }
}

void Log::Write(const char *format, ...) {
    if (file_ != nullptr) {
        std::va_list args;
        va_start(args, format);
        std::vfprintf(file_, format, args);
        va_end(args);
    }
}

void Log::Flush() {
    if (file_ != nullptr) {
        std::fflush(file_);
    }
}

} // namespace platform
