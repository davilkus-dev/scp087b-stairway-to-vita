#include "engine/render/scene_renderer.h"

#include "core/bump_light.h"
#include "core/depth_layers.h"
#include "core/mat4.h"
#include "engine/draw2d/layout.h"
#include "engine/render/font.h"
#include "engine/render/gpu_memory.h"
#include "engine/render/mesh.h"
#include "engine/render/shader_registry.h"
#include "engine/render/spill_check.h"
#include "engine/render/texture.h"
#include "engine/scene/blur_history.h"
#include "engine/scene/brush.h"
#include "engine/scene/camera.h"
#include "engine/scene/frustum.h"
#include "engine/scene/view_cull.h"
#include "platform/runtime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vitaGL.h>

namespace render {
namespace {

using core::Mat4;
using core::b3d::Transform;
using core::b3d::Vec3;
using scene::BrushData;
using scene::DrawItem;
using scene::ItemKind;
using shader_programs::Id;

// The uniform order of shader_programs.h is the contract with the baked programs; these checks fail the build if the
// table is reordered without updating the indices below.
constexpr bool Same(const char *a, const char *b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
enum WorldUniform {
    kWMvp = 0,
    kWAmbient = 1,
    kWBrush = 2,
    kWUvU0 = 3,
    kWUvV0 = 4,
    kWTex0 = 5,
    kWMode0 = 6,
    kWAlpha0 = 7,
    kWFogColor = 8,
    kWFogParams = 9
};
enum WorldLmUniform {
    kLMvp = 0,
    kLAmbient = 1,
    kLBrush = 2,
    kLUvU0 = 3,
    kLUvV0 = 4,
    kLUvU1 = 5,
    kLUvV1 = 6,
    kLTex0 = 7,
    kLTex1 = 8,
    kLMode0 = 9,
    kLAlpha0 = 10,
    kLMode1 = 11,
    kLAlpha1 = 12,
    kLFogColor = 13,
    kLFogParams = 14
};
enum SkinnedUniform {
    kKMvp = 0,
    kKAmbient = 1,
    kKBrush = 2,
    kKUvU0 = 3,
    kKUvV0 = 4,
    kKBones = 5,
    kKTex0 = 6,
    kKMode0 = 7,
    kKAlpha0 = 8,
    kKFogColor = 9,
    kKFogParams = 10
};
enum BumpUniform {
    kNMvp = 0,
    kNModel = 1,
    kNLight = 2,
    kNAmbient = 3,
    kNBrush = 4,
    kNUvU0 = 5,
    kNUvV0 = 6,
    kNBumpUv = 7,
    kNTex0 = 8,
    kNTex1 = 9,
    kNMode0 = 10,
    kNAlpha0 = 11,
    kNStrength = 12,
    kNFogColor = 13,
    kNFogParams = 14
};
enum SignUniform { kSMvp = 0, kSAmbient = 1, kSBrush = 2, kSTex0 = 3, kSFogColor = 4, kSFogParams = 5 };
enum PostUniform { kPUvMap = 0, kPTex0 = 1, kPInvGamma = 2 };
enum BlurUniform { kBUvMap = 0, kBTex0 = 1, kBPower = 2 };
#define UNIFORM_IS(id, index, name) static_assert(Same(shader_programs::Info(id).uniforms[index], name), name)
UNIFORM_IS(Id::WorldFfp, kWMvp, "mvp");
UNIFORM_IS(Id::WorldFfp, kWAmbient, "ambient");
UNIFORM_IS(Id::WorldFfp, kWBrush, "brushColor");
UNIFORM_IS(Id::WorldFfp, kWUvU0, "uvU0");
UNIFORM_IS(Id::WorldFfp, kWUvV0, "uvV0");
UNIFORM_IS(Id::WorldFfp, kWTex0, "tex0");
UNIFORM_IS(Id::WorldFfp, kWMode0, "stage0Mode");
UNIFORM_IS(Id::WorldFfp, kWAlpha0, "stage0Alpha");
UNIFORM_IS(Id::WorldFfp, kWFogColor, "fogColor");
UNIFORM_IS(Id::WorldFfp, kWFogParams, "fogParams");
UNIFORM_IS(Id::WorldFfpLm, kLMvp, "mvp");
UNIFORM_IS(Id::WorldFfpLm, kLAmbient, "ambient");
UNIFORM_IS(Id::WorldFfpLm, kLBrush, "brushColor");
UNIFORM_IS(Id::WorldFfpLm, kLUvU0, "uvU0");
UNIFORM_IS(Id::WorldFfpLm, kLUvV0, "uvV0");
UNIFORM_IS(Id::WorldFfpLm, kLUvU1, "uvU1");
UNIFORM_IS(Id::WorldFfpLm, kLUvV1, "uvV1");
UNIFORM_IS(Id::WorldFfpLm, kLTex0, "tex0");
UNIFORM_IS(Id::WorldFfpLm, kLTex1, "tex1");
UNIFORM_IS(Id::WorldFfpLm, kLMode0, "stage0Mode");
UNIFORM_IS(Id::WorldFfpLm, kLAlpha0, "stage0Alpha");
UNIFORM_IS(Id::WorldFfpLm, kLMode1, "stage1Mode");
UNIFORM_IS(Id::WorldFfpLm, kLAlpha1, "stage1Alpha");
UNIFORM_IS(Id::WorldFfpLm, kLFogColor, "fogColor");
UNIFORM_IS(Id::WorldFfpLm, kLFogParams, "fogParams");
UNIFORM_IS(Id::WorldSkinned, kKMvp, "mvp");
UNIFORM_IS(Id::WorldSkinned, kKAmbient, "ambient");
UNIFORM_IS(Id::WorldSkinned, kKBrush, "brushColor");
UNIFORM_IS(Id::WorldSkinned, kKUvU0, "uvU0");
UNIFORM_IS(Id::WorldSkinned, kKUvV0, "uvV0");
UNIFORM_IS(Id::WorldSkinned, kKBones, "boneRows");
UNIFORM_IS(Id::WorldSkinned, kKTex0, "tex0");
UNIFORM_IS(Id::WorldSkinned, kKMode0, "stage0Mode");
UNIFORM_IS(Id::WorldSkinned, kKAlpha0, "stage0Alpha");
UNIFORM_IS(Id::WorldSkinned, kKFogColor, "fogColor");
UNIFORM_IS(Id::WorldSkinned, kKFogParams, "fogParams");
UNIFORM_IS(Id::WorldFfpBump, kNMvp, "mvp");
UNIFORM_IS(Id::WorldFfpBump, kNModel, "model");
UNIFORM_IS(Id::WorldFfpBump, kNLight, "lightPos");
UNIFORM_IS(Id::WorldFfpBump, kNAmbient, "ambient");
UNIFORM_IS(Id::WorldFfpBump, kNBrush, "brushColor");
UNIFORM_IS(Id::WorldFfpBump, kNUvU0, "uvU0");
UNIFORM_IS(Id::WorldFfpBump, kNUvV0, "uvV0");
UNIFORM_IS(Id::WorldFfpBump, kNBumpUv, "bumpUv");
UNIFORM_IS(Id::WorldFfpBump, kNTex0, "tex0");
UNIFORM_IS(Id::WorldFfpBump, kNTex1, "tex1");
UNIFORM_IS(Id::WorldFfpBump, kNMode0, "stage0Mode");
UNIFORM_IS(Id::WorldFfpBump, kNAlpha0, "stage0Alpha");
UNIFORM_IS(Id::WorldFfpBump, kNStrength, "bumpStrength");
UNIFORM_IS(Id::WorldFfpBump, kNFogColor, "fogColor");
UNIFORM_IS(Id::WorldFfpBump, kNFogParams, "fogParams");
UNIFORM_IS(Id::SignText, kSMvp, "mvp");
UNIFORM_IS(Id::SignText, kSAmbient, "ambient");
UNIFORM_IS(Id::SignText, kSBrush, "brushColor");
UNIFORM_IS(Id::SignText, kSTex0, "tex0");
UNIFORM_IS(Id::SignText, kSFogColor, "fogColor");
UNIFORM_IS(Id::SignText, kSFogParams, "fogParams");
UNIFORM_IS(Id::PostFinal, kPUvMap, "uvMap");
UNIFORM_IS(Id::PostFinal, kPTex0, "tex0");
UNIFORM_IS(Id::PostFinal, kPInvGamma, "invGamma");
UNIFORM_IS(Id::FxBlur, kBUvMap, "uvMap");
UNIFORM_IS(Id::FxBlur, kBTex0, "tex0");
UNIFORM_IS(Id::FxBlur, kBPower, "power");
#undef UNIFORM_IS

// The palette is 36 objects x 3 rows of float4 in the shader (world_skinned.vert) and in the snapshot
// (anim::BonePalette).
constexpr int kBoneVectors = static_cast<int>(anim::kMaxSkinObjects * 3);
static_assert(sizeof(anim::BonePalette) == kBoneVectors * 4 * sizeof(float), "the palette is one float4 per row");

constexpr int kWidth = scene::kScreenWidth;
constexpr int kHeight = scene::kScreenHeight;
constexpr unsigned kMaxSprites = 64;           // sprite quads per frame (D-135)
constexpr unsigned kMaxPendingUnits = 1024;    // queued transparent surfaces per camera pass (D-135)
constexpr float kMinFogSpan = 1e-6f;           // see FogParams
constexpr unsigned short kSpriteUnit = 0xFFFF; // PendingUnit::surface of a sprite
// Frames to present while a retired scene target is freed. vitaGL frees GPU memory through purge lists that are emptied
// as frames are swapped: an object deleted in frame N is gone after at most FRAME_PURGE_SLOTS (4 + 3, shared.h) further
// swaps, so the new target is created one swap after that (D-136). HAVE_GC_ON_FINISH, which would drain at glFinish, is
// not set in this vitaGL build.
constexpr unsigned kSettleFrames = 8;
// Estimates for the memory check: the scene target's colour texture and the depth buffer of a 1x framebuffer object (vitaGL
// gxm.c init_depth_stencil_buffer: DF32M, 4 bytes per sample; a stencil plane of 1 byte per sample only if the framebuffer asked for one,
// ours does not), the multisampled depth buffer is that times the sample count. The sizes are multiples of the 32 x 32 tile, so the
// 960 x 544 target has no padding. M7 step 7.3 (D-157): these estimates were right; what was wrong was the measuring window (below).
constexpr std::uint32_t kTargetColourBytes = static_cast<std::uint32_t>(kWidth) * kHeight * 4;
constexpr std::uint32_t kTargetDepthBytes1x = static_cast<std::uint32_t>(kWidth) * kHeight * 4;

// The scene target was rendered through an FBO. vitaGL flips the viewport of an FBO (misc.c glViewport, no
// HAVE_UNFLIPPED_FBOS), so its texture is in OpenGL orientation: row 0 is the bottom. fullscreen.vert maps clip y +1
// (the top of the screen) to v = 1 with this uvMap. Not yet seen on the console: if the result is upside down, this is
// the one constant to change to (1, -1, 0, 1).
constexpr float kSceneUvMap[4] = {1.0f, 1.0f, 0.0f, 0.0f};

enum ZMode { kZNormal, kZDisable, kZCmpOnly }; // gxscene.h:53-55

// Depth bias of the floor-sign glyph quads (M3 step 3.6, D-138): the normalised depth (0 near, 1 far, a 32-bit float in
// vitaGL's depth buffer) is made this much smaller, so that quads that lie in the plane of the sign's face pass the
// depth test LEQUAL against it. Applied to the clip z (core::DepthBias) as 2 * 2^-20, i.e. 2^-20 of the 0..1 depth
// range: 16 ulps of a float near 1.0, where all depths of a camera with near range 0.001 are. At eye depth z it moves
// the quad towards the camera by about z^2 * 2^-20 / near = 0.001 z^2 world units (1 mm at 1 unit, 6 mm at the default
// fog end, 10 cm at the far plane of 10).
constexpr float kSignDepthBias = 2.0f * 9.5367431640625e-07f;

Mat4 ToMat4(const Transform &t) {
    // Column-major: column 0 is the image of x (matrix column i), then j, k, and the translation.
    Mat4 r = {};
    r.m[0] = t.m.i.x;
    r.m[1] = t.m.i.y;
    r.m[2] = t.m.i.z;
    r.m[4] = t.m.j.x;
    r.m[5] = t.m.j.y;
    r.m[6] = t.m.j.z;
    r.m[8] = t.m.k.x;
    r.m[9] = t.m.k.y;
    r.m[10] = t.m.k.z;
    r.m[12] = t.v.x;
    r.m[13] = t.v.y;
    r.m[14] = t.v.z;
    r.m[15] = 1.0f;
    return r;
}

// One-hot of the texture blend (world_ffp.frag: x alpha 1, y add 3, z multiply 2, w multiply x2 5).
bool BlendMode(unsigned blend, float (&mode)[4]) {
    mode[0] = mode[1] = mode[2] = mode[3] = 0.0f;
    switch (blend) {
    case scene::kBlendAlpha:
        mode[0] = 1.0f;
        return true;
    case scene::kBlendAdd:
        mode[1] = 1.0f;
        return true;
    case scene::kBlendMultiply:
        mode[2] = 1.0f;
        return true;
    case scene::kBlendMultiply2:
        mode[3] = 1.0f;
        return true;
    default:
        return false;
    }
}

// The brush of a stored mesh surface (brush.cpp Brush as MeshModel gets it from the file). `blend` is the stored
// effective blend, used as the explicit blend (D-135, equivalent for the shipped data).
BrushData SurfaceBrush(const MeshSurface &s) {
    BrushData b;
    b.color[0] = s.color[0] / 255.0f;
    b.color[1] = s.color[1] / 255.0f;
    b.color[2] = s.color[2] / 255.0f;
    b.alpha = s.color[3] / 255.0f;
    b.blend = s.blend;
    b.fx = s.fx;
    for (unsigned t = 0; t < s.textureCount; ++t) {
        const unsigned slot = s.textures[t].slot;
        const Texture *gpu = s.resolved[t];
        if (slot >= scene::kBrushTextures || gpu == nullptr) {
            continue;
        }
        scene::TexState &ts = b.tex[slot];
        ts.gpu = gpu;
        ts.blend = s.textures[t].blend;
        ts.alpha = (gpu->flags & (assets::kTexFlagAlpha | assets::kTexFlagMask)) != 0;
        ts.mask = (gpu->flags & assets::kTexFlagMask) != 0;
        ts.transparent = ts.alpha && !ts.mask;
        ts.uv1 = (s.textures[t].flags & assets::kMeshTexUv1) != 0;
    }
    return b;
}

// The gpu texture and flags of an entity texture are set by the scene (it knows the texture flags); a TexState from the
// scene already carries them.

struct SpriteQuad {
    float v[6][5]; // two triangles, x y z u v
};

struct PendingUnit {
    unsigned short item;
    unsigned short surface; // kSpriteUnit for a sprite
};

struct PendingModel {
    unsigned short item;
    unsigned short first;
    unsigned short count;
    unsigned short sprite; // index into spriteQuads when the unit is a sprite
    float distance;
    std::uint32_t sequence;
};

} // namespace

struct SceneRenderer::Impl {
    // --- GL objects ---
    GLuint sceneTexture = 0;
    GLuint sceneFramebuffer = 0;
    GLuint whiteTexture = 0;
    GLuint quadBuffer = 0;
    // The feedback blur's history (CreateBlurImage): an RGBA8 960 x 544 texture behind its own framebuffer object, not
    // multisampled; the frame is copied into it with a blit (glBlitNamedFramebuffer, NEAREST: a copy of the pixels).
    GLuint historyTexture = 0;
    GLuint historyFramebuffer = 0;
    scene::BlurHistory blurState;      // the power of the history, the updates and drops already seen (D-186)
    bool historyLinear = false;        // D-171: the history texture's filter is LINEAR (the pause's offset sampling)
    platform::Log *log = nullptr;
    int swapInterval = 1;

    // --- MSAA check (docs/TODO.md "MSAA after a live profile switch"): the memory the target took, logged once the
    // first frame has been drawn on it (vitaGL allocates the depth buffer of a framebuffer object at its first scene)
    bool memCheckPending = false;
    bool historyInCheck = false; // the blur history was created while the check was pending
    MemorySnapshot memBeforeTarget; // before the target was created
    MemorySnapshot memAfterCreate;  // right after glFramebufferTexture2D(Multisample): the colour texture exists, the depth buffer does not yet
    MemorySnapshot memBeforeFrame;  // at the start of the first scene frame drawn on the target
    bool memFrameStarted = false;
    const char *memCheckWhy = "";

    // --- profile switch (RequestReconfigure) ---
    bool reconfigPending = false, reconfiguring = false, failed = false;
    int nextSamples = 1, nextInterval = 1;
    unsigned settleLeft = 0;

    // --- per frame, preallocated ---
    SpriteQuad spriteQuads[kMaxSprites];
    unsigned spriteCount = 0;
    PendingUnit units[kMaxPendingUnits];
    unsigned unitCount = 0;
    PendingModel pending[scene::kMaxItems];
    unsigned pendingCount = 0;
    unsigned short orderedPositive[scene::kMaxItems];
    unsigned short orderedNegative[scene::kMaxItems];
    unsigned short unordered[scene::kMaxItems];
    unsigned positiveCount = 0, negativeCount = 0, unorderedCount = 0;
    draw2d::GlyphVertex glyphVertices[draw2d::kMaxGlyphVertices]; // the glyph quads of one sign (M3 step 3.6)
    unsigned fxLogged = 0;                                        // fx bits already reported as not implemented
    bool maskLogged = false;
    bool bumpLogged = false; // the first surface drawn with world_ffp_bump

    // --- per camera ---
    const scene::Snapshot *snap = nullptr;
    FrameStats *stats = nullptr;
    scene::CameraItem camera;
    int cameraFloor = 0; // the zero point of the floor depth biases (D-191)
    float nearRange = 0.001f; // of the camera drawn now: the depth biases are a fraction of the distance
    Mat4 projectionRotation; // projection x the view's rotation; models are placed relative to the eye (D-191)
    scene::ViewCull view; // the render frustum and the fog-limited one (M3 step 3.4)
    float ambientRgb[3] = {};
    bool fogOn = false;
    float fogRgb[3] = {};
    float fogParams[2] = {1.0f, 0.0f};

    // --- GL state cache (reset at the start of a frame) ---
    int zmode = -1;
    int blend = -1;
    int cull = -1;
    GLuint program = 0;

    void ResetState();
    void SetZMode(int mode);
    void SetBlend(int mode);
    void SetCull(bool doubleSided);
    void UseProgram(GLuint p);

    void DrawCamera(const scene::CameraItem &cam);
    void DrawBlurAndCopy(const scene::Snapshot &snapshot);
    bool CreateHistory();
    void DestroyHistory();
    void BeginTargetCheck(const char *why);
    void FinishTargetCheck(int samples);
    void RenderItem(unsigned itemIndex);
    void DrawCanvasText(const DrawItem &item, const BrushData &brush);
    void DrawPatched(const MeshSurface &surface, const core::DepthPatch &patch, GLint mvpUniform, const Mat4 &plain,
                     int units);
    void FlushTransparent();
    bool DrawUnit(const DrawItem &item, const BrushData &brush, int blend, const MeshSurface *surface,
                  const SpriteQuad *quad);
    scene::CullResult BuildSprite(const DrawItem &item, SpriteQuad &quad) const;
    Mat4 RelativeModel(const Transform &t) const {
        return core::RelativeToEye(ToMat4(t), camera.tform.v.x, camera.tform.v.y, camera.tform.v.z);
    }
    void CountCulled(scene::CullResult why);
    bool CreateTarget(int samples);
    void DestroyTarget();
    void LogFx(int fx);
};

SceneRenderer::SceneRenderer() = default;

SceneRenderer::~SceneRenderer() {
    if (impl_ != nullptr) {
        impl_->DestroyTarget();
        impl_->DestroyHistory();
        if (impl_->whiteTexture != 0) {
            glDeleteTextures(1, &impl_->whiteTexture);
        }
        if (impl_->quadBuffer != 0) {
            glDeleteBuffers(1, &impl_->quadBuffer);
        }
        delete impl_;
    }
}

void SceneRenderer::Impl::DestroyTarget() {
    if (sceneFramebuffer != 0) {
        glDeleteFramebuffers(1, &sceneFramebuffer);
        sceneFramebuffer = 0;
    }
    if (sceneTexture != 0) {
        glDeleteTextures(1, &sceneTexture);
        sceneTexture = 0;
    }
}

// The scene target, as tools/graphics_probe (S-1) made it: an RGBA8 texture behind an FBO, multisampled when
// `samples` > 1. False (logged by the caller) if the framebuffer is incomplete; nothing stays created then.
bool SceneRenderer::Impl::CreateTarget(int samples) {
    glGenTextures(1, &sceneTexture);
    glBindTexture(GL_TEXTURE_2D, sceneTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &sceneFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer);
    if (samples > 1) {
        glFramebufferTexture2DMultisample(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneTexture, 0,
                                          samples);
    } else {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneTexture, 0);
    }
    const bool complete = sceneTexture != 0 && sceneFramebuffer != 0 &&
                          glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete) {
        DestroyTarget();
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, sceneTexture);
    spill_check::CheckBoundTexture(samples > 1 ? "scene target colour (multisampled)" : "scene target colour"); // M7 step 7.3 (D-157)
    if (memCheckPending) {
        memAfterCreate = TakeMemorySnapshot();
    }
    return true;
}

// The history of the feedback blur (dreamfilter.bb CreateBlurImage): a non-multisampled RGBA8 target of the screen's
// size, black at the start (a new Blitz texture is black). NEAREST sampling and a NEAREST blit make it a pixel copy.
bool SceneRenderer::Impl::CreateHistory() {
    glGenTextures(1, &historyTexture);
    glBindTexture(GL_TEXTURE_2D, historyTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    historyLinear = false;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &historyFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, historyFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, historyTexture, 0);
    const bool complete = historyTexture != 0 && historyFramebuffer != 0 &&
                          glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (complete) {
        glViewport(0, 0, kWidth, kHeight);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, historyTexture);
        spill_check::CheckBoundTexture("blur history colour"); // M7 step 7.3 (D-157)
        glBindFramebuffer(GL_FRAMEBUFFER, historyFramebuffer);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete) {
        DestroyHistory();
    }
    return complete;
}

void SceneRenderer::Impl::DestroyHistory() {
    if (historyFramebuffer != 0) {
        glDeleteFramebuffers(1, &historyFramebuffer);
        historyFramebuffer = 0;
    }
    if (historyTexture != 0) {
        glDeleteTextures(1, &historyTexture);
        historyTexture = 0;
    }
}

bool SceneRenderer::CreateBlurImage() {
    if (impl_ == nullptr || !ready_) {
        return false;
    }
    Impl &d = *impl_;
    if (d.historyTexture != 0) {
        return true;
    }
    const MemorySnapshot before = TakeMemorySnapshot();
    if (!d.CreateHistory()) {
        d.log->Write("SCENE: FAIL the blur history target (%dx%d) is incomplete.\n", kWidth, kHeight);
        d.log->Flush();
        return false;
    }
    const MemorySnapshot after = TakeMemorySnapshot();
    d.log->Write(
        "SCENE: blur history created %dx%d RGBA8 1x (estimate %lu KiB texture + %lu KiB depth at its first copy; "
        "measured now %lu KiB of vitaGL memory, the depth buffer is made by vitaGL at the first scene on it)\n",
        kWidth, kHeight, static_cast<unsigned long>(kTargetColourBytes / 1024),
        static_cast<unsigned long>(kTargetDepthBytes1x / 1024),
        static_cast<unsigned long>(VitaGlBytesUsed(before, after) / 1024));
    d.log->Flush();
    if (d.memCheckPending) {
        d.historyInCheck = true;
    }
    return true;
}

void SceneRenderer::SetDisplayGamma(float gamma) {
    gamma_ = gamma < draw2d::kGammaMin ? draw2d::kGammaMin : (gamma > draw2d::kGammaMax ? draw2d::kGammaMax : gamma);
}

// MSAA check (TODO "MSAA after a live profile switch"). vitaGL has no query for the sample count of a framebuffer
// (no GL_SAMPLES), and it makes the depth buffer of a framebuffer object at the first scene drawn on it, so the memory
// right after glFramebufferTexture2DMultisample cannot show the multisampled depth buffer. The check takes the free
// memory before the target is created and logs the difference after the first frame drawn on it, next to what the
// sample count should cost: colour texture 960 x 544 x 4 bytes, depth/stencil that times the sample count.
void SceneRenderer::Impl::BeginTargetCheck(const char *why) {
    memCheckPending = true;
    memBeforeTarget = TakeMemorySnapshot();
    memAfterCreate = memBeforeTarget;
    memBeforeFrame = memBeforeTarget;
    memFrameStarted = false;
    memCheckWhy = why;
    historyInCheck = false;
}

// M7 step 7.3 (D-157, task 4): the first Vita test measured 32,772 KiB against 14,280 KiB estimated because the window ran from the
// target's creation (at boot) to the first SCENE frame, which is after the first Play: the whole game set (textures, meshes) was loaded in
// between and counted. The window is now cut in three: the creation (colour texture), the first scene frame (the depth buffer vitaGL makes
// then) and everything made between the two (other loads, not the target; the blur history's colour texture is in it).
void SceneRenderer::Impl::FinishTargetCheck(int samples) {
    memCheckPending = false;
    const MemorySnapshot after = TakeMemorySnapshot();
    const auto kib = [](std::uint64_t bytes) { return static_cast<unsigned long>(bytes / 1024); };
    const std::uint64_t creation = VitaGlBytesUsed(memBeforeTarget, memAfterCreate);
    const std::uint64_t between = VitaGlBytesUsed(memAfterCreate, memBeforeFrame);
    const std::uint64_t firstFrame = VitaGlBytesUsed(memBeforeFrame, after);
    const std::uint64_t estCreation = kTargetColourBytes;
    const std::uint64_t estFrame = static_cast<std::uint64_t>(kTargetDepthBytes1x) * samples + (historyInCheck ? kTargetDepthBytes1x : 0);
    log->Write(
        "SCENE: target check (%s): requested %dx, framebuffer complete, vitaGL has no GL_SAMPLES query. vitaGL memory (KiB, measured / "
        "estimated): creation (colour texture) %lu / %lu; first scene frame (the %dx depth buffer%s) %lu / %lu; made in between by other "
        "loads (not the target) %lu%s; target total %lu / %lu\n",
        memCheckWhy, samples, kib(creation), kib(estCreation), samples, historyInCheck ? " + the blur history's depth" : "", kib(firstFrame),
        kib(estFrame), kib(between), historyInCheck ? ", incl. the blur history's colour texture 2040" : "", kib(creation + firstFrame),
        kib(estCreation + estFrame));
    LogMemory(*log, "after the first frame on the new target", after);
    log->Flush();
}

bool SceneRenderer::Init(int msaaSamples, int vsyncInterval, platform::Log &log) {
    ready_ = false;
    if (impl_ == nullptr) {
        impl_ = new Impl();
    }
    Impl &d = *impl_;
    d.log = &log;
    samples_ = msaaSamples >= 4 ? 4 : (msaaSamples >= 2 ? 2 : 1);
    d.swapInterval = vsyncInterval >= 2 ? 2 : 1;

    if (shader_registry::Get(Id::WorldFfp).handle == 0 || shader_registry::Get(Id::WorldFfpLm).handle == 0 ||
        shader_registry::Get(Id::WorldFfpBump).handle == 0 || shader_registry::Get(Id::PostFinal).handle == 0) {
        log.Write("SCENE: FAIL a world or post_final program is missing.\n");
        log.Flush();
        return false;
    }

    // A white 1 x 1 texture: the neutral element of a MODULATE stage. A surface without a texture is drawn with it
    // and stage mode "multiply", which gives the lit vertex colour, as the disabled D3D stage did (D-135).
    const unsigned char white[4] = {255, 255, 255, 255};
    glGenTextures(1, &d.whiteTexture);
    glBindTexture(GL_TEXTURE_2D, d.whiteTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);

    d.BeginTargetCheck("start");
    if (!d.CreateTarget(samples_)) {
        log.Write("SCENE: FAIL scene target (%dx MSAA) incomplete.\n", samples_);
        log.Flush();
        return false;
    }

    static const float kQuad[8] = {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};
    glGenBuffers(1, &d.quadBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, d.quadBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    eglSwapInterval(EGL_NO_DISPLAY, d.swapInterval); // vitaGL egl.c: sets its vsync_interval, the display is ignored
    log.Write("SCENE: ok target=%dx%d msaa=%dx vsync_interval=%d items<=%u sprites<=%u transparent_units<=%u\n", kWidth,
              kHeight, samples_, d.swapInterval, scene::kMaxItems, kMaxSprites, kMaxPendingUnits);
    log.Flush();
    ready_ = true;
    return true;
}

// Profile switch (D-108, D-136), run by DrawFrame on the render thread so that no frame is half drawn: the old target
// is freed first and its memory logged, a few black frames let vitaGL's purge lists release it, then the new target is
// made.
void SceneRenderer::RequestReconfigure(int msaaSamples, int vsyncInterval) {
    if (impl_ == nullptr || !ready_) {
        return;
    }
    impl_->nextSamples = msaaSamples >= 4 ? 4 : (msaaSamples >= 2 ? 2 : 1);
    impl_->nextInterval = vsyncInterval >= 2 ? 2 : 1;
    impl_->reconfigPending = true;
}

bool SceneRenderer::Reconfiguring() const {
    return impl_ != nullptr && (impl_->reconfigPending || impl_->reconfiguring);
}

int SceneRenderer::VsyncInterval() const {
    return impl_ != nullptr ? impl_->swapInterval : 1;
}

// One step of the switch; true while the frame was used for it (black frame presented).
bool SceneRenderer::StepReconfigure() {
    Impl &d = *impl_;
    if (d.reconfigPending) {
        d.reconfigPending = false;
        const MemorySnapshot before = TakeMemorySnapshot();
        LogMemory(*d.log, "profile switch: old target still allocated", before);
        d.DestroyTarget();
        const MemorySnapshot freed = TakeMemorySnapshot();
        LogMemory(*d.log, "profile switch: target deleted (vitaGL frees it a few frames later)", freed);
        d.reconfiguring = true;
        d.settleLeft = kSettleFrames;
    }
    if (!d.reconfiguring) {
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kWidth, kHeight);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    vglSwapBuffers(GL_FALSE);
    if (--d.settleLeft > 0) {
        return true;
    }
    const MemorySnapshot settled = TakeMemorySnapshot();
    LogMemory(*d.log, "profile switch: old target freed", settled);
    const int samples = d.nextSamples;
    d.BeginTargetCheck("profile switch"); // `settled` was taken just above, after the old target was freed
    d.log->Write("SCENE: creating the scene target with %dx MSAA after a profile switch\n", samples);
    if (!d.CreateTarget(samples)) {
        d.log->Write("SCENE: FAIL scene target (%dx MSAA) incomplete after a profile switch; the renderer stops.\n",
                     samples);
        d.log->Flush();
        d.reconfiguring = false;
        d.failed = true; // DrawFrame shows a red frame from now on (D-015: no fallback)
        return true;
    }
    samples_ = samples;
    d.swapInterval = d.nextInterval;
    eglSwapInterval(EGL_NO_DISPLAY, d.swapInterval);
    LogMemory(*d.log, "profile switch: new target created", TakeMemorySnapshot());
    d.log->Write("SCENE: reconfigured target=%dx%d msaa=%dx vsync_interval=%d\n", kWidth, kHeight, samples_,
                 d.swapInterval);
    d.log->Flush();
    d.reconfiguring = false;
    return true;
}

// --- GL state ----------------------------------------------------------------------------------------------------

void SceneRenderer::Impl::ResetState() {
    zmode = blend = cull = -1;
    program = 0;
    glFrontFace(GL_CW); // Blitz triangles are clockwise from the front; D3DCULL_CCW culls the others
    glCullFace(GL_BACK);
}

// gxscene.cpp:215-230: NORMAL tests and writes, DISABLE does neither, CMPONLY tests only.
void SceneRenderer::Impl::SetZMode(int mode) {
    if (mode == zmode) {
        return;
    }
    zmode = mode;
    if (mode == kZDisable) {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
    } else {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(mode == kZNormal ? GL_TRUE : GL_FALSE);
    }
}

// gxscene.cpp:426-448
void SceneRenderer::Impl::SetBlend(int mode) {
    if (mode == blend) {
        return;
    }
    blend = mode;
    switch (mode) {
    case scene::kBlendAlpha:
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case scene::kBlendMultiply:
        glEnable(GL_BLEND);
        glBlendFunc(GL_DST_COLOR, GL_ZERO);
        break;
    case scene::kBlendAdd:
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    default:
        glDisable(GL_BLEND);
        break;
    }
}

// gxscene.cpp:259-267. Only a Mirror flips the culling there (setFlippedTris); a negative scale does NOT (D-135).
void SceneRenderer::Impl::SetCull(bool doubleSided) {
    const int want = doubleSided ? 0 : 1;
    if (want == cull) {
        return;
    }
    cull = want;
    if (doubleSided) {
        glDisable(GL_CULL_FACE);
    } else {
        glEnable(GL_CULL_FACE);
    }
}

void SceneRenderer::Impl::UseProgram(GLuint p) {
    if (p != program) {
        program = p;
        glUseProgram(p);
    }
}

void SceneRenderer::Impl::LogFx(int fx) {
    const int unsupported = fx & (scene::kFxVertexColor | scene::kFxFlatShaded | scene::kFxVertexAlpha |
                                  scene::kFxCondLight | scene::kFxEmissive);
    const unsigned fresh = static_cast<unsigned>(unsupported) & ~fxLogged;
    if (fresh != 0) {
        fxLogged |= fresh;
        log->Write("SCENE: fx bits 0x%x are not implemented by the baked programs (D-133); ignored.\n", fresh);
        log->Flush();
    }
}

// --- one draw
// ---------------------------------------------------------------------------------------------------------

bool SceneRenderer::Impl::DrawUnit(const DrawItem &item, const BrushData &brush, int blendMode,
                                   const MeshSurface *surface, const SpriteQuad *quad) {
    LogFx(brush.fx);

    // The texture stages: a slot with a texture and a non-zero blend (gxscene.cpp:491).
    int stage[scene::kBrushTextures];
    int stages = 0;
    for (int k = 0; k < scene::kBrushTextures; ++k) {
        if (brush.tex[k].gpu != nullptr && brush.tex[k].blend != 0) {
            stage[stages++] = k;
        }
    }
    if (stages > 0 && (brush.tex[stage[0]].mask || (stages > 1 && brush.tex[stage[1]].mask)) && !maskLogged) {
        maskLogged = true;
        log->Write("SCENE: a masked texture (alpha test) is not implemented by the baked programs (D-133).\n");
        log->Flush();
    }

    const bool lightmap = stages == 2;
    if (stages == 2) {
        // world_ffp_lm: stage 0 on UV set 0, stage 1 on UV set 1 of the surface.
        if (surface == nullptr || surface->uv1Offset == 0 || brush.tex[stage[0]].uv1 || !brush.tex[stage[1]].uv1) {
            return false;
        }
    } else if (stages == 1 && brush.tex[stage[0]].uv1) {
        return false; // a single stage on UV set 1: no baked program reads it
    }

    float mode0[4] = {0.0f, 0.0f, 1.0f, 0.0f}; // no texture: MODULATE with white
    float mode1[4] = {};
    float alpha0 = 0.0f, alpha1 = 0.0f;
    const scene::TexState *tex0 = stages > 0 ? &brush.tex[stage[0]] : nullptr;
    const scene::TexState *tex1 = stages > 1 ? &brush.tex[stage[1]] : nullptr;
    if (tex0 != nullptr) {
        if (!BlendMode(tex0->blend, mode0)) {
            return false;
        }
        alpha0 = tex0->alpha ? 1.0f : 0.0f;
    }
    if (tex1 != nullptr) {
        if (!BlendMode(tex1->blend, mode1)) {
            return false;
        }
        alpha1 = tex1->alpha ? 1.0f : 0.0f;
    }
    static const float kIdentityU[3] = {1.0f, 0.0f, 0.0f};
    static const float kIdentityV[3] = {0.0f, 1.0f, 0.0f};
    const float *u0 = tex0 != nullptr && tex0->hasMatrix ? tex0->uvU : kIdentityU;
    const float *v0 = tex0 != nullptr && tex0->hasMatrix ? tex0->uvV : kIdentityV;
    const float *u1 = tex1 != nullptr && tex1->hasMatrix ? tex1->uvU : kIdentityU;
    const float *v1 = tex1 != nullptr && tex1->hasMatrix ? tex1->uvV : kIdentityV;

    // World matrix: models in local space (RENDER_SPACE_LOCAL), sprites already in world space (model.h:16-19).
    // A hierarchy that is drawn static (spider.x): the node's transform below the entity's own (Mesh::nodeWorld). A
    // skinned mesh's vertices are in node 0 (the identity), and the palette is in the entity's space.
    Transform model = item.tform;
    if (surface != nullptr && item.mesh != nullptr && surface->node != 0 &&
        surface->node < item.mesh->nodeWorld.size()) {
        model = item.tform * item.mesh->nodeWorld[surface->node];
    }
    // Sprite quads are already relative to the eye (BuildSprite).
    const Mat4 plain =
        quad != nullptr ? projectionRotation : core::Multiply(projectionRotation, RelativeModel(model));
    // DEVIATION(D-191): the depth bias that decides which of two surfaces in one plane is in front (the original has
    // none and flickers there). Every program takes it through mvp, so the relief and the lightmapped surfaces too.
    const int depthUnits = quad != nullptr ? 0 : core::DepthUnits(item.depth, cameraFloor);
    const Mat4 mvp = core::DepthPull(plain, core::DepthUnitsPull(depthUnits, nearRange));

    // gxscene.cpp:249-252: FX_FULLBRIGHT sets the ambient to white; fog is off for FX_NOFOG (254-257).
    const bool fullbright = (brush.fx & scene::kFxFullbright) != 0;
    const float ambient[3] = {fullbright ? 1.0f : ambientRgb[0], fullbright ? 1.0f : ambientRgb[1],
                              fullbright ? 1.0f : ambientRgb[2]};
    const bool fog = fogOn && (brush.fx & scene::kFxNoFog) == 0;
    const float fogP[2] = {fog ? fogParams[0] : 1.0f, fog ? fogParams[1] : 0.0f};

    // A skinned model (LoadAnimMesh of mental.b3d) with a palette in the snapshot: world_skinned, one texture stage.
    const bool skinned = surface != nullptr && item.skin >= 0 && surface->skinOffset != 0;
    if (skinned && (lightmap || shader_registry::Get(Id::WorldSkinned).handle == 0)) {
        return false;
    }
    // OB-002 (D-183): a static surface whose only texture has a normal map gets the relief (not the lightmapped scene, whose
    // light is baked, and not a full-bright brush, which has none).
    const bool bump = !skinned && !lightmap && !fullbright && surface != nullptr && surface->tangentOffset != 0 &&
                      tex0 != nullptr && tex0->gpu->normalMap != nullptr;
    if (skinned) {
        const shader_registry::Program &prog = shader_registry::Get(Id::WorldSkinned);
        UseProgram(prog.handle);
        // The palette holds the pose in the entity's space; the entity's transform is in the model matrix (D-140 item
        // 3).
        glUniformMatrix4fv(prog.uniform[kKMvp], 1, GL_FALSE, mvp.m);
        glUniform3f(prog.uniform[kKAmbient], ambient[0], ambient[1], ambient[2]);
        glUniform4f(prog.uniform[kKBrush], brush.color[0], brush.color[1], brush.color[2], brush.alpha);
        glUniform3f(prog.uniform[kKUvU0], u0[0], u0[1], u0[2]);
        glUniform3f(prog.uniform[kKUvV0], v0[0], v0[1], v0[2]);
        glUniform4fv(prog.uniform[kKBones], kBoneVectors, snap->skins[item.skin].m[0]);
        glUniform1i(prog.uniform[kKTex0], 0);
        glUniform4f(prog.uniform[kKMode0], mode0[0], mode0[1], mode0[2], mode0[3]);
        glUniform1f(prog.uniform[kKAlpha0], alpha0);
        glUniform3f(prog.uniform[kKFogColor], fogRgb[0], fogRgb[1], fogRgb[2]);
        glUniform2f(prog.uniform[kKFogParams], fogP[0], fogP[1]);
        ++stats->skinnedDraws;
        stats->bonesUploaded += anim::kMaxSkinObjects;
    }
    const Id id = lightmap ? Id::WorldFfpLm : (bump ? Id::WorldFfpBump : Id::WorldFfp);
    const shader_registry::Program &prog = shader_registry::Get(id);
    if (!skinned) {
        UseProgram(prog.handle);
    }
    if (skinned) {
        // uniforms are already set above
    } else if (bump) {
        const render::Texture &wall = *tex0->gpu;
        // The matrix of the LIGHT only (mvp draws the surface), D-188: core/bump_light.h.
        const Mat4 lit = core::BumpLightModel(ToMat4(model), wall.bumpShearX, wall.bumpShearZ);
        glUniformMatrix4fv(prog.uniform[kNMvp], 1, GL_FALSE, mvp.m);
        glUniformMatrix4fv(prog.uniform[kNModel], 1, GL_FALSE, lit.m);
        glUniform4f(prog.uniform[kNLight], camera.tform.v.x, camera.tform.v.y + core::kBumpLightRise, camera.tform.v.z,
                    core::kBumpLightW);
        glUniform3f(prog.uniform[kNAmbient], ambient[0], ambient[1], ambient[2]);
        glUniform4f(prog.uniform[kNBrush], brush.color[0] * wall.bumpTone, brush.color[1] * wall.bumpTone,
                    brush.color[2] * wall.bumpTone, brush.alpha);
        glUniform3f(prog.uniform[kNUvU0], u0[0], u0[1], u0[2]);
        glUniform3f(prog.uniform[kNUvV0], v0[0], v0[1], v0[2]);
        glUniform2f(prog.uniform[kNBumpUv], tex0->gpu->bumpScaleV, tex0->gpu->bumpOffsetV);
        glUniform1i(prog.uniform[kNTex0], 0);
        glUniform1i(prog.uniform[kNTex1], 1);
        glUniform4f(prog.uniform[kNMode0], mode0[0], mode0[1], mode0[2], mode0[3]);
        glUniform1f(prog.uniform[kNAlpha0], alpha0);
        glUniform1f(prog.uniform[kNStrength], tex0->gpu->bumpStrength);
        glUniform3f(prog.uniform[kNFogColor], fogRgb[0], fogRgb[1], fogRgb[2]);
        glUniform2f(prog.uniform[kNFogParams], fogP[0], fogP[1]);
        if (!bumpLogged) {
            bumpLogged = true;
            log->Write("SCENE: the walls' relief is drawn (world_ffp_bump, OB-002)\n");
            log->Flush();
        }
    } else if (!lightmap) {
        glUniformMatrix4fv(prog.uniform[kWMvp], 1, GL_FALSE, mvp.m);
        glUniform3f(prog.uniform[kWAmbient], ambient[0], ambient[1], ambient[2]);
        glUniform4f(prog.uniform[kWBrush], brush.color[0], brush.color[1], brush.color[2], brush.alpha);
        glUniform3f(prog.uniform[kWUvU0], u0[0], u0[1], u0[2]);
        glUniform3f(prog.uniform[kWUvV0], v0[0], v0[1], v0[2]);
        glUniform1i(prog.uniform[kWTex0], 0);
        glUniform4f(prog.uniform[kWMode0], mode0[0], mode0[1], mode0[2], mode0[3]);
        glUniform1f(prog.uniform[kWAlpha0], alpha0);
        glUniform3f(prog.uniform[kWFogColor], fogRgb[0], fogRgb[1], fogRgb[2]);
        glUniform2f(prog.uniform[kWFogParams], fogP[0], fogP[1]);
    } else {
        glUniformMatrix4fv(prog.uniform[kLMvp], 1, GL_FALSE, mvp.m);
        glUniform3f(prog.uniform[kLAmbient], ambient[0], ambient[1], ambient[2]);
        glUniform4f(prog.uniform[kLBrush], brush.color[0], brush.color[1], brush.color[2], brush.alpha);
        glUniform3f(prog.uniform[kLUvU0], u0[0], u0[1], u0[2]);
        glUniform3f(prog.uniform[kLUvV0], v0[0], v0[1], v0[2]);
        glUniform3f(prog.uniform[kLUvU1], u1[0], u1[1], u1[2]);
        glUniform3f(prog.uniform[kLUvV1], v1[0], v1[1], v1[2]);
        glUniform1i(prog.uniform[kLTex0], 0);
        glUniform1i(prog.uniform[kLTex1], 1);
        glUniform4f(prog.uniform[kLMode0], mode0[0], mode0[1], mode0[2], mode0[3]);
        glUniform1f(prog.uniform[kLAlpha0], alpha0);
        glUniform4f(prog.uniform[kLMode1], mode1[0], mode1[1], mode1[2], mode1[3]);
        glUniform1f(prog.uniform[kLAlpha1], alpha1);
        glUniform3f(prog.uniform[kLFogColor], fogRgb[0], fogRgb[1], fogRgb[2]);
        glUniform2f(prog.uniform[kLFogParams], fogP[0], fogP[1]);
    }

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex0 != nullptr ? tex0->gpu->id : whiteTexture);
    // A texture made without the Blitz MIPMAP flag samples level 0 only, whatever the shared GPU texture stores (the
    // floor sign's canvas, CreateTexture(512, 512) has flags 0, game.bb:2098; D-138). Restored after the draw.
    const bool baseLevelOnly =
        tex0 != nullptr && !tex0->mipmapped && !tex0->gpu->Is2dImage() && tex0->gpu->mipCount > 1;
    if (baseLevelOnly) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    }
    if (lightmap || bump) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, lightmap ? tex1->gpu->id : tex0->gpu->normalMap->id);
    }
    SetBlend(blendMode);
    SetCull((brush.fx & scene::kFxDoubleSided) != 0);

    if (quad != nullptr) {
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), &quad->v[0][0]);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), &quad->v[0][3]);
        glEnableVertexAttribArray(1);
        glDisableVertexAttribArray(2);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        stats->triangles += 2;
    } else {
        if (skinned) {
            BindSkinnedSurface(*surface);
            DrawSurface(*surface);
            UnbindSkinnedSurface();
        } else {
            if (bump) {
                BindBumpSurface(*surface);
            } else {
                BindSurface(*surface, lightmap);
            }
            const core::DepthPatch *patch = item.depth.patch;
            if (patch != nullptr && static_cast<std::size_t>(surface - item.mesh->surfaces.data()) == patch->surface) {
                const int slot = bump ? static_cast<int>(kNMvp)
                                      : (lightmap ? static_cast<int>(kLMvp) : static_cast<int>(kWMvp));
                DrawPatched(*surface, *patch, prog.uniform[slot], plain, depthUnits);
            } else {
                DrawSurface(*surface);
            }
            if (bump) {
                UnbindSkinnedSurface(); // attributes 2 and 3 off again
            }
        }
        stats->triangles += surface->triangleCount;
    }
    ++stats->drawCalls;
    if (baseLevelOnly) {
        glActiveTexture(GL_TEXTURE0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); // texture.cpp: the entry's own
    }
    return true;
}

// A bound surface with a range that takes a depth bias of its own (D-191, core::DepthPatch): before it, the range,
// after it; only the mvp uniform changes. One or two draw calls more for that surface.
void SceneRenderer::Impl::DrawPatched(const MeshSurface &surface, const core::DepthPatch &patch, GLint mvpUniform,
                                      const Mat4 &plain, int units) {
    const unsigned total = surface.triangleCount;
    const unsigned first = patch.firstTriangle, end = first + patch.triangleCount;
    if (end > total) { // a different mesh than the patch was measured on: drawn whole
        DrawSurface(surface);
        return;
    }
    if (first > 0) {
        DrawSurfaceRange(0, first);
        ++stats->drawCalls;
    }
    const Mat4 patched = core::DepthPull(plain, core::DepthUnitsPull(units + patch.units, nearRange));
    glUniformMatrix4fv(mvpUniform, 1, GL_FALSE, patched.m);
    DrawSurfaceRange(first, patch.triangleCount);
    if (end < total) {
        const Mat4 own = core::DepthPull(plain, core::DepthUnitsPull(units, nearRange));
        glUniformMatrix4fv(mvpUniform, 1, GL_FALSE, own.m);
        DrawSurfaceRange(end, total - end);
        ++stats->drawCalls;
    }
}

// The floor-sign text (M3 step 3.6, D-138, plan section 10): glyph quads on the faces of the cube model that face the
// camera, drawn right after the cube. Blended over the face with SRCALPHA / INVSRCALPHA (the glyph coverage is the
// alpha), depth test LEQUAL without writing depth, the clip depth biased towards the camera, the same ambient and
// linear fog as the face:
//   face   F = f * (lit * sign) + (1 - f) * fog                       world_ffp
//   glyph  out = c * G + (1 - c) * F, G = f * (lit * (0, 0, 16/255)) + (1 - f) * fog    sign_text
//        = f * lit * (c * (0, 0, 16/255) + (1 - c) * sign) + (1 - f) * fog
// which is the original's baked texel (the text in RGB (0, 0, 16) over the sign picture) lit and fogged, for black and
// for white fog. The atlas is sampled trilinear over its bleed-free levels (D-162; the original's canvas has no mips).
void SceneRenderer::Impl::DrawCanvasText(const DrawItem &item, const BrushData &brush) {
    const draw2d::CanvasText &text = snap->canvasTexts[item.canvasText];
    const Font *font = text.font;
    const shader_registry::Program &prog = shader_registry::Get(Id::SignText);
    if (font == nullptr || !font->Valid() || prog.handle == 0 || text.count == 0) {
        return;
    }
    const Vec3 local = item.tform.inverse() * camera.tform.v; // the camera in the cube's model space
    const float cameraLocal[3] = {local.x, local.y, local.z};
    const unsigned vertexCount = draw2d::BuildCubeGlyphQuads(text, font->view.atlasWidth, font->view.atlasHeight,
                                                             cameraLocal, glyphVertices, draw2d::kMaxGlyphVertices);
    if (vertexCount == 0) {
        return;
    }
    // Over the sign's own bias (D-191), so that the glyphs stay 16 steps in front of the face they lie in.
    const Mat4 face = core::DepthPull(core::Multiply(projectionRotation, RelativeModel(item.tform)),
                                      core::DepthUnitsPull(core::DepthUnits(item.depth, cameraFloor), nearRange));
    const Mat4 mvp = core::DepthBias(face, kSignDepthBias);
    const bool fullbright = (brush.fx & scene::kFxFullbright) != 0;
    const float ambient[3] = {fullbright ? 1.0f : ambientRgb[0], fullbright ? 1.0f : ambientRgb[1],
                              fullbright ? 1.0f : ambientRgb[2]};
    const bool fog = fogOn && (brush.fx & scene::kFxNoFog) == 0;
    const float fogP[2] = {fog ? fogParams[0] : 1.0f, fog ? fogParams[1] : 0.0f};

    UseProgram(prog.handle);
    glUniformMatrix4fv(prog.uniform[kSMvp], 1, GL_FALSE, mvp.m);
    glUniform3f(prog.uniform[kSAmbient], ambient[0], ambient[1], ambient[2]);
    glUniform4f(prog.uniform[kSBrush], brush.color[0], brush.color[1], brush.color[2], brush.alpha);
    glUniform1i(prog.uniform[kSTex0], 0);
    glUniform3f(prog.uniform[kSFogColor], fogRgb[0], fogRgb[1], fogRgb[2]);
    glUniform2f(prog.uniform[kSFogParams], fogP[0], fogP[1]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, font->texture);
    // DEVIATION(D-162): trilinear over the atlas chain (the original's canvas has no mips and shimmers at a distance).
    // The chain ends at the last bleed-free level (render/font.cpp), so no level that mixes glyphs is ever sampled.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, font->view.mipCount > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    const int previousZ = zmode;
    SetZMode(kZCmpOnly);
    SetBlend(scene::kBlendAlpha);
    SetCull(false); // back faces are not drawn: the quads wind like their face
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(draw2d::GlyphVertex), &glyphVertices[0].x);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(draw2d::GlyphVertex), &glyphVertices[0].u);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertexCount));
    // The atlas keeps the sampler the 2D text wants (font.cpp): level chain for the minified 1-bit Pretext, NEAREST
    // magnified (the same minification filter as above).
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    font->view.mipCount > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    if (previousZ >= 0) {
        SetZMode(previousZ);
    }
    ++stats->drawCalls;
    ++stats->canvasTextsDrawn;
    stats->glyphQuads += vertexCount / 6;
    stats->triangles += vertexCount / 3;
}

// sprite.cpp:100-121 with the camera transform of this pass (world.cpp:606 cam_tform).
scene::CullResult SceneRenderer::Impl::BuildSprite(const DrawItem &item, SpriteQuad &quad) const {
    using core::b3d::Matrix;
    Transform t = item.tform;
    const Matrix &cam = camera.tform.m;
    switch (item.sprite.viewMode) {
    case 1: // VIEW_MODE_FREE
        t.m = cam;
        break;
    case 3: // VIEW_MODE_UPRIGHT
        t.m.k = cam.k;
        t.m.orthogonalize();
        break;
    case 4: // VIEW_MODE_UPRIGHT2
        t.m = core::b3d::yawMatrix(core::b3d::matrixYaw(cam)) * t.m;
        break;
    default: // VIEW_MODE_FIXED
        break;
    }
    t.m = t.m * core::b3d::rollMatrix(item.sprite.rot) *
          core::b3d::scaleMatrix(item.sprite.xscale, item.sprite.yscale, 1);

    const float xh = item.sprite.xhandle, yh = item.sprite.yhandle;
    Vec3 verts[4];
    verts[0] = t * Vec3(-1 - xh, 1 - yh, 0);
    verts[1] = t * Vec3(1 - xh, 1 - yh, 0);
    verts[2] = t * Vec3(1 - xh, -1 - yh, 0);
    verts[3] = t * Vec3(-1 - xh, -1 - yh, 0);
    scene::CullTarget target;
    target.depthTested = item.order == 0;
    target.noFog = (item.brush.fx & scene::kFxNoFog) != 0;
    const scene::CullResult seen = view.TestPoints(verts, 4, target);
    if (seen != scene::CullResult::Visible) {
        return seen;
    }
    for (Vec3 &v : verts) {
        v = v - camera.tform.v; // relative to the eye, like the models (D-191)
    }
    static const float kUv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}}; // sprite.cpp:9-12
    static const int kTriangles[6] = {0, 1, 2, 0, 2, 3};             // sprite.cpp:132-133 (not reflected)
    for (int k = 0; k < 6; ++k) {
        const int v = kTriangles[k];
        quad.v[k][0] = verts[v].x;
        quad.v[k][1] = verts[v].y;
        quad.v[k][2] = verts[v].z;
        quad.v[k][3] = kUv[v][0];
        quad.v[k][4] = kUv[v][1];
    }
    return scene::CullResult::Visible;
}

void SceneRenderer::Impl::CountCulled(scene::CullResult why) {
    ++stats->itemsCulled;
    if (why == scene::CullResult::BeyondFog) {
        ++stats->culledFog;
    } else {
        ++stats->culledFrustum;
    }
}

// --- one model (World::render( Model*, rc ), world.cpp:644-660) ------------------------------------------------------

void SceneRenderer::Impl::RenderItem(unsigned itemIndex) {
    const DrawItem &item = snap->items[itemIndex];
    if (item.kind == ItemKind::Sprite) {
        if (spriteCount >= kMaxSprites) {
            ++stats->surfacesSkipped;
            return;
        }
        SpriteQuad &quad = spriteQuads[spriteCount];
        const scene::CullResult seen = BuildSprite(item, quad);
        if (seen != scene::CullResult::Visible) {
            CountCulled(seen);
            return;
        }
        ++stats->itemsDrawn;
        const int blendMode = scene::EffectiveBlend(item.brush);
        if (blendMode == scene::kBlendReplace) {
            // The spriteQuads slot is only needed until drawn; keep the counter for pending ones.
            if (!DrawUnit(item, item.brush, blendMode, nullptr, &quad)) {
                ++stats->surfacesSkipped;
            }
            return;
        }
        if (pendingCount >= scene::kMaxItems || unitCount >= kMaxPendingUnits) {
            ++stats->surfacesSkipped;
            return;
        }
        PendingModel &pm = pending[pendingCount++];
        pm.item = static_cast<unsigned short>(itemIndex);
        pm.first = static_cast<unsigned short>(unitCount);
        pm.count = 1;
        pm.sprite = static_cast<unsigned short>(spriteCount++);
        pm.distance = camera.tform.v.distance(item.tform.v);
        pm.sequence = item.sequence;
        units[unitCount++] = {static_cast<unsigned short>(itemIndex), kSpriteUnit};
        ++stats->transparentQueued;
        return;
    }

    // Mesh model: culling with the mesh box in model space (meshmodel.cpp:213-218).
    if (item.mesh == nullptr || !item.mesh->Valid()) {
        return;
    }
    const Mesh &mesh = *item.mesh;
    scene::Box box;
    // The cull box: the rest box, enlarged for a skinned mesh to hold every pose of its animation (D-140 item 6).
    box.a = Vec3(mesh.cullMin[0], mesh.cullMin[1], mesh.cullMin[2]);
    box.b = Vec3(mesh.cullMax[0], mesh.cullMax[1], mesh.cullMax[2]);
    if (box.empty()) {
        return;
    }
    // Frustum and fog-distance culling (view_cull.h): an entity with EntityFX 8 on it or on any of its surfaces, or one
    // drawn without depth (EntityOrder), is culled by the camera range only.
    scene::CullTarget target;
    target.depthTested = item.order == 0;
    target.noFog = ((item.brush.fx | mesh.fxUnion) & scene::kFxNoFog) != 0;
    const scene::CullResult seen = view.TestModel(item.tform, box, target);
    if (seen != scene::CullResult::Visible) {
        CountCulled(seen);
        return;
    }
    ++stats->itemsDrawn;

    // The queues: surfaces in order are enqueued; a queue is drawn from its back (model.cpp:122-129).
    const unsigned surfaceCount = static_cast<unsigned>(mesh.surfaces.size());
    const unsigned firstUnit = unitCount;
    for (unsigned s = 0; s < surfaceCount; ++s) {
        const BrushData combined = scene::CombineBrushes(SurfaceBrush(mesh.surfaces[s]), item.brush);
        if (scene::EffectiveBlend(combined) != scene::kBlendReplace) {
            if (unitCount >= kMaxPendingUnits) {
                ++stats->surfacesSkipped;
                continue;
            }
            units[unitCount++] = {static_cast<unsigned short>(itemIndex), static_cast<unsigned short>(s)};
            ++stats->transparentQueued;
        }
    }
    for (unsigned s = surfaceCount; s-- > 0;) {
        const MeshSurface &surface = mesh.surfaces[s];
        if (surface.vertexBuffer == 0) {
            continue;
        }
        const BrushData combined = scene::CombineBrushes(SurfaceBrush(surface), item.brush);
        const int blendMode = scene::EffectiveBlend(combined);
        if (blendMode == scene::kBlendReplace) {
            if (!DrawUnit(item, combined, blendMode, &surface, nullptr)) {
                ++stats->surfacesSkipped;
            } else if (item.canvasText >= 0 && s == 0) { // the sign's text goes over the face it belongs to (D-138)
                DrawCanvasText(item, combined);
            }
        }
    }
    if (unitCount > firstUnit && pendingCount < scene::kMaxItems) {
        PendingModel &pm = pending[pendingCount++];
        pm.item = static_cast<unsigned short>(itemIndex);
        pm.first = static_cast<unsigned short>(firstUnit);
        pm.count = static_cast<unsigned short>(unitCount - firstUnit);
        pm.sprite = 0;
        pm.distance = camera.tform.v.distance(item.tform.v);
        pm.sequence = item.sequence;
    } else {
        unitCount = firstUnit; // no room to remember the model: its transparent surfaces are lost
    }
}

// World::flushTransparent (world.cpp:662-677): models far to near by the distance of their origin to the camera
// (TransComp, world.cpp:514-519), each model's transparent surfaces from the last to the first.
void SceneRenderer::Impl::FlushTransparent() {
    if (pendingCount == 0) {
        return;
    }
    std::sort(pending, pending + pendingCount, [](const PendingModel &a, const PendingModel &b) {
        if (a.distance != b.distance) {
            return a.distance > b.distance;
        }
        return a.sequence < b.sequence; // ties are unspecified in Blitz (priority_queue); D-135
    });
    for (unsigned i = 0; i < pendingCount; ++i) {
        const PendingModel &pm = pending[i];
        const DrawItem &item = snap->items[pm.item];
        for (unsigned u = pm.count; u-- > 0;) {
            const PendingUnit &unit = units[pm.first + u];
            if (unit.surface == kSpriteUnit) {
                if (!DrawUnit(item, item.brush, scene::EffectiveBlend(item.brush), nullptr, &spriteQuads[pm.sprite])) {
                    ++stats->surfacesSkipped;
                }
            } else {
                const MeshSurface &surface = item.mesh->surfaces[unit.surface];
                const BrushData combined = scene::CombineBrushes(SurfaceBrush(surface), item.brush);
                if (!DrawUnit(item, combined, scene::EffectiveBlend(combined), &surface, nullptr)) {
                    ++stats->surfacesSkipped;
                }
            }
        }
    }
    pendingCount = 0;
    unitCount = 0;
    spriteCount = 0;
}

// --- one camera (World::render( Camera*, Mirror* ), world.cpp:599-642)
// ----------------------------------------------------

void SceneRenderer::Impl::DrawCamera(const scene::CameraItem &cam) {
    const scene::CameraSettings &cs = cam.settings;
    if (cs.projMode == 0) { // camera.cpp:90
        return;
    }
    camera = cam;
    cameraFloor = core::CameraDepthFloor(cam.tform.v.y); // D-191
    nearRange = cs.nearRange;
    glViewport(0, 0, kWidth, kHeight);

    // Camera::beginRenderFrame (camera.cpp:89-103): clear with the colour packed like gxScene::clear
    // (gxscene.cpp:550-555).
    float clear[3];
    scene::UnpackRgb(scene::PackRgb(cs.clsColor[0], cs.clsColor[1], cs.clsColor[2]), clear);
    glClearColor(clear[0], clear[1], clear[2], 1.0f);
    GLbitfield flags = 0;
    if (cs.clsColorBuffer) {
        flags |= GL_COLOR_BUFFER_BIT;
    }
    if (cs.clsDepthBuffer) {
        flags |= GL_DEPTH_BUFFER_BIT;
        glDepthMask(GL_TRUE);
        zmode = -1;
    }
    if (flags != 0) {
        glClear(flags);
    }

    const scene::FrustumSize size = scene::RenderFrustumSize(cs);
    const Mat4 projection = scene::PerspectiveProjection(cs.nearRange, cs.farRange, size.w, size.h);
    // world.cpp:611 view = -cam_tform; its translation is applied to each model instead (RelativeModel, D-191).
    projectionRotation = core::Multiply(projection, core::RotationOnly(ToMat4(cam.tform.inverse())));
    view.Begin(cam.tform, cs, static_cast<int>(snap->cameraCount)); // RenderContext frustum, rendercontext.h:11

    scene::UnpackRgb(snap->ambient, ambientRgb);
    fogOn = cs.fogMode == scene::FogMode::Linear;
    scene::UnpackRgb(scene::PackRgb(cs.fogColor[0], cs.fogColor[1], cs.fogColor[2]), fogRgb);
    // D3D linear table fog: f = (end - d) / (end - start) (docs/ARCHITECTURE.md). start == end divides by zero there;
    // here the span is limited to 1e-6, a step at `end` (D-135, the behaviour of a real driver is not known).
    float span = cs.fogFar - cs.fogNear;
    if (std::fabs(span) < kMinFogSpan) {
        span = span < 0 ? -kMinFogSpan : kMinFogSpan;
    }
    fogParams[0] = cs.fogFar / span;
    fogParams[1] = 1.0f / span;

    // Split the models (world.cpp:555-567): order 0 in traversal order, the others by order.
    positiveCount = negativeCount = unorderedCount = 0;
    pendingCount = unitCount = spriteCount = 0;
    for (unsigned i = 0; i < snap->itemCount; ++i) {
        const int order = snap->items[i].order;
        if (order == 0) {
            unordered[unorderedCount++] = static_cast<unsigned short>(i);
        } else if (order > 0) {
            orderedPositive[positiveCount++] = static_cast<unsigned short>(i);
        } else {
            orderedNegative[negativeCount++] = static_cast<unsigned short>(i);
        }
    }
    // ord_que is a max-heap on the order (world.cpp:508-512, 569): highest first; ties by traversal order (D-135).
    const auto byOrder = [this](unsigned short a, unsigned short b) {
        const int oa = snap->items[a].order, ob = snap->items[b].order;
        return oa != ob ? oa > ob : snap->items[a].sequence < snap->items[b].sequence;
    };
    std::sort(orderedPositive, orderedPositive + positiveCount, byOrder);
    std::sort(orderedNegative, orderedNegative + negativeCount, byOrder);

    SetZMode(kZDisable); // world.cpp:618
    for (unsigned i = 0; i < positiveCount; ++i) {
        RenderItem(orderedPositive[i]);
        FlushTransparent();
    }
    SetZMode(kZNormal); // world.cpp:626
    for (unsigned i = 0; i < unorderedCount; ++i) {
        RenderItem(unordered[i]);
    }
    SetZMode(kZCmpOnly); // world.cpp:632
    FlushTransparent();
    SetZMode(kZDisable); // world.cpp:635
    for (unsigned i = 0; i < negativeCount; ++i) {
        RenderItem(orderedNegative[i]);
        FlushTransparent();
    }
}

// dreamfilter.bb:35-38 and the second camera's sprite: the history is drawn over the finished world with alpha = the
// power of the previous UpdateBlur, then, when UpdateBlur was called since the last frame, the picture is copied to the
// history and the new power is taken for the next frame. The copy is the last thing done on the scene target: the blit
// ends the scene of that framebuffer object, and vitaGL's scenes on a multisampled target are not continued after it.
void SceneRenderer::Impl::DrawBlurAndCopy(const scene::Snapshot &snap) {
    if (!snap.blurCreated || historyTexture == 0) {
        return;
    }
    const float lastPower = blurState.Power();
    if (blurState.TakeDrop(snap.blurDrops)) { // D-186: a new run (or a pause the debug menu ends); evidence for a flash
        log->Write(
            "SCENE: the blur history of the last picture is not drawn (its alpha was %.2f, copies since launch %u)\n",
            static_cast<double>(lastPower), static_cast<unsigned>(blurState.Copies()));
        log->Flush();
    }
    const float power = draw2d::BlurShaderPower(blurState.Power());
    if (power > 0.0f) { // alpha <= 0: the sprite is skipped (model.cpp:81)
        const shader_registry::Program &blur = shader_registry::Get(Id::FxBlur);
        if (blur.handle != 0) {
            SetZMode(kZDisable); // EntityOrder -100000 and fx 17 (dreamfilter.bb:27, 29): no depth, double sided
            SetBlend(scene::kBlendAlpha);
            SetCull(true);
            UseProgram(blur.handle);
            // D-171: the pause screen samples the history bilinear and `blurTexelOffset` of a texel up and to the left of
            // the pixel centre. Blitz3D's D3D7 sprite is half a texel off (the viewport maps screen pixel i to texel
            // coordinate i, the edge between two texels; no half-pixel correction, gxscene.cpp setViewport /
            // setPerspProj), which on the Vita smeared the whole picture far more than the PC's "a little bit" (the
            // owner, 2026-12-14); the offset is therefore a fraction (PauseBlur::kTexelOffset). Each pass then mixes in
            // that fraction of the neighbour texel and moves the picture that fraction of a pixel down and to the right.
            // Everywhere else the sampling is exact (NEAREST, no offset), as proven on the Vita; the texture's v axis
            // runs bottom-up (kSceneUvMap), so "up" is +v.
            const float texelOffset = snap.blurTexelOffset;
            const bool offsetSampling = texelOffset != 0.0f; // "sampled with an offset": the filter is LINEAR
            const float du = -texelOffset / static_cast<float>(kWidth);
            const float dv = texelOffset / static_cast<float>(kHeight);
            glUniform4f(blur.uniform[kBUvMap], kSceneUvMap[0], kSceneUvMap[1], kSceneUvMap[2] + du, kSceneUvMap[3] + dv);
            glUniform1i(blur.uniform[kBTex0], 0);
            glUniform1f(blur.uniform[kBPower], power);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, historyTexture);
            if (offsetSampling != historyLinear) {
                const GLint filter = offsetSampling ? GL_LINEAR : GL_NEAREST;
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
                historyLinear = offsetSampling;
            }
            glBindBuffer(GL_ARRAY_BUFFER, quadBuffer);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
            glEnableVertexAttribArray(0);
            glDisableVertexAttribArray(1);
            glDisableVertexAttribArray(2);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            stats->blurDrawn = true;
        }
    }
    if (blurState.TakeUpdate(snap.blurUpdates, snap.blurPower)) {
        glBlitNamedFramebuffer(sceneFramebuffer, historyFramebuffer, 0, 0, kWidth, kHeight, 0, 0, kWidth, kHeight,
                               GL_COLOR_BUFFER_BIT, GL_NEAREST);
        stats->historyCopied = true;
    }
}

// --- the frame
// ------------------------------------------------------------------------------------------------------------

void SceneRenderer::DrawFrame(const scene::Snapshot &snapshot, const FrameHooks &hooks) {
    stats_ = FrameStats{};
    if (!ready_) {
        return;
    }
    Impl &d = *impl_;
    if (d.failed) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0.65f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        vglSwapBuffers(GL_FALSE);
        return;
    }
    if (d.reconfigPending || d.reconfiguring) {
        stats_.reconfiguring = true;
        StepReconfigure();
        return;
    }
    stats_.itemsDropped = snapshot.itemsDropped;
    d.snap = &snapshot;
    d.stats = &stats_;
    d.ResetState();

    if (d.memCheckPending && !d.memFrameStarted) {
        d.memFrameStarted = true;
        d.memBeforeFrame = TakeMemorySnapshot(); // M7 step 7.3 (D-157): the window of the depth buffer vitaGL makes at the first scene
    }
    glBindFramebuffer(GL_FRAMEBUFFER, d.sceneFramebuffer);
    glViewport(0, 0, kWidth, kHeight); // after the bind: vitaGL's viewport depends on the target (misc.c)
    if (snapshot.cameraCount == 0) {
        glDepthMask(GL_TRUE);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    // world.cpp:575-587: the camera with the highest order first (cam_que, OrderComp).
    unsigned cameraOrder[scene::kMaxCameras];
    for (unsigned i = 0; i < snapshot.cameraCount; ++i) {
        cameraOrder[i] = i;
    }
    std::sort(cameraOrder, cameraOrder + snapshot.cameraCount, [&snapshot](unsigned a, unsigned b) {
        const scene::CameraItem &ca = snapshot.cameras[a], &cb = snapshot.cameras[b];
        return ca.order != cb.order ? ca.order > cb.order : ca.sequence < cb.sequence;
    });
    for (unsigned i = 0; i < snapshot.cameraCount; ++i) {
        d.DrawCamera(snapshot.cameras[cameraOrder[i]]);
    }
    if (hooks.afterWorld != nullptr) {
        hooks.afterWorld(hooks.user);
    }
    d.DrawBlurAndCopy(snapshot);

    // post_final: the scene texture to the display, with the display gamma (plan 8, item 8; 1.0 is the identity).
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kWidth, kHeight);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    const shader_registry::Program &post = shader_registry::Get(Id::PostFinal);
    glUseProgram(post.handle);
    glUniform4f(post.uniform[kPUvMap], kSceneUvMap[0], kSceneUvMap[1], kSceneUvMap[2], kSceneUvMap[3]);
    glUniform1i(post.uniform[kPTex0], 0);
    glUniform1f(post.uniform[kPInvGamma], draw2d::InverseGamma(gamma_));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, d.sceneTexture);
    glBindBuffer(GL_ARRAY_BUFFER, d.quadBuffer);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (hooks.overlay != nullptr) {
        hooks.overlay(hooks.user);
    }
    const std::uint64_t swapFrom = platform::MonotonicMicros();
    vglSwapBuffers(GL_FALSE);
    stats_.swapMicros = static_cast<std::uint32_t>(platform::MonotonicMicros() - swapFrom);
    if (d.memCheckPending) {
        d.FinishTargetCheck(samples_);
    }
}

// M6 step 6.1: the 2D layer alone. See scene_renderer.h.
void SceneRenderer::DrawOverlayFrame(const FrameHooks &hooks) {
    stats_ = FrameStats{};
    if (!ready_) {
        return;
    }
    Impl &d = *impl_;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kWidth, kHeight);
    if (d.failed) {
        glClearColor(0.65f, 0.0f, 0.0f, 1.0f); // as DrawFrame: a failed renderer is red (D-015: no fallback)
    } else {
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT);
    if (hooks.overlay != nullptr && !d.failed) {
        hooks.overlay(hooks.user);
    }
    vglSwapBuffers(GL_FALSE);
}

} // namespace render
