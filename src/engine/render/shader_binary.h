#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace shader_binary {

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

enum class ReadResult { Loaded, Missing, Invalid };

inline ReadResult Read(const char *path, std::vector<unsigned char> &bytes) {
    std::FILE *file = std::fopen(path, "rb");
    if (file == nullptr) {
        return ReadResult::Missing;
    }

    BinaryHeader header{};
    if (std::fread(&header, sizeof(header), 1, file) != 1 || header.format != kFormat ||
        header.size == 0 || header.size > kMaxBinarySize) {
        std::fclose(file);
        return ReadResult::Invalid;
    }

    bytes.resize(header.size);
    const bool complete = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() &&
                          std::fgetc(file) == EOF && !std::ferror(file);
    std::fclose(file);
    if (!complete || Checksum(bytes.data(), bytes.size()) != header.checksum) {
        return ReadResult::Invalid;
    }
    return ReadResult::Loaded;
}

} // namespace shader_binary
