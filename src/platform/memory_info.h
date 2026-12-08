#pragma once

// Free memory of the three user-visible regions, from the kernel (sceKernelGetFreeMemorySize).
// vitaGL's own pools are queried in engine/render (vglMemFree), so a log line can show both.
// Added in M3 step 3.2 for the loading memory log (plan section 11).
// M7 step 7.3 (D-157): the C heap's use (newlib mallinfo) and the kind of memory an address lives in (the spill check).

#include <cstdint>

namespace platform {

struct FreeMemory {
    bool valid = false;
    std::uint32_t user = 0;    // USER_RW: the process heap and vitaGL's RAM pool
    std::uint32_t cdram = 0;   // USER_CDRAM_RW: video memory (textures, buffers, render targets)
    std::uint32_t phycont = 0; // physically contiguous RAM
};

FreeMemory QueryFreeMemory();

// The C heap (newlib malloc: the loader's staging ring, the audio banks, game state). Bytes handed out and bytes the heap owns.
struct HeapUse {
    std::uint32_t inUse = 0; // mallinfo().uordblks
    std::uint32_t arena = 0; // mallinfo().arena (+ hblkhd): everything the heap took from the system
};

HeapUse QueryHeapUse();

// The kind of memory block an address is in, by the kernel's block type (sceKernelGetMemBlockInfoByAddr).
enum class MemoryKind { Unknown, Cdram, PhysicallyContiguous, UserRam };

MemoryKind KindOfAddress(const void *address);
const char *MemoryKindName(MemoryKind kind);

} // namespace platform
