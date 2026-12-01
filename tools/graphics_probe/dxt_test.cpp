#include "dxt_test.h"
#include "probe.h"

#include <vector>

namespace graphics_probe {
namespace {

GLuint UploadPattern(int width, int height, GLenum format, const char *logPath) {
    constexpr int kBlockSize = 4;
    constexpr std::uint16_t colors[2][2] = {{0xF800, 0x07E0}, {0x001F, 0xFFE0}};
    const bool hasAlpha = format == GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    const int bytesPerBlock = hasAlpha ? 16 : 8;
    const int columns = width / kBlockSize;
    const int rows = height / kBlockSize;
    std::vector<unsigned char> blocks(columns * rows * bytesPerBlock, 0);

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            auto *block = &blocks[(y * columns + x) * bytesPerBlock];
            if (hasAlpha) {
                // DXT5's first alpha endpoint is selected for all 16 texels.
                block[0] = x >= columns * 7 / 16 && x < columns * 9 / 16 ? 0 : 255;
                block += 8;
            }

            const bool border = x < 4 || y < 4 || x >= columns - 4 || y >= rows - 4;
            const std::uint16_t color = border ? 0xFFFF : colors[y >= rows / 2][x >= columns / 2];
            // RGB565 endpoint 0, opaque black endpoint 1, and all color indices set to 0.
            block[0] = static_cast<unsigned char>(color);
            block[1] = static_cast<unsigned char>(color >> 8);
        }
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0,
                           static_cast<GLsizei>(blocks.size()), blocks.data());

    // The shared vitaGL build disables GL argument validation. The displayed panel is the check.
    char status[128];
    std::snprintf(status, sizeof(status), "S-2: %s %dx%d upload submitted; verify panel visually.",
                  hasAlpha ? "DXT5" : "DXT1", width, height);
    WriteLog(logPath, status, "a");
    return texture;
}

} // namespace

DxtTextures UploadDxtTextures(const char *logPath) {
    constexpr auto kDxt1 = GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
    constexpr auto kDxt5 = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    glActiveTexture(GL_TEXTURE0);
    return {UploadPattern(1024, 512, kDxt1, logPath), UploadPattern(960, 540, kDxt1, logPath),
            UploadPattern(1024, 512, kDxt5, logPath), UploadPattern(960, 540, kDxt5, logPath)};
}

void DrawDxtTextures(const DxtTextures &textures) {
    constexpr int kMargin = 8;
    constexpr int kHalfWidth = kWidth / 2;
    constexpr int kHalfHeight = kHeight / 2;
    for (std::size_t i = 0; i < textures.size(); ++i) {
        const int x = i % 2 == 0 ? 0 : kHalfWidth;
        const int y = i < 2 ? kHalfHeight : 0;
        glViewport(x + kMargin, y + kMargin, kHalfWidth - 2 * kMargin, kHalfHeight - 2 * kMargin);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glViewport(0, 0, kWidth, kHeight);
}

} // namespace graphics_probe
