#pragma once

// Free memory of the three user-visible regions, from the kernel (sceKernelGetFreeMemorySize).
// vitaGL's own pools are queried in engine/render (vglMemFree), so a log line can show both.
// Added in M3 step 3.2 for the loading memory log (plan section 11).

#include <cstdint>

namespace platform {

struct FreeMemory {
    bool valid = false;
    std::uint32_t user = 0;    // USER_RW: the process heap and vitaGL's RAM pool
    std::uint32_t cdram = 0;   // USER_CDRAM_RW: video memory (textures, buffers, render targets)
    std::uint32_t phycont = 0; // physically contiguous RAM
};

FreeMemory QueryFreeMemory();

} // namespace platform
