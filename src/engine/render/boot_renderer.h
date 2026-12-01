#pragma once

namespace boot_renderer {

// Returns a diagnostic if the packaged program cannot be used.
const char *Init();
void PresentTriangle();
void PresentFailure();

} // namespace boot_renderer
