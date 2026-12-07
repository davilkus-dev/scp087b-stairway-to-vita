#pragma once

// The boot video's picture on the GPU (M6 step 6.6, D-154): decoded frames from platform::VideoPlayer (the hardware AVC decoder
// through sceAvPlayer) shown through the engine's own 2D programs. No new shader (D-101): the frames are GXM planar YUV textures
// (YVU420P2, BT.709 conversion done by the texture unit, vitaGL's VGL_YVU420P_NV21 / CSC1 family), so `ui_2d` samples them like any
// RGB texture. ZERO COPY: a texture's descriptor is pointed at the decoder's own frame memory (the way of the vitaGL video sample,
// third_party/vitaGL/samples/video_playback/main.c), through vitaGL's public vglSetupTexture; the texture's data pointer is then
// cleared so that vitaGL never frees memory it does not own. A ring of kTextures descriptors, one per frame the player may still
// hold.
//
// Render thread (the one that owns vitaGL) only. vitaGL calls live in video_surface.cpp (layering rule 8).

#include "platform/log.h"

#include <cstdint>
#include <vitaGL.h>

namespace render {

class VideoSurface {
  public:
    static constexpr unsigned kTextures = 5; // = the player's numOutputVideoFrameBuffers

    VideoSurface() = default;
    ~VideoSurface() { Shutdown(); }
    VideoSurface(const VideoSurface &) = delete;
    VideoSurface &operator=(const VideoSurface &) = delete;

    bool Init(platform::Log &log);
    // Waits for the GPU (glFinish) and deletes the textures: call before the player is closed. Safe to call twice.
    void Shutdown();
    bool Ready() const { return ready_; }

    // Points the next texture of the ring at `nv12` (two planes, width x height, as platform::VideoFrame) and makes it the one
    // Draw shows. The memory must stay valid until the player has decoded kTextures - 1 newer frames.
    bool SetFrame(const std::uint8_t *planes, std::uint32_t width, std::uint32_t height);
    bool HasFrame() const { return frames_ != 0; }
    std::uint32_t Width() const { return width_; }
    std::uint32_t Height() const { return height_; }

    // Draws the newest frame centred on the 960 x 544 display at its own size, over whatever the caller cleared.
    void Draw() const;

  private:
    GLuint ids_[kTextures] = {};
    unsigned current_ = 0;
    std::uint32_t frames_ = 0;
    std::uint32_t width_ = 0, height_ = 0;
    bool ready_ = false;
};

} // namespace render
