#include "debug/render_test.h"

#include "engine/render/font.h"
#include "engine/render/painter.h"
#include "engine/scene/brush.h"
#include "platform/runtime.h"

#include <cmath>
#include <cstdio>

namespace debug {

namespace {

using scene::EntityId;
using scene::kNoEntity;
using scene::kNoTexture;
using scene::TextureId;

// --- values of the original that the presets use (game.bb line numbers; AGENTS.md: mark the origin)
// ------------------- options.ini brightness = 80 (reference/original/scp087b-ee-v4.1/options.ini:6), clamped by
// game.bb:46.
constexpr float kBrightness = 80.0f;

// Start view: collider at (-2.5, ColliderDefaultY = -1.0, -0.5) (game.bb:435, 805), TurnEntity 0, -90, 0 (game.bb:806);
// the camera sits 0.58 above the collider (game.bb:1859) with the collider's yaw and user_camera_pitch 0 (game.bb:1853,
// 423; a Global is 0).
constexpr float kStartX = -2.5f, kStartY = -1.0f + 0.58f, kStartZ = -0.5f;
constexpr float kStartYaw = -90.0f, kStartPitch = 0.0f;
// The debug preset for endingScene (floor 200 at y = -400, game.bb:2742, 2043-2046): the centre of the mesh's bounding
// box (x -7..9.5, y -12..4, z -2..26). Not from game.bb: a place inside the mesh, looking down +Z.
constexpr float kEndingX = 1.25f, kEndingY = -400.0f - 4.0f, kEndingZ = 12.0f;

struct FogPreset {
    const char *name;
    float nearRange, farRange; // CameraFogRange
    float color;               // CameraFogColor r = g = b, 0..255
};
// game.bb:476-477 and 3166 (default, near 1, far 2.8, black), 3163 (wide), 4010 + 3998 (white ending fog),
// 881 (start == end).
constexpr FogPreset kFogPresets[] = {
    {"game 1..2.8 black (3166)", 1.0f, 2.8f, 0.0f},  {"wide 1..15 black (3163)", 1.0f, 15.0f, 0.0f},
    {"intro 1..6 black (872)", 1.0f, 6.0f, 0.0f},    {"white ending 0..4.8 (3998,4010)", 0.0f, 4.8f, 255.0f},
    {"start==end 0.1..0.1 (881)", 0.1f, 0.1f, 0.0f},
};
constexpr unsigned kFogPresetCount = sizeof(kFogPresets) / sizeof(kFogPresets[0]);

struct AmbientPreset {
    const char *name;
    float value; // AmbientLight r = g = b
};
constexpr float kDarkAmbient = (kBrightness - 50.0f > 10.0f) ? kBrightness - 50.0f : 10.0f; // game.bb:3167
constexpr AmbientPreset kAmbientPresets[] = {
    {"Brightness 80 (3171)", kBrightness},      {"Brightness+34 (486)", kBrightness + 34.0f},
    {"dark Max(B-50,10) (3167)", kDarkAmbient}, {"match flicker 0 (1116)", 0.0f},
    {"DEBUG 300 out of range", 300.0f},
};
constexpr unsigned kAmbientPresetCount = sizeof(kAmbientPresets) / sizeof(kAmbientPresets[0]);

constexpr float kZoomPresets[] = {1.0f, 1.5f, 2.0f}; // game.bb:1205 is 1 + |ZoomTimer / 3000|
constexpr unsigned kZoomPresetCount = sizeof(kZoomPresets) / sizeof(kZoomPresets[0]);
constexpr float kFarPresets[] = {10.0f, 20.0f, 5.0f}; // game.bb:474 (10) and 3997 (20)
constexpr unsigned kFarPresetCount = sizeof(kFarPresets) / sizeof(kFarPresets[0]);
constexpr float kNearRange = 0.001f; // game.bb:474

constexpr float kMoveSpeed = 0.03f; // metres per tick at full deflection
constexpr float kLookSpeed = 2.0f;  // degrees per tick at full deflection
constexpr float kVerticalSpeed = 0.025f;
constexpr float kRowSpinDegrees = 0.6f;

// The row: nine objects at x = kRowX in front of the start view, left to right as seen from it (Blitz is left handed:
// facing +X, +Z is to the left).
constexpr float kRowX = -0.9f, kRowY = -0.5f, kRowZ = -0.5f, kRowStep = 0.3f;
constexpr unsigned kRowCount = 9;
const char *const kRowNames[kRowCount] = {"alpha sprite", "add sprite",   "multiply cube", "fullbright", "nofog",
                                          "double-sided", "single-sided", "mirrored",      "untextured"};

constexpr unsigned kHudSeconds = 1; // boot.log statistics interval

float Deadzone(float v) {
    constexpr float kDead = 0.2f;
    const float a = v < 0 ? -v : v;
    if (a <= kDead) {
        return 0.0f;
    }
    const float scaled = (a - kDead) / (1.0f - kDead);
    return v < 0 ? -scaled : scaled;
}

} // namespace

struct RenderTest::Impl {
    platform::Log *log = nullptr;
    const render::ResourceSet *resources = nullptr;
    std::unique_ptr<scene::Scene> scene;
    scene::SnapshotExchange exchange;
    scene::TripleBuffer<HudState> hud;
    LogQueue logQueue;
    render::SceneRenderer renderer;
    render::Mesh cube;
    bool cubeBuilt = false;
    const render::Font *font = nullptr;

    // entities
    EntityId camera = kNoEntity, vignette = kNoEntity;
    EntityId floorRoot = kNoEntity, endingRoot = kNoEntity;
    EntityId spinning[kRowCount] = {};
    unsigned spinningCount = 0;

    // simulation-thread state
    float posX = kStartX, posY = kStartY, posZ = kStartZ;
    float yaw = kStartYaw, pitch = kStartPitch;
    unsigned fogIndex = 0, ambientIndex = 0, zoomIndex = 0, farIndex = 0;
    bool endingShown = false, vignetteShown = true, hudShown = true;
    std::uint32_t ticks = 0;

    // render-thread state
    std::uint64_t windowStartUs = 0, lastFrameUs = 0, windowFrames = 0, windowMaxUs = 0, windowSumUs = 0;
    HudState shownHud;

    ~Impl() {
        if (cubeBuilt) {
            render::DestroyMesh(cube);
        }
    }

    TextureId MakeTexture(const char *name, bool &ok) {
        const render::Texture *gpu = resources->FindTexture(name);
        if (gpu == nullptr) {
            log->Write("RENDER_TEST: FAIL texture %s is not in the loaded set\n", name);
            ok = false;
            return kNoTexture;
        }
        return scene->AddTexture(gpu, gpu->flags);
    }
    const render::Mesh *FindMesh(const char *name, bool &ok) {
        const render::Mesh *mesh = resources->FindMesh(name);
        if (mesh == nullptr) {
            log->Write("RENDER_TEST: FAIL mesh %s is not in the loaded set\n", name);
            ok = false;
        }
        return mesh;
    }

    void ApplyCamera() {
        scene->PositionEntity(camera, posX, posY, posZ);
        scene->RotateEntity(camera, pitch, yaw, 0.0f); // game.bb:1853
    }
    void ApplyFog() {
        const FogPreset &f = kFogPresets[fogIndex];
        scene->CameraFogMode(camera, 1); // game.bb:475
        scene->CameraFogRange(camera, f.nearRange, f.farRange);
        scene->CameraFogColor(camera, f.color, f.color, f.color);
    }
    void ApplyAmbient() {
        const float v = kAmbientPresets[ambientIndex].value;
        scene->AmbientLight(v, v, v);
    }
    void ApplyZoomAndRange() {
        scene->CameraZoom(camera, kZoomPresets[zoomIndex]);
        scene->CameraRange(camera, kNearRange, kFarPresets[farIndex]);
    }
    void ShowFloor() {
        if (endingShown) {
            scene->HideEntity(floorRoot);
            scene->ShowEntity(endingRoot);
        } else {
            scene->ShowEntity(floorRoot);
            scene->HideEntity(endingRoot);
        }
    }
    void StartView() {
        if (endingShown) {
            posX = kEndingX;
            posY = kEndingY;
            posZ = kEndingZ;
            yaw = 0.0f;
        } else {
            posX = kStartX;
            posY = kStartY;
            posZ = kStartZ;
            yaw = kStartYaw;
        }
        pitch = kStartPitch;
        ApplyCamera();
    }

    void BuildScene(bool &ok);
    void LogState(const char *what);
    static void OverlayThunk(void *user) { static_cast<Impl *>(user)->DrawOverlay(); }
    void DrawOverlay();
    void LogStats(std::uint64_t nowUs);
};

void RenderTest::Impl::BuildScene(bool &ok) {
    scene = std::make_unique<scene::Scene>();
    scene::Scene &s = *scene;

    const render::Mesh *map0 = FindMesh("gfx/map0.x.m", ok);
    const render::Mesh *map1 = FindMesh("gfx/map1.x.m", ok);
    const render::Mesh *ending = FindMesh("gfx/endingscene.b3d.m", ok);
    const char *cubeError = nullptr;
    if (!render::CreateCubeMesh(cube, cubeError)) {
        log->Write("RENDER_TEST: FAIL CreateCube: %s\n", cubeError != nullptr ? cubeError : "?");
        ok = false;
    } else {
        cubeBuilt = true;
    }
    const TextureId brick = MakeTexture("gfx/brickwall.jpg.t9", ok);
    const TextureId door = MakeTexture("gfx/map/door.jpg.t9", ok);
    const TextureId label = MakeTexture("gfx/map/label.jpg.t9", ok);
    const TextureId fog = MakeTexture("gfx/fog.jpg.t9", ok);
    const TextureId white = MakeTexture("gfx/white.jpg.t9", ok);
    font = resources->FindFont("gfx/courier.ttf.f18");
    if (font == nullptr) {
        log->Write("RENDER_TEST: FAIL font gfx/courier.ttf.f18 is not in the loaded set\n");
        ok = false;
    }
    if (!ok) {
        return;
    }

    // Camera (game.bb:473-477): CreateCamera, CameraRange 0.001 10, CameraFogMode 1, CameraFogRange 1 2.5, black.
    camera = s.CreateCamera();

    // The two floors of CreateFloor (game.bb:2040-2047): even floors at (0, -2n, 0), odd ones turned 180 degrees at
    // (8, -2n, -7). Floor 0 and floor 1 only; the rest of the level is M4.
    floorRoot = s.CreatePivot();
    const EntityId floor0 = s.CreateModel(map0, floorRoot);
    s.PositionEntity(floor0, 0.0f, -0.0f * 2.0f, 0.0f);
    const EntityId floor1 = s.CreateModel(map1, floorRoot);
    s.TurnEntity(floor1, 0.0f, 180.0f, 0.0f);
    s.PositionEntity(floor1, 8.0f, -1.0f * 2.0f, -7.0f);

    // Door and label cubes (game.bb:2271-2285).
    const EntityId doorEntity = s.CreateModel(&cube, floorRoot);
    s.ScaleEntity(doorEntity, 0.5f, 1.0f, 0.5f);
    s.PositionEntity(doorEntity, -3.5f, -1.0f, -0.5f);
    s.EntityTexture(doorEntity, door);
    const EntityId labelEntity = s.CreateModel(&cube, floorRoot);
    s.ScaleEntity(labelEntity, 0.35f, 0.35f, 0.35f);
    s.PositionEntity(labelEntity, 0.34f, -0.7f, -1.49f);
    s.EntityTexture(labelEntity, label);

    // The test row (not from game.bb; every entity command is one the game uses).
    const EntityId row = s.CreatePivot(floorRoot);
    s.PositionEntity(row, kRowX, kRowY, kRowZ);
    auto slot = [&](unsigned i) { return (4.0f - static_cast<float>(i)) * kRowStep; };
    auto makeCube = [&](unsigned i, TextureId texture) {
        const EntityId e = s.CreateModel(&cube, row);
        s.ScaleEntity(e, 0.1f, 0.1f, 0.1f);
        s.PositionEntity(e, 0.0f, 0.0f, slot(i));
        if (texture != kNoTexture) {
            s.EntityTexture(e, texture);
        }
        spinning[spinningCount++] = e;
        return e;
    };
    auto makeSprite = [&](unsigned i, TextureId texture) {
        const EntityId e = s.CreateSprite(row);
        s.ScaleSprite(e, 0.12f, 0.12f);
        s.PositionEntity(e, 0.0f, 0.0f, slot(i));
        s.EntityTexture(e, texture);
        return e;
    };
    {
        const EntityId e = makeSprite(0, brick); // alpha: EntityAlpha 0.5 (a sprite is fullbright, EntityFX 1)
        s.EntityAlpha(e, 0.5f);
    }
    {
        const EntityId e = makeSprite(1, white); // additive: EntityBlend 3
        s.EntityBlend(e, 3);
        s.EntityColor(e, 255.0f, 80.0f, 40.0f);
    }
    {
        const EntityId e = makeCube(2, door); // multiply: EntityBlend 2
        s.EntityBlend(e, 2);
    }
    {
        const EntityId e = makeCube(3, brick); // full-bright: EntityFX 1
        s.EntityFX(e, scene::kFxFullbright);
    }
    {
        const EntityId e = makeCube(4, brick); // no fog: EntityFX 8
        s.EntityFX(e, scene::kFxNoFog);
    }
    {
        const EntityId e = makeCube(5, brick); // double-sided with alpha: EntityFX 16
        s.EntityFX(e, scene::kFxDoubleSided);
        s.EntityAlpha(e, 0.6f);
    }
    {
        const EntityId e = makeCube(6, brick); // the same cube, single-sided
        s.EntityAlpha(e, 0.6f);
    }
    {
        const EntityId e = makeCube(7, brick); // mirrored scale: no flip in Blitz (only Mirror flips)
        s.ScaleEntity(e, -0.1f, 0.1f, 0.1f);
    }
    {
        const EntityId e = makeCube(8, kNoTexture); // untextured: EntityColor
        s.EntityColor(e, 255.0f, 0.0f, 0.0f);
    }

    // endingScene as floor 200 (game.bb:2742, 2043): y = -400, even floor.
    endingRoot = s.CreatePivot();
    const EntityId endingMesh = s.CreateModel(ending, endingRoot);
    s.PositionEntity(endingMesh, 0.0f, -200.0f * 2.0f, 0.0f);

    // Vignette (game.bb:663-668): a sprite of the camera, multiply blend, order -1000, 1 in front of it. The original's
    // 800 x 600 gives ScaleSprite(Max(800/1240, 1), Max(600/960*0.8, 0.8)) = (1, 0.8). DEVIATION(D-135): the x scale
    // is widened by the display's wider aspect ratio (960/544 over 800/600) so the vignette still reaches the sides.
    vignette = s.CreateSprite(camera);
    s.ScaleSprite(vignette, 1.0f * ((960.0f / 544.0f) / (800.0f / 600.0f)), 0.8f);
    s.EntityTexture(vignette, fog);
    s.EntityBlend(vignette, 2);
    s.EntityOrder(vignette, -1000);
    s.MoveEntity(vignette, 0.0f, 0.0f, 1.0f);

    s.CameraFogMode(camera, 1);
    ApplyZoomAndRange();
    ApplyFog();
    ApplyAmbient();
    ShowFloor();
    ApplyCamera();
}

void RenderTest::Impl::LogState(const char *what) {
    const unsigned packed = scene->Ambient();
    logQueue.Push("RENDER_TEST: %s pos=%.3f,%.3f,%.3f yaw=%.2f pitch=%.2f scene=%s fog=\"%s\" ambient=\"%s\" "
                  "packed=0x%08X zoom=%.2f far=%.1f vignette=%d",
                  what, static_cast<double>(posX), static_cast<double>(posY), static_cast<double>(posZ),
                  static_cast<double>(yaw), static_cast<double>(pitch), endingShown ? "endingScene" : "floor0",
                  kFogPresets[fogIndex].name, kAmbientPresets[ambientIndex].name, packed,
                  static_cast<double>(kZoomPresets[zoomIndex]), static_cast<double>(kFarPresets[farIndex]),
                  vignetteShown ? 1 : 0);
}

RenderTest::RenderTest() : impl_(std::make_unique<Impl>()) {}
RenderTest::~RenderTest() = default;

bool RenderTest::Init(const render::ResourceSet &resources, platform::Log &log, int msaaSamples) {
    Impl &d = *impl_;
    d.log = &log;
    d.resources = &resources;
    bool ok = true;
    if (!d.renderer.Init(msaaSamples, log)) {
        log.Write("RENDER_TEST: FAIL the scene renderer did not initialise\n");
        log.Flush();
        return false;
    }
    d.BuildScene(ok);
    if (!ok) {
        log.Flush();
        return false;
    }
    // First snapshot, so that the first frame already has a scene; the simulation thread takes over the scene after
    // this function returns (the caller hands over with a release store).
    d.scene->Publish(d.exchange.Back());
    d.exchange.Publish();
    d.hud.Publish();
    log.Write("RENDER_TEST: init ok entities=%d msaa=%d items_in_first_snapshot=%u cameras=%u\n",
              d.scene->EntityCount(), d.renderer.Samples(), d.exchange.Front().itemCount,
              d.exchange.Front().cameraCount);
    log.Write("RENDER_TEST: start view pos=%.3f,%.3f,%.3f yaw=%.1f pitch=%.1f (game.bb:805-806, 1853, 1859) "
              "fog=1..2.8 black (3166) ambient=Brightness %.0f (3171) range=%.3f..%.1f (474) zoom=1\n",
              static_cast<double>(kStartX), static_cast<double>(kStartY), static_cast<double>(kStartZ),
              static_cast<double>(kStartYaw), static_cast<double>(kStartPitch), static_cast<double>(kBrightness),
              static_cast<double>(kNearRange), static_cast<double>(kFarPresets[0]));
    log.Flush();
    ready_ = true;
    return true;
}

void RenderTest::Tick(const TestInput &in) {
    Impl &d = *impl_;
    if (!ready_) {
        return;
    }
    ++d.ticks;
    bool changed = false;
    const char *what = nullptr;
    if ((in.pressed & kButtonCross) != 0) {
        d.fogIndex = (d.fogIndex + 1) % kFogPresetCount;
        d.ApplyFog();
        what = "fog";
        changed = true;
    }
    if ((in.pressed & kButtonCircle) != 0) {
        d.ambientIndex = (d.ambientIndex + 1) % kAmbientPresetCount;
        d.ApplyAmbient();
        what = "ambient";
        changed = true;
    }
    if ((in.pressed & kButtonTriangle) != 0) {
        d.StartView();
        what = "start view";
        changed = true;
    }
    if ((in.pressed & kButtonSquare) != 0) {
        d.endingShown = !d.endingShown;
        d.ShowFloor();
        d.StartView();
        what = "scene";
        changed = true;
    }
    if ((in.pressed & kButtonUp) != 0) {
        d.vignetteShown = !d.vignetteShown;
        if (d.vignetteShown) {
            d.scene->ShowEntity(d.vignette);
        } else {
            d.scene->HideEntity(d.vignette);
        }
        what = "vignette";
        changed = true;
    }
    if ((in.pressed & kButtonDown) != 0) {
        d.zoomIndex = (d.zoomIndex + 1) % kZoomPresetCount;
        d.ApplyZoomAndRange();
        what = "zoom";
        changed = true;
    }
    if ((in.pressed & (kButtonLeft | kButtonRight)) != 0) {
        d.farIndex = (d.farIndex + ((in.pressed & kButtonRight) != 0 ? 1 : kFarPresetCount - 1)) % kFarPresetCount;
        d.ApplyZoomAndRange();
        what = "camera range";
        changed = true;
    }
    if ((in.pressed & kButtonSelect) != 0) {
        d.hudShown = !d.hudShown;
        what = "overlay";
        changed = true;
    }

    // Free camera: the sticks, L / R. The camera is a scene entity moved with MoveEntity as game.bb moves its camera
    // (game.bb:1859-1860) and rotated with RotateEntity (game.bb:1853).
    const float strafe = Deadzone(in.moveX) * kMoveSpeed;
    const float forward = -Deadzone(in.moveY) * kMoveSpeed;
    const float up = ((in.rHeld ? 1.0f : 0.0f) - (in.lHeld ? 1.0f : 0.0f)) * kVerticalSpeed;
    d.yaw -= Deadzone(in.lookX) * kLookSpeed;
    d.pitch += Deadzone(in.lookY) * kLookSpeed;
    if (d.pitch > 89.0f) {
        d.pitch = 89.0f;
    }
    if (d.pitch < -89.0f) {
        d.pitch = -89.0f;
    }
    if (d.yaw > 180.0f) {
        d.yaw -= 360.0f;
    }
    if (d.yaw < -180.0f) {
        d.yaw += 360.0f;
    }
    d.scene->RotateEntity(d.camera, d.pitch, d.yaw, 0.0f);
    if (strafe != 0.0f || forward != 0.0f || up != 0.0f) {
        d.scene->MoveEntity(d.camera, strafe, up, forward);
        d.posX = d.scene->EntityX(d.camera);
        d.posY = d.scene->EntityY(d.camera);
        d.posZ = d.scene->EntityZ(d.camera);
    }
    for (unsigned i = 0; i < d.spinningCount; ++i) {
        d.scene->TurnEntity(d.spinning[i], 0.0f, kRowSpinDegrees, 0.0f);
    }
    if (changed) {
        d.LogState(what);
    }
}

void RenderTest::Publish() {
    Impl &d = *impl_;
    if (!ready_) {
        return;
    }
    d.scene->Publish(d.exchange.Back());
    d.exchange.Publish();
    HudState &h = d.hud.Back();
    h.pos[0] = d.posX;
    h.pos[1] = d.posY;
    h.pos[2] = d.posZ;
    h.yaw = d.yaw;
    h.pitch = d.pitch;
    h.zoom = kZoomPresets[d.zoomIndex];
    h.nearRange = kNearRange;
    h.farRange = kFarPresets[d.farIndex];
    h.fog = kFogPresets[d.fogIndex].name;
    h.ambient = kAmbientPresets[d.ambientIndex].name;
    h.scene = d.endingShown ? "endingScene (floor 200)" : "floor 0 + floor 1";
    h.ambientPacked = d.scene->Ambient();
    h.vignette = d.vignetteShown;
    h.visible = d.hudShown;
    h.ticks = d.ticks;
    d.hud.Publish();
}

void RenderTest::Impl::DrawOverlay() {
    if (!shownHud.visible || font == nullptr) {
        return;
    }
    painter::Begin2d();
    const render::FrameStats &st = renderer.Stats();
    const painter::Color white{1.0f, 1.0f, 1.0f, 1.0f};
    const painter::Color yellow{1.0f, 0.9f, 0.3f, 1.0f};
    char line[192];
    int y = 6;
    const int step = font->Height() + 2;
    auto put = [&](const painter::Color &color) {
        painter::DrawText(*font, line, 8, y, color);
        y += step;
    };
    std::snprintf(line, sizeof line, "pos %.2f %.2f %.2f  yaw %.1f pitch %.1f  zoom %.1f range %.3f..%.0f",
                  static_cast<double>(shownHud.pos[0]), static_cast<double>(shownHud.pos[1]),
                  static_cast<double>(shownHud.pos[2]), static_cast<double>(shownHud.yaw),
                  static_cast<double>(shownHud.pitch), static_cast<double>(shownHud.zoom),
                  static_cast<double>(shownHud.nearRange), static_cast<double>(shownHud.farRange));
    put(white);
    std::snprintf(line, sizeof line, "scene %s  vignette %s", shownHud.scene, shownHud.vignette ? "on" : "off");
    put(white);
    std::snprintf(line, sizeof line, "fog (X) %s", shownHud.fog);
    put(yellow);
    std::snprintf(line, sizeof line, "ambient (O) %s  packed 0x%08X", shownHud.ambient, shownHud.ambientPacked);
    put(yellow);
    std::snprintf(line, sizeof line, "draws %u tris %u drawn %u culled %u skipped %u transparent %u", st.drawCalls,
                  st.triangles, st.itemsDrawn, st.itemsCulled, st.surfacesSkipped, st.transparentQueued);
    put(white);
    // The test row, left to right from the start view.
    int x = 8;
    painter::DrawText(*font, "row L>R:", x, y, white);
    x += font->StringWidth("row L>R: ", 9);
    for (unsigned i = 0; i < kRowCount; ++i) {
        std::snprintf(line, sizeof line, "%u %s  ", i + 1, kRowNames[i]);
        x += painter::DrawText(*font, line, x, y, white);
        if (x > 700 && i + 1 < kRowCount) {
            x = 8;
            y += step;
        }
    }
    y += step;
    std::snprintf(line, sizeof line,
                  "X fog  O ambient  /\\ start view  [] scene  Up vignette  Down zoom  L/R range  "
                  "Select overlay");
    painter::DrawText(*font, line, 8, painter::kScreenHeight - step - 4, white);
}

void RenderTest::Impl::LogStats(std::uint64_t nowUs) {
    if (windowFrames == 0) {
        return;
    }
    const render::FrameStats &st = renderer.Stats();
    const double avgMs = static_cast<double>(windowSumUs) / static_cast<double>(windowFrames) / 1000.0;
    const double seconds = static_cast<double>(nowUs - windowStartUs) / 1000000.0;
    log->Write("RENDER_TEST: stats fps=%.1f frame_ms_avg=%.2f frame_ms_max=%.2f draws=%u tris=%u drawn=%u culled=%u "
               "skipped=%u transparent=%u dropped=%u msaa=%d log_dropped=%u\n",
               static_cast<double>(windowFrames) / seconds, avgMs, static_cast<double>(windowMaxUs) / 1000.0,
               st.drawCalls, st.triangles, st.itemsDrawn, st.itemsCulled, st.surfacesSkipped, st.transparentQueued,
               st.itemsDropped, renderer.Samples(), logQueue.Dropped());
    log->Flush();
}

void RenderTest::Frame() {
    Impl &d = *impl_;
    if (!ready_) {
        return;
    }
    char line[LogQueue::kLineBytes];
    while (d.logQueue.Pop(line)) {
        d.log->Write("%s\n", line);
    }
    d.exchange.Acquire();
    if (d.hud.Acquire()) {
        d.shownHud = d.hud.Front();
    }
    render::FrameHooks hooks;
    hooks.overlay = &Impl::OverlayThunk;
    hooks.user = &d;
    d.renderer.DrawFrame(d.exchange.Front(), hooks);

    const std::uint64_t now = platform::MonotonicMicros();
    if (d.lastFrameUs != 0) {
        const std::uint64_t frameUs = now - d.lastFrameUs;
        ++d.windowFrames;
        d.windowSumUs += frameUs;
        if (frameUs > d.windowMaxUs) {
            d.windowMaxUs = frameUs;
        }
    }
    d.lastFrameUs = now;
    if (d.windowStartUs == 0) {
        d.windowStartUs = now;
    } else if (now - d.windowStartUs >= kHudSeconds * 1000000ull) {
        d.LogStats(now);
        d.windowStartUs = now;
        d.windowFrames = 0;
        d.windowSumUs = 0;
        d.windowMaxUs = 0;
    }
}

} // namespace debug
