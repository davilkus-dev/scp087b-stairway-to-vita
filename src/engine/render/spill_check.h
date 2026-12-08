#pragma once

// M7 step 7.3 (D-157, plan 11 and 23): the CDRAM spill check. The rule: every texture, render target and vertex / index buffer lives in
// vitaGL's CDRAM pool. vitaGL falls back SILENTLY when that pool cannot serve an allocation (gpu_alloc_mapped_aligned_for_gpu: VRAM ->
// RAM pool -> phycont -> dialog -> newlib heap, third_party/vitaGL/source/utils/gpu_utils.c), so the port checks for it itself:
//  - every texture the loader and the render targets make: the kernel's block type of its data (vglGetTexDataPointer, then
//    sceKernelGetMemBlockInfoByAddr) must be CDRAM;
//  - every load: the vitaGL RAM / phycont pools must not have grown, the CDRAM pool must have lost at least what the load made (this
//    covers the vertex and index buffers, which have no pointer query);
//  - every sample of the memory monitor: no pool below its safety margin (memory_monitor.h).
// A failed check is ALWAYS logged as `SPILL:`. In a debug build (CMAKE_BUILD_TYPE Debug, `./build.sh --debug`; NDEBUG is not defined) it is
// also FATAL: the log is flushed and the app exits at once. In RelWithDebInfo and Release (NDEBUG defined, the default `./build.sh`) it is a
// log line only. No fallback is added (D-015): the check observes.

#include "engine/render/gpu_memory.h"
#include "platform/log.h"

#include <cstddef>
#include <cstdint>

namespace render::spill_check {

// Render thread, after vitaGL is up.
void Init(platform::Log &log);

// True in a debug build: a failed check ends the app.
bool Fatal();

// The texture bound to GL_TEXTURE_2D has just been uploaded or created: its data must be in CDRAM. `what` names it in the log.
void CheckBoundTexture(const char *what);

// A load (or any block of GPU object creation) ran between the two snapshots and should have put `expectedGpuBytes` in CDRAM.
void CheckLoad(const char *what, std::uint64_t expectedGpuBytes, const MemorySnapshot &before, const MemorySnapshot &after);

// A pool or the kernel's free user memory is below its safety margin (called by the memory monitor with every sample; each pool is
// reported once, the first time).
void PoolBelowMargin(const char *pool, std::size_t freeBytes, std::size_t marginBytes);

// How many checks failed so far.
unsigned Count();

} // namespace render::spill_check
