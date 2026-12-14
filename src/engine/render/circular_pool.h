#pragma once

// D-176 (TODO post-port D2, D-157 item 5): what vitaGL's "circular pool" is, and how much of it a frame really uses.
//
// vitaGL (the pinned commit a226645, `source/vgl.c`, `gxm.c`) keeps ONE pool for everything it needs only until the GPU has read it: the
// vertex and index data of client-array draws, the copies of uniform arrays, the staging copies of texture uploads (`gpu_alloc_mapped_temp`).
// Its size is `circular_data_pool_size` (default 32 MiB, `vglSetCircularPoolSize`), allocated at `vglInit` in the RAM pool; it is cut in
// `gxm_display_buffer_count` EQUAL parts (3 with triple buffering), one per frame in flight: frame N draws into part `N % count`, whose
// fill pointer is reset when the frame is swapped, and is not touched again before frame N + count. A part that is full does NOT wrap or
// corrupt anything: the allocation falls back to an ordinary mapped block that vitaGL frees a few frames later (`vgl_reserve_data_pool`),
// which costs an allocation per draw and a spill into the RAM pool, not a stall of the frame.
//
// This module reads the pool's fill pointer on the render thread, right before every `vglSwapBuffers` (the frame's total use; the pointer
// keeps counting past the end of a full part, so an overrun shows as a use above the part's size), keeps the peak of the session per
// phase of the app, and writes it to boot.log: one `MEM: vitaGL circular pool` line a minute and a final one. It uses vitaGL's own
// exported variables (declared in this module's .cpp; layering rule 8: vitaGL stays in the renderer); a vitaGL pin update that renames
// them stops the link. Nothing here changes the pool or the frame.
//
// Threads: FrameEnd, Service, Summary: the render thread. SetPhase: any thread (the app flow's state changes).

#include "platform/log.h"

namespace render::circular_pool {

// Render thread, right after vitaGL is initialised: logs the pool's geometry. Frames counted before it are kept.
void Init(platform::Log &log);

// Render thread: immediately BEFORE every vglSwapBuffers.
void FrameEnd();

// Any thread: the name of what the app is doing (a string with static storage: the app state's name). The frames after it are counted
// under that name.
void SetPhase(const char *name);

// Render thread, once per frame: writes the minute line when a minute has passed.
void Service();

// Render thread: the final line (the maximum of the session, per phase, and the verdict inputs). `why` says when it was written.
void Summary(const char *why);

} // namespace render::circular_pool
