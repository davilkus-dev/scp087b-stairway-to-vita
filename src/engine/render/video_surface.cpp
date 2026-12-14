#include "engine/render/video_surface.h"

#include "engine/render/painter.h"
#include "engine/render/texture.h"
#include "engine/render/texture_audit.h"

#include <cstdio>

namespace render {

bool VideoSurface::Init(platform::Log &log) {
    Shutdown();
    glGenTextures(kTextures, ids_);
    for (unsigned i = 0; i < kTextures; ++i) {
        if (ids_[i] == 0) {
            log.Write("VIDEO: FAIL glGenTextures gave no texture\n");
            log.Flush();
            Shutdown();
            return false;
        }
        glBindTexture(GL_TEXTURE_2D, ids_[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        // A valid 8 x 8 texture to start from: vglSetupTexture then replaces its descriptor and frees this data.
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    ready_ = true;
    frames_ = 0;
    current_ = 0;
    return true;
}

void VideoSurface::Shutdown() {
    if (!ready_ && ids_[0] == 0) {
        return;
    }
    glFinish(); // no GPU job may still read a decoder frame when the player is closed after this
    glDeleteTextures(kTextures, ids_);
    for (GLuint &id : ids_) {
        id = 0;
    }
    ready_ = false;
    frames_ = 0;
}

bool VideoSurface::SetFrame(const std::uint8_t *planes, std::uint32_t width, std::uint32_t height) {
    if (!ready_ || planes == nullptr || width == 0 || height == 0) {
        return false;
    }
    // Post-port bug A2 (D-175): the decoder's frame buffers, for the audit's range log (the first few distinct addresses; the decoder's memory is
    // not vitaGL's, so an overlap with a texture could only be an address-space mistake).
    {
        static const std::uint8_t *seen[8] = {};
        for (unsigned i = 0; i < 8; ++i) {
            if (seen[i] == planes) {
                break;
            }
            if (seen[i] == nullptr) {
                seen[i] = planes;
                char name[32];
                std::snprintf(name, sizeof name, "video frame buffer %u", i);
                texture_audit::NoteRange(name, planes, static_cast<std::size_t>(width) * height * 3 / 2);
                break;
            }
        }
    }
    const unsigned next = (current_ + 1) % kTextures;
    glBindTexture(GL_TEXTURE_2D, ids_[next]);
    vglSetupTexture(GL_TEXTURE_2D, const_cast<std::uint8_t *>(planes), SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1,
                    SCE_GXM_TEXTURE_LINEAR, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 1);
    // The decoder owns this memory: vitaGL must never free it (glDeleteTextures, a later vglSetupTexture).
    vglOverloadTexDataPointer(GL_TEXTURE_2D, nullptr);
    current_ = next;
    width_ = width;
    height_ = height;
    ++frames_;
    return true;
}

void VideoSurface::Draw() const {
    if (!ready_ || frames_ == 0) {
        return;
    }
    Texture view;
    view.id = ids_[current_];
    view.width = static_cast<std::uint16_t>(width_);
    view.height = static_cast<std::uint16_t>(height_);
    const float x = static_cast<float>(painter::kScreenWidth - static_cast<int>(width_)) * 0.5f;
    const float y = static_cast<float>(painter::kScreenHeight - static_cast<int>(height_)) * 0.5f;
    painter::DrawImage(view, x, y, static_cast<float>(width_), static_cast<float>(height_));
}

} // namespace render
