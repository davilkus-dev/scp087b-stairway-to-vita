#include "texture.h"

#include "engine/render/gpu_sizes.h"
#include "engine/render/spill_check.h"
#include "platform/gxm_texture.h"

namespace render {
namespace {

GLenum InternalFormat(assets::TextureFormat format) {
    switch (format) {
    case assets::TextureFormat::Dxt1:
        return GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
    case assets::TextureFormat::Dxt1Alpha:
        return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
    case assets::TextureFormat::Dxt5:
        return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    }
    return GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
}

} // namespace

bool CreateTexture(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, Texture &out,
                   const char *&error) {
    out = Texture{};
    error = nullptr;
    assets::TextureInfo info;
    const assets::ParseStatus status = assets::ParseTexture(entry, data, size, info);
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

    // Sampler first (vitaGL's use_mips follows the minification filter at upload time).
    if (info.Is2dImage()) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, info.mipCount > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, info.ClampU() ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, info.ClampV() ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    }

    const GLenum internalFormat = InternalFormat(info.format);
    for (unsigned level = 0; level < info.mipCount; ++level) {
        const assets::TextureLevel &l = info.levels[level];
        glCompressedTexImage2D(GL_TEXTURE_2D, static_cast<GLint>(level), internalFormat, l.width, l.height, 0,
                               static_cast<GLsizei>(l.size), data + l.offset);
    }

    spill_check::CheckBoundTexture("texture upload"); // M7 step 7.3 (D-157): the data must be in CDRAM (plan 11)
    out.id = id;
    out.width = info.width;
    out.height = info.height;
    out.mipCount = info.mipCount;
    out.flags = info.flags;
    out.format = info.format;
    out.diskBytes = static_cast<std::uint32_t>(size);
    out.gpuBytes = DxtTextureGpuBytes(info.width, info.height, assets::BlockBytes(info.format), info.mipCount);
    return true;
}

AnisotropyStatus EnableTextureAnisotropy(Texture &texture, AnisotropyReport &report) {
    report = AnisotropyReport{};
    if (!texture.Valid() || texture.Is2dImage() || texture.mipCount < 2) {
        return AnisotropyStatus::NotApplicable;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture.id);
    // vitaGL's own GXM texture of the bound texture: the one its draws use (the same struct is handed to sceGxmSetFragmentTexture)
    switch (platform::EnableTextureAnisotropy(vglGetGxmTexture(GL_TEXTURE_2D), report)) {
    case platform::AnisotropyResult::Enabled:
        texture.anisotropic = true;
        return AnisotropyStatus::Enabled;
    case platform::AnisotropyResult::EnabledUnvalidated:
        texture.anisotropic = true;
        return AnisotropyStatus::EnabledUnvalidated;
    case platform::AnisotropyResult::Rejected:
        return AnisotropyStatus::Rejected;
    case platform::AnisotropyResult::NotApplicable:
        break;
    }
    return AnisotropyStatus::NotApplicable;
}

void DescribeTextureAnisotropy(const Texture &texture, char *out, unsigned capacity) {
    if (out != nullptr && capacity != 0) {
        out[0] = '\0';
    }
    if (!texture.Valid()) {
        return;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture.id);
    platform::DescribeAnisotropyValidation(vglGetGxmTexture(GL_TEXTURE_2D), out, capacity);
}

void DestroyTexture(Texture &texture) {
    if (texture.id != 0) {
        glDeleteTextures(1, &texture.id);
    }
    texture = Texture{};
}

void BindTexture(const Texture &texture) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture.id);
}

} // namespace render
