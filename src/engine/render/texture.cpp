#include "texture.h"

#include "engine/render/gpu_sizes.h"
#include "engine/render/spill_check.h"
#include "platform/gpu_transfer.h"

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

    // DEVIATION(D-175): the levels under 4 pixels a side are not uploaded (see UploadedMipCount); they are only sampled when the whole texture covers a
    // few pixels, and the sampler holds the 4x4 level for those.
    const unsigned mipCount = UploadedMipCount(info.width, info.height, info.mipCount);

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
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipCount > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, info.ClampU() ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, info.ClampV() ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    }

    const GLenum internalFormat = InternalFormat(info.format);
    for (unsigned level = 0; level < mipCount; ++level) {
        const assets::TextureLevel &l = info.levels[level];
        glCompressedTexImage2D(GL_TEXTURE_2D, static_cast<GLint>(level), internalFormat, l.width, l.height, 0,
                               static_cast<GLsizei>(l.size), data + l.offset);
        // Post-port bug A2 (D-175): vitaGL writes a power-of-two DXT level with an asynchronous GPU transfer it never waits for, and the next level
        // may move the texture's block (vgl_realloc, gpu_utils.c:710) while that transfer still runs: level 0 then ends up half written in the new
        // block and the rest lands in memory that is free or already someone else's. Wait here, level by level.
        platform::WaitForGpuTransfers();
    }

    spill_check::CheckBoundTexture("texture upload"); // M7 step 7.3 (D-157): the data must be in CDRAM (plan 11)
    out.id = id;
    out.width = info.width;
    out.height = info.height;
    out.mipCount = static_cast<std::uint8_t>(mipCount);
    out.flags = info.flags;
    out.format = info.format;
    out.diskBytes = static_cast<std::uint32_t>(size);
    out.gpuBytes = DxtTextureGpuBytes(info.width, info.height, assets::BlockBytes(info.format), mipCount);
    return true;
}

LodBiasStatus EnableTextureLodBias(Texture &texture) {
    if (!texture.Valid() || texture.Is2dImage() || texture.mipCount < 2) {
        return LodBiasStatus::NotApplicable;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture.id);
    // vitaGL: tex->lod_bias = steps + 31 (GL_MAX_TEXTURE_LOD_BIAS), written into the descriptor now and at every later upload / filter change.
    // glTexParameteri takes the integer as it is; glTexParameterf would only cast its float to an integer.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, kReleaseLodBiasSteps);
    texture.lodBiased = true;
    return LodBiasStatus::Applied;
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
