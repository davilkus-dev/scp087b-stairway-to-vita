#pragma once

namespace boot_renderer {

// Returns a diagnostic if the packaged program cannot be used.
const char *Init();
void PresentTriangle(float offsetX);
void PresentFailure();
// A loading frame: the background brightens from dark blue with `fraction` (0..1). It only clears and swaps
// (no vertex state), so it is safe between resource uploads; the swap lets vitaGL free its temporary upload
// memory (M3 step 3.2).
void PresentProgress(float fraction);
// A dark frame with the system dialog drawn over it (vglSwapBuffers(GL_TRUE)): the caller presents these while
// platform::MessageDialogRunning() (M6 step 6.2, the damaged-save notice). Main thread.
void PresentDialogFrame();

} // namespace boot_renderer
