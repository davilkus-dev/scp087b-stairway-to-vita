#include "texture_entry.h"

#include "engine/assets/bytes.h"

namespace assets {

// Rules and their order are mirrored by tests/loader_port.py: keep the two in step.
ParseStatus ParseTexture(const Entry &entry, const std::uint8_t *data, std::size_t size, TextureInfo &out) {
    out = TextureInfo{};
    if (size < kTextureHeaderBytes) {
        return ParseStatus::TooShort;
    }
    const std::uint8_t format = data[0];
    const std::uint8_t mipCount = data[1];
    const std::uint16_t flags = ReadU16(data + 2);
    if (format > static_cast<std::uint8_t>(TextureFormat::Dxt5)) {
        return ParseStatus::BadFormat;
    }
    for (unsigned i = 8; i < kTextureHeaderBytes; ++i) {
        if (data[i] != 0) {
            return ParseStatus::BadReserved;
        }
    }
    constexpr std::uint16_t kKnownFlags =
        kTexFlagColor | kTexFlagAlpha | kTexFlagMask | kTexFlagMips | kTexFlagClampU | kTexFlagClampV | kTexFlagImage2d;
    if ((flags & ~kKnownFlags) != 0) {
        return ParseStatus::BadFlags;
    }
    const bool image2d = (flags & kTexFlagImage2d) != 0;
    if (image2d && (flags & kTexFlagMips) != 0) {
        return ParseStatus::BadFlags;
    }

    const std::uint32_t width = entry.meta0;
    const std::uint32_t height = entry.meta1;
    if (width == 0 || height == 0 || width > kMaxTextureSize || height > kMaxTextureSize) {
        return ParseStatus::BadDimensions;
    }
    if (mipCount == 0 || mipCount > MipChainLength(width, height) || (image2d && mipCount != 1)) {
        return ParseStatus::BadMipCount;
    }
    // vitaGL lays a mip chain out as if both sides were rounded up to a power of two, so a chain is
    // only stored for sizes that already are one. 2D images (one level) may be any size (S-2).
    if (mipCount > 1 && (!IsPowerOfTwo(width) || !IsPowerOfTwo(height))) {
        return ParseStatus::BadDimensions;
    }

    out.format = static_cast<TextureFormat>(format);
    out.mipCount = mipCount;
    out.flags = flags;
    out.width = static_cast<std::uint16_t>(width);
    out.height = static_cast<std::uint16_t>(height);
    out.sourceWidth = ReadU16(data + 4);
    out.sourceHeight = ReadU16(data + 6);

    std::uint64_t offset = kTextureHeaderBytes;
    std::uint32_t levelWidth = width;
    std::uint32_t levelHeight = height;
    for (unsigned level = 0; level < mipCount; ++level) {
        const std::uint32_t levelSize = LevelBytes(out.format, levelWidth, levelHeight);
        out.levels[level] =
            TextureLevel{static_cast<std::uint16_t>(levelWidth), static_cast<std::uint16_t>(levelHeight),
                         static_cast<std::uint32_t>(offset), levelSize};
        offset += levelSize;
        levelWidth = levelWidth > 1 ? levelWidth / 2 : 1;
        levelHeight = levelHeight > 1 ? levelHeight / 2 : 1;
    }
    if (offset != size) {
        return ParseStatus::BadSize;
    }
    return ParseStatus::Ok;
}

} // namespace assets
