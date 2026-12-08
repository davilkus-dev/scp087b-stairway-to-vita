#pragma once

// M7 step 7.3 (D-157, plan 11 and 23): the memory log. One `MEM:` line per fixed point of a session, a line every 30 s of play with the
// low-water marks of the window, and a summary. Every line shows, per vitaGL pool (CDRAM "vram", RAM, phycont, dialog), the KiB used and
// the pool's total; the kernel's free KiB (user, cdram, phycont); and the C heap's use (newlib mallinfo). The memory is sampled once a
// second, and at every point, for the low-water marks (the lowest free of each pool, the highest heap use); each sample is also tested
// against the safety margins (spill_check.h). vitaGL's pools are read with vglMemFree / vglMemTotal on the RENDER thread (the thread that
// owns vitaGL): other threads only `Request` a point, which the render thread takes at the start of its next frame.

#include "platform/log.h"

namespace render::memory_monitor {

// Render thread, right after vitaGL is initialised.
void Init(platform::Log &log);

// Render thread: sample now and write one `MEM: <label> | ...` line.
void Point(const char *label);

// Any thread: the render thread writes the point at the start of its next frame (up to 8 pending; more are counted and dropped).
void Request(const char *label);

// Render thread, once per frame: the requested points, the one-second sample, the 30 s line while `playing`.
void Service(bool playing);

// Render thread: the lowest free memory and the highest heap use since the start. `why` says when it was written.
void Summary(const char *why);

} // namespace render::memory_monitor
