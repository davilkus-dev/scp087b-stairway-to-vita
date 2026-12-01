#pragma once

#include <psp2/io/stat.h>
#include <vitaGL.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace graphics_probe {

constexpr int kWidth = 960;
constexpr int kHeight = 544;
constexpr char kDirectory[] = "ux0:data/DAVG00087-shaders";
constexpr char kPendingDirectory[] = "ux0:data/DAVG00087-shaders/bake-pending";
constexpr char kBinaryPath[] = "ux0:data/DAVG00087-shaders/probe.bin";
constexpr char kTextureBinaryPath[] = "ux0:data/DAVG00087-shaders/texture.bin";
constexpr std::uint32_t kFormat = 0x31504256; // VBP1
constexpr std::size_t kMaxBinarySize = 1024 * 1024;

// vitaGL's binary loader trusts the lengths inside the program. Check the baker's
// file envelope and checksum before calling it, including after an interrupted write.
struct BinaryHeader {
    std::uint32_t format;
    std::uint32_t size;
    std::uint32_t checksum;
};
static_assert(sizeof(BinaryHeader) == 12);

inline std::uint32_t Checksum(const unsigned char *bytes, std::size_t size) {
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0; i < size; ++i) {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    return hash;
}

inline void InitGraphics() {
    vglInitExtended(0, kWidth, kHeight, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    glViewport(0, 0, kWidth, kHeight);
}

inline void WriteLog(const char *path, const char *message, const char *mode = "w") {
    std::FILE *log = std::fopen(path, mode);
    if (log != nullptr) {
        std::fprintf(log, "%s\n", message);
        std::fclose(log);
    }
}

[[noreturn]] inline void ShowStatus(bool success) {
    glClearColor(success ? 0.0f : 0.65f, success ? 0.55f : 0.0f, 0.0f, 1.0f);
    for (;;) {
        glClear(GL_COLOR_BUFFER_BIT);
        vglSwapBuffers(GL_FALSE);
    }
}

} // namespace graphics_probe
