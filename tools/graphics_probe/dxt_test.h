#pragma once

#include <vitaGL.h>

#include <array>

namespace graphics_probe {

// Top row DXT1, bottom row DXT5. Left column POT, right column NPOT.
using DxtTextures = std::array<GLuint, 4>;

DxtTextures UploadDxtTextures(const char *logPath);
void DrawDxtTextures(const DxtTextures &textures);

} // namespace graphics_probe
