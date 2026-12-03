#pragma once

// The Blitz3D frame (M3 step 3.3): draws a scene::Snapshot with the baked world programs only, in the order and with
// the states of World::render / gxScene (reference/blitz3d/blitz3d/world.cpp:599-677, gxruntime/gxscene.cpp). Runs on
// the render thread (core 0); the simulation thread never calls into it (D-116). vitaGL calls live here, in
// mesh.cpp, texture.cpp, shader_registry.cpp, boot_renderer.cpp and painter.cpp only (layering rule 8).
//
// Frame (plan 7.1, D-101):
//   1. the scene target: an RGBA8 960 x 544 texture rendered through a framebuffer object with MSAA (sample count is
//      the Init parameter, not tied to a clock profile, D-108 stays Open);
//   2. per camera, highest EntityOrder first: clear, then the models in Blitz order (see DrawCamera);
//   3. FrameHooks::afterWorld with the scene target still bound (M3 step 3.5 draws the history blur there);
//   4. post_final (gamma 1.0) from the scene texture to the display;
//   5. FrameHooks::overlay on the display (2D: texts, fades, the debug overlay);
//   6. vglSwapBuffers.
// Everything is preallocated by Init; a frame allocates nothing.
//
// Programs: world_ffp (one texture stage) and world_ffp_lm (two stages, the second on UV set 1) for models, and
// post_final. A surface that these cannot draw is skipped and counted (FrameStats::surfacesSkipped), see
// docs/ARCHITECTURE.md "Render states".

#include "engine/scene/snapshot.h"
#include "platform/log.h"

#include <cstdint>

namespace render {

struct FrameStats {
    unsigned drawCalls = 0; // glDrawElements / glDrawArrays of models and sprites (post_final and overlay excluded)
    unsigned triangles = 0;
    unsigned itemsDrawn = 0;      // models and sprites that passed the culling
    unsigned itemsCulled = 0;     // culledFrustum + culledFog
    unsigned culledFrustum = 0;   // outside the render frustum, the camera range included (view_cull.h rule 1)
    unsigned culledFog = 0;       // inside the range but deeper than fog end + 0.5 (rule 2)
    unsigned surfacesSkipped = 0; // a surface that the baked programs cannot draw
    unsigned transparentQueued = 0;
    unsigned itemsDropped = 0;  // snapshot overflow (scene::kMaxItems)
    bool reconfiguring = false; // this frame was a black frame of a profile switch: nothing was drawn
};

struct FrameHooks {
    void (*afterWorld)(void *user) = nullptr; // scene target bound, all cameras drawn
    void (*overlay)(void *user) = nullptr;    // display bound, after post_final; 960 x 544
    void *user = nullptr;
};

class SceneRenderer {
  public:
    SceneRenderer();
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer &) = delete;
    SceneRenderer &operator=(const SceneRenderer &) = delete;

    // Needs vitaGL initialised and shader_registry::Load done. `msaaSamples` is 1 (none), 2 or 4; `vsyncInterval` is
    // the number of display refreshes per frame (1 = 60 fps, 2 = 30 fps), set through eglSwapInterval of vitaGL. Logs
    // one line with the result. False if the target could not be made or a program is missing.
    bool Init(int msaaSamples, int vsyncInterval, platform::Log &log);
    bool Ready() const { return ready_; }
    int Samples() const { return samples_; }
    int VsyncInterval() const;

    // D-108 profile switch without a restart (D-136): the next DrawFrame calls free the scene target and log memory,
    // present a few black frames while vitaGL releases it, then create the target with the new sample count and apply
    // the swap interval. Render thread only. Reconfiguring() is true until it is done.
    void RequestReconfigure(int msaaSamples, int vsyncInterval);
    bool Reconfiguring() const;

    // Draws the frame and swaps. Must be called on the thread that owns the GL context.
    void DrawFrame(const scene::Snapshot &snapshot, const FrameHooks &hooks);
    const FrameStats &Stats() const { return stats_; }

  private:
    bool StepReconfigure();
    struct Impl;
    Impl *impl_ = nullptr;
    FrameStats stats_;
    int samples_ = 1;
    bool ready_ = false;
};

} // namespace render
