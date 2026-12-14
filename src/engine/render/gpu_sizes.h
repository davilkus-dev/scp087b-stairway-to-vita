#pragma once

// How many bytes vitaGL puts on the GPU for a resource, from its dimensions alone (no GL calls).
// Plain C++: the host test tests/loader_port.py repeats these rules and checks them against the
// real packs, and the loader logs these numbers next to the measured change of vglMemFree.
//
// Sources (third_party/vitaGL/source at the pinned commit, utils/gpu_utils.c and shared.h):
//  - compressed textures: gpu_get_compressed_mipchain_size: both sides are rounded UP to a power of two
//    (nearest_po2) before the chain is laid out, each level is ((w+3)/4) * ((h+3)/4) blocks of 8 bytes
//    (DXT1) or 16 bytes (DXT5), sides halve down to 1;
//  - A8 textures: linear layout, rows of VGL_ALIGN(w, 8) bytes; a generated chain adds the halved sizes.
// These are payload bytes: the allocator may round a block up (page granularity), so the measured
// number can be somewhat larger. It is an estimate until the owner's log shows both.

#include <cstdint>

namespace render {

constexpr std::uint32_t NearestPowerOfTwo(std::uint32_t value) {
    std::uint32_t result = 1;
    while (result < value) {
        result <<= 1;
    }
    return result;
}

// Bytes of one DXT level of the given (already rounded) size; `blockBytes` is 8 or 16.
constexpr std::uint32_t DxtLevelBytes(std::uint32_t width, std::uint32_t height, std::uint32_t blockBytes) {
    return ((width + 3) / 4) * ((height + 3) / 4) * blockBytes;
}

// Post-port bug A2 (D-175): how many of a texture's stored mip levels are uploaded. vitaGL writes a power-of-two DXT level with
// sceGxmTransferCopy(w / 4, h / 4, ...) (third_party/vitaGL/source/utils/gpu_utils.c:756-791), which for a level with a side under 4 pixels (2x2,
// 1x1, 2x4, 1x2: one 8-byte block) is a transfer of width or height 0: nothing is written and the level keeps whatever the memory held (measured
// on the Vita, owner's A/B 2026-12-14: those levels were wrong in every one of the 30 textures with a chain). The chain therefore stops at the
// last level whose smaller side is still 4 pixels; the sampler then holds the last level for anything smaller. Always at least level 0.
constexpr unsigned UploadedMipCount(std::uint32_t width, std::uint32_t height, unsigned storedLevels) {
    unsigned count = 1;
    for (unsigned level = 1; level < storedLevels; ++level) {
        const std::uint32_t w = width >> level;
        const std::uint32_t h = height >> level;
        if (w < 4 || h < 4) {
            break;
        }
        ++count;
    }
    return count;
}

// GPU bytes of a DXT texture with `levels` stored levels, whose level 0 is width x height.
constexpr std::uint32_t DxtTextureGpuBytes(std::uint32_t width, std::uint32_t height, std::uint32_t blockBytes,
                                           unsigned levels) {
    std::uint32_t w = NearestPowerOfTwo(width);
    std::uint32_t h = NearestPowerOfTwo(height);
    std::uint32_t total = 0;
    for (unsigned level = 0; level < levels; ++level) {
        total += DxtLevelBytes(w, h, blockBytes);
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    return total;
}

// GPU bytes of an A8 atlas of `levels` levels (1 = no chain), rows aligned to 8 bytes.
constexpr std::uint32_t A8TextureGpuBytes(std::uint32_t width, std::uint32_t height, unsigned levels) {
    std::uint32_t total = 0;
    for (unsigned level = 0; level < levels; ++level) {
        total += ((width + 7) / 8 * 8) * height;
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
    }
    return total;
}

} // namespace render
