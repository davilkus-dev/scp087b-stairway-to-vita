#pragma once

// Free-memory snapshots for the loading log (plan section 11, ~60 MiB budget): vitaGL's own pools
// (vglMemFree) next to the kernel's view (platform::QueryFreeMemory). vitaGL calls stay in
// gpu_memory.cpp (layering rule 8).

#include "platform/log.h"
#include "platform/memory_info.h"

#include <cstddef>
#include <cstdint>

namespace render {

struct MemorySnapshot {
    std::size_t vglVram = 0;     // VGL_MEM_VRAM: CDRAM pool (textures, buffers, render targets)
    std::size_t vglRam = 0;      // VGL_MEM_RAM: vitaGL's USER_RW pool
    std::size_t vglPhycont = 0;  // VGL_MEM_PHYCONT
    std::size_t vglBudget = 0;   // VGL_MEM_BUDGET (CDLG RAM)
    platform::FreeMemory kernel; // sceKernelGetFreeMemorySize
};

MemorySnapshot TakeMemorySnapshot();

// One line: "MEM <label>: vgl vram=.. ram=.. phycont=.. cdlg=.. kernel user=.. cdram=.. phycont=.. (KiB free)".
void LogMemory(platform::Log &log, const char *label, const MemorySnapshot &snapshot);

// Bytes the pools lost between two snapshots (VRAM + RAM + PHYCONT of vitaGL), clamped at 0.
std::uint64_t VitaGlBytesUsed(const MemorySnapshot &before, const MemorySnapshot &after);

} // namespace render
