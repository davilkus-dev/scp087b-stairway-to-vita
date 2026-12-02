#include "font.h"

#include "engine/render/gpu_sizes.h"

namespace render {

bool CreateFont(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, Font &out, const char *&error) {
    DestroyFont(out);
    error = nullptr;
    assets::FontView view;
    const assets::ParseStatus status = assets::ParseFont(entry, data, size, view);
    if (status != assets::ParseStatus::Ok) {
        error = assets::ParseStatusText(status);
        return false;
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    if (id == 0) {
        error = "glGenTextures failed";
        return false;
    }
    glActiveTexture(GL_TEXTURE0); // uploads and glGenerateMipmap act on the texture bound to the active unit
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, view.mipCount > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, view.atlasWidth, view.atlasHeight, 0, GL_ALPHA, GL_UNSIGNED_BYTE,
                 data + view.atlasOffset);
    if (view.mipCount > 1) {
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    Font font;
    font.texture = id;
    font.table.assign(data, data + view.atlasOffset);
    font.view = view;
    font.view.data = font.table.data(); // the glyph table now lives in our copy
    font.view.size = font.table.size();
    font.diskBytes = static_cast<std::uint32_t>(size);
    font.gpuBytes = A8TextureGpuBytes(view.atlasWidth, view.atlasHeight, view.mipCount);
    font.cpuBytes = static_cast<std::uint32_t>(font.table.size());
    out = static_cast<Font &&>(font);
    return true;
}

void DestroyFont(Font &font) {
    if (font.texture != 0) {
        glDeleteTextures(1, &font.texture);
    }
    font = Font{};
}

void BindFont(const Font &font) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, font.texture);
}

} // namespace render
