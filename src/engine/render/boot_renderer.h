#pragma once

#include "platform/log.h"

#include <cstddef>

namespace boot_renderer {

// Returns a diagnostic if the packaged program cannot be used.
// M6 step 6.6: with a log, writes how long vglInit took and the size of each of vitaGL's memory pools (the first frame's 2.8 s of the first test
// is the thing to explain: vitaGL maps every pool for the GPU at init).
const char *Init(platform::Log *log = nullptr);
void PresentTriangle(float offsetX);
void PresentFailure();
// A loading frame: the background brightens from dark blue with `fraction` (0..1). It only clears and swaps
// (no vertex state), so it is safe between resource uploads; the swap lets vitaGL free its temporary upload
// memory (M3 step 3.2).
void PresentProgress(float fraction);
// M6 step 6.6 (D-154): Init leaves vitaGL's physically contiguous pool empty so that the system's video player can use that memory
// for the intro video's frames. This gives vitaGL its pool (`bytes`, rounded down to a whole MiB by the caller; vitaGL rounds it up)
// once the player is closed. Main thread. Not needed (and harmless to skip) if no video was played; the boot calls it either way.
void ProvidePhycontMemory(std::size_t bytes);
// A dark frame with the system dialog drawn over it (vglSwapBuffers(GL_TRUE)): the caller presents these while
// platform::MessageDialogRunning() (M6 step 6.2, the damaged-save notice). Main thread.
void PresentDialogFrame();

} // namespace boot_renderer
