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
//   3. FrameHooks::afterWorld with the scene target still bound (world-space extras; the game has none yet);
//   4. the feedback blur (M3 step 3.5): the history drawn over the world with fx_blur, then, if UpdateBlur was called,
//      the scene copied into the history (a blit: the last use of the scene target in the frame);
//   5. post_final from the scene texture to the display, with the display gamma (1.0 = identity);
//   6. FrameHooks::overlay on the display (the 2D layer: Blitz Text / DrawImage, fades, the debug overlay);
//   7. vglSwapBuffers.
// The 2D layer is on the display, after post_final, so display gamma does not touch it (D-137 Proposed, see
// docs/ARCHITECTURE.md "2D layer").
// Everything is preallocated by Init; a frame allocates nothing.
//
// Programs: world_ffp (one texture stage) and world_ffp_lm (two stages, the second on UV set 1) for models,
// world_skinned for a model with a bone palette in the snapshot (M4 step 4.2, D-140), and post_final. A surface that
// these cannot draw is skipped and counted (FrameStats::surfacesSkipped), see docs/ARCHITECTURE.md "Render states".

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
    unsigned canvasTextsDrawn = 0; // floor signs whose glyph quads were drawn (M3 step 3.6; one draw call each)
    unsigned glyphQuads = 0;       // glyph quads drawn over all faces of those signs
    unsigned itemsDropped = 0;     // snapshot overflow (scene::kMaxItems)
    unsigned skinnedDraws = 0;     // surfaces drawn with world_skinned (M4 step 4.2); each uploads one bone palette
    unsigned bonesUploaded = 0; // animator objects (matrices) uploaded for them: skinnedDraws x anim::kMaxSkinObjects
    unsigned swapMicros = 0;       // BENCH(D-155): time inside vglSwapBuffers (the wait for the GPU / the display queue)
    bool reconfiguring = false;    // this frame was a black frame of a profile switch: nothing was drawn
    bool blurDrawn = false;        // the history was drawn over the world (power > 0)
    bool historyCopied = false;    // UpdateBlur was seen: the frame was copied to the history
};

struct FrameHooks {
    void (*afterWorld)(void *user) = nullptr; // scene target bound, all cameras drawn, before the blur
    void (*overlay)(void *user) = nullptr;    // display bound, after post_final; 960 x 544: the 2D layer (draw2d.h)
    void *user = nullptr;
};

class SceneRenderer {
  public:
    SceneRenderer();
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer &) = delete;
    SceneRenderer &operator=(const SceneRenderer &) = delete;

    // Needs vitaGL initialised and shader_registry::Load done. `msaaSamples` is 1 (none), 2 or 4; `vsyncInterval` is
    // the number of display refreshes per frame (1 = 60 fps, 2 = 30 fps; 0 = unlocked, the benchmark's, D-155), set through eglSwapInterval of vitaGL. Logs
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

    // dreamfilter.bb CreateBlurImage: makes the history target (960 x 544, black). Once, from the thread that owns the
    // GL context, before the first frame that has a snapshot with blurCreated. False if it is incomplete.
    bool CreateBlurImage();
    // Display gamma (post_final: rgb ^ (1 / gamma), InverseGamma in engine/draw2d/layout.h). 1.0 is the identity; the
    // value is clamped to draw2d::kGammaMin..kGammaMax. Render thread only; takes effect with the next frame; not
    // saved.
    void SetDisplayGamma(float gamma);
    float DisplayGamma() const { return gamma_; }

    // Draws the frame and swaps. Must be called on the thread that owns the GL context.
    void DrawFrame(const scene::Snapshot &snapshot, const FrameHooks &hooks);
    // M6 step 6.1: a frame that is only the 2D layer (a menu, the loading screen): the display is cleared to black, `hooks.overlay`
    // draws, the frame is swapped. The scene target, the blur history and the world programs are not touched, so no MSAA
    // pass runs; it is the way the boot's loading screen has always been presented (loading_screen.cpp), now with the renderer
    // up. The next DrawFrame starts from a reset state cache. Must be called on the thread that owns the GL context.
    void DrawOverlayFrame(const FrameHooks &hooks);
    const FrameStats &Stats() const { return stats_; }

  private:
    bool StepReconfigure();
    struct Impl;
    Impl *impl_ = nullptr;
    FrameStats stats_;
    int samples_ = 1;
    float gamma_ = 1.0f;
    bool ready_ = false;
};

} // namespace render
