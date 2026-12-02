#pragma once

// Decoder of the `texture` pack entries (type 1; format: docs/ASSETS.md, "Textures and images", D-125).
// Plain C++17: it checks an entry's bytes and returns the layout of its mip levels; the GPU upload
// is render/texture.cpp's job (layering rule 8). The Python twin of these rules is
// tests/loader_port.py (no PC build, D-110).

#include "engine/assets/entry_status.h"
#include "engine/assets/pack.h"

#include <cstddef>
#include <cstdint>

namespace assets {

enum class TextureFormat : std::uint8_t {
    Dxt1 = 0,      // BC1, four-colour blocks only (GL_COMPRESSED_RGB_S3TC_DXT1_EXT)
    Dxt1Alpha = 1, // BC1 with 1-bit alpha (GL_COMPRESSED_RGBA_S3TC_DXT1_EXT)
    Dxt5 = 2,      // BC3
};

// Effective Blitz texture flags kept in the entry (texture.cpp:21-30), plus the marker of a 2D image.
constexpr std::uint16_t kTexFlagColor = 1;
constexpr std::uint16_t kTexFlagAlpha = 2;
constexpr std::uint16_t kTexFlagMask = 4;
constexpr std::uint16_t kTexFlagMips = 8;
constexpr std::uint16_t kTexFlagClampU = 16;
constexpr std::uint16_t kTexFlagClampV = 32;
constexpr std::uint16_t kTexFlagImage2d = 0x8000; // LoadImage: no mips, never stretched

constexpr unsigned kTextureHeaderBytes = 16;
constexpr unsigned kMaxTextureSize = 4096; // sceGxm's limit (GXM_TEX_MAX_SIZE)
constexpr unsigned kMaxMipLevels = 13;     // 4096 down to 1

struct TextureLevel {
    std::uint16_t width;
    std::uint16_t height;
    std::uint32_t offset; // from the start of the entry
    std::uint32_t size;
};

struct TextureInfo {
    TextureFormat format = TextureFormat::Dxt1;
    std::uint8_t mipCount = 0;
    std::uint16_t flags = 0;
    std::uint16_t width = 0;       // level 0 (the TOC's meta0)
    std::uint16_t height = 0;      // level 0 (the TOC's meta1)
    std::uint16_t sourceWidth = 0; // of the file before any resize (information only)
    std::uint16_t sourceHeight = 0;
    TextureLevel levels[kMaxMipLevels] = {};

    bool Is2dImage() const { return (flags & kTexFlagImage2d) != 0; }
    bool ClampU() const { return (flags & kTexFlagClampU) != 0; }
    bool ClampV() const { return (flags & kTexFlagClampV) != 0; }
    bool HasAlphaFlag() const { return (flags & kTexFlagAlpha) != 0; }
};

// Bytes of one 4x4 block: 8 for DXT1, 16 for DXT5.
constexpr std::uint32_t BlockBytes(TextureFormat format) {
    return format == TextureFormat::Dxt5 ? 16u : 8u;
}

// Bytes of one level: ceil(w/4) * ceil(h/4) blocks (a level under 4x4 is one block).
constexpr std::uint32_t LevelBytes(TextureFormat format, std::uint32_t width, std::uint32_t height) {
    return ((width + 3) / 4) * ((height + 3) / 4) * BlockBytes(format);
}

// Length of the chain width x height down to 1x1 (each side halves, minimum 1).
constexpr unsigned MipChainLength(std::uint32_t width, std::uint32_t height) {
    unsigned levels = 1;
    while (width > 1 || height > 1) {
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
        ++levels;
    }
    return levels;
}

constexpr bool IsPowerOfTwo(std::uint32_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

// `entry` is the TOC record (meta0 / meta1 = width / height of level 0), `data` its stored bytes.
ParseStatus ParseTexture(const Entry &entry, const std::uint8_t *data, std::size_t size, TextureInfo &out);

} // namespace assets
