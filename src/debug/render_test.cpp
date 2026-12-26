#include "debug/render_test.h"

#include "core/blitz_cube.h"
#include "debug/anim_view.h"
#include "debug/debug_combo.h"
#include "debug/debug_overlay.h"
#include "debug/fly_path.h"
#include "debug/test_layout.h"
#include "debug/walk_mode.h"
#include "engine/render/draw2d.h"
#include "engine/render/font.h"
#include "engine/render/gpu_memory.h"
#include "engine/render/memory_monitor.h"
#include "engine/render/painter.h"
#include "engine/render/render_profile.h"
#include "engine/scene/brush.h"
#include "engine/scene/view_cull.h"
#include "engine/scene/vignette.h"
#include "game/debug_events.h"
#include "game/events/event_debug.h"
#include "game/floor_placement.h"
#include "game/floor_sign.h"
#include "game/intro_assets.h"
#include "game/run.h"
#include "game/run_overlay.h"
#include "platform/io_watch.h"
#include "platform/runtime.h"
#include "platform/thread.h"

#include <atomic>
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
constexpr float kCameraAboveCollider = 0.58f;
constexpr float kStartX = -2.5f, kStartY = -1.0f + kCameraAboveCollider, kStartZ = -0.5f;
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
    {"game 1..2.8 black (3166)", 1.0f, 2.8f, 0.0f},
    {"wide 1..15 black (3163)", 1.0f, 15.0f, 0.0f},
    {"intro 1..6 black (872)", 1.0f, 6.0f, 0.0f},
    {"white ending 0..4.8 (3998,4010)", 0.0f, 4.8f, 255.0f},
    {"start==end 0.1..0.1 (881)", 0.1f, 0.1f, 0.0f},
    // DEBUG (sign view, M3 step 3.6): the white fog of the ending with a wide range, to see a sign in white fog from
    // afar.
    {"DEBUG white wide 0..15", 0.0f, 15.0f, 255.0f},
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

// Free camera (D-136: quick to cross floors; the walking speed of the original is 0.02 per tick). The left stick moves
// up to kMoveMax per tick with a squared response, so a half deflection is 0.03 (1.8 units/s, the old 3.3 speed); L / R
// start at kVerticalMin and ramp to kVerticalMax over kVerticalRampTicks of holding: 0.2 per tick is 12 units/s, 6
// floors/s.
constexpr float kMoveMax = 0.12f;
constexpr float kVerticalMin = 0.025f, kVerticalMax = 0.2f;
constexpr unsigned kVerticalRampTicks = 90;
constexpr float kLookSpeed = 2.0f; // degrees per tick at full deflection
constexpr float kRowSpinDegrees = 0.6f;

// The row: nine objects at x = kRowX in front of the start view, left to right as seen from it (Blitz is left handed:
// facing +X, +Z is to the left).
constexpr float kRowX = -0.9f, kRowY = -0.5f, kRowZ = -0.5f, kRowStep = 0.3f;
constexpr unsigned kRowCount = 9;
const char *const kRowNames[kRowCount] = {"alpha sprite", "add sprite",   "multiply cube", "fullbright", "nofog",
                                          "double-sided", "single-sided", "mirrored",      "untextured"};

constexpr std::uint64_t kStatsIntervalUs = 1000000; // boot.log statistics interval
// OPEN_ITEMS A4: a gameplay frame that took this much longer than its vertical blanks is named in boot.log (a missed blank is
// 16.7 ms), at most one line in this time.
constexpr std::uint32_t kSlowFrameExtraUs = 12000;
constexpr std::uint64_t kSlowFrameEveryUs = 1000000;

// The debug seed presets of the run (M5 step 5.1): index 0 is the original's `SeedRnd MilliSecs()`, the others force a
// seed.
constexpr std::int32_t kSeedPresets[] = {0, 1, 2, 3, 12345, 87087, 20261203};
constexpr unsigned kSeedPresetCount = sizeof(kSeedPresets) / sizeof(kSeedPresets[0]);

// --- the sign view (M3 step 3.6; debug menu). DEBUG ONLY: the texts are not the game's (which text a floor shows,
// game.bb:2058-2096, is M5); they exercise the glyph layout: a number, one glyph, blanks inside, a trailing blank, a
// lone blank, ten characters (wider than the canvas), 4-5 characters of random looking ASCII 33..122 (Pretext
// has 32..122). Index 0 is the floor number + 1, as the original shows (game.bb:2107 draws the number of the floor).
constexpr const char *kSignTexts[] = {nullptr,      "!",     "662", "LEFT", "D AT ", "stop", "CA T ON", "pro l m",
                                      "b hin  y  ", "ifrfk", " ",   "2347", "r#Z8",  "Xy?7", "u!G["};
constexpr unsigned kSignTextCount = sizeof(kSignTexts) / sizeof(kSignTexts[0]);
// Floors of the 62-floor layout (debug/test_layout.h; 70/71, 100 and 139 do not exist in it): both parities, and the
// top.
constexpr int kSignViewFloors[] = {1, 2, 41, 59, 60};
constexpr unsigned kSignViewFloorCount = sizeof(kSignViewFloors) / sizeof(kSignViewFloors[0]);
constexpr float kSignDistMin = 0.25f, kSignDistMax = 9.0f, kSignDistStep = 0.25f, kSignDistStart = 1.0f;
constexpr float kSignWalkPerTick = 0.8f / 60.0f; // 0.8 units/s: from 0.25 to 9 in about 11 s
constexpr const char *kFaceNames[core::blitz_cube::kFaceCount] = {"-Z", "+X", "+Z",
                                                                  "-X", "+Y", "-Y"}; // blitz_cube.h kNormals

// The text of the floor sign at start: the number, or one of the fixed strings on floors 3.. (index 1..).
unsigned InitialSignTextIndex(int floornum) {
    return floornum >= 3 && floornum < 3 + static_cast<int>(kSignTextCount) - 1 ? static_cast<unsigned>(floornum - 2)
                                                                                : 0;
}
// `buf` holds the number for index 0.
const char *SignTextFor(unsigned index, int floornum, char *buf, std::size_t size) {
    if (kSignTexts[index] != nullptr) {
        return kSignTexts[index];
    }
    std::snprintf(buf, size, "%d", floornum + 1);
    return buf;
}

// The sticks arrive with the fixed dead zone already applied (platform/stick.h, M5 step 5.1: one dead zone for the
// whole product, none of its own here).
float Deadzone(float v) {
    return v;
}

const char *FlyStateName(FlyState s) {
    switch (s) {
    case FlyState::Idle:
        return "idle";
    case FlyState::Running:
        return "running";
    case FlyState::Finished:
        return "finished";
    case FlyState::Cancelled:
        return "cancelled";
    }
    return "?";
}

// Sums of the render thread's per-frame numbers over a window (one second, or one fly-through run).
struct Accumulator {
    std::uint64_t frames = 0, sumUs = 0, maxUs = 0;
    std::uint64_t le17 = 0, le34 = 0, le51 = 0, over51 = 0; // frame time buckets (ms)
    std::uint64_t draws = 0, triangles = 0, itemsDrawn = 0, culledFrustum = 0, culledFog = 0;
    std::uint64_t floorsActive = 0, floorsDrawn = 0, floorsWindow = 0, floorsSpan = 0, floorsFrustum = 0, floorsFog = 0;
    std::uint64_t floorsReach = 0;
    std::uint64_t signsDrawn = 0, glyphQuads = 0;
    std::uint64_t skinnedDraws = 0, bonesUploaded = 0;
    std::uint64_t draws2d = 0;

    void Add(std::uint64_t frameUs, const render::FrameStats &st, const game::FloorStats &fl, unsigned frame2d) {
        ++frames;
        draws2d += frame2d;
        sumUs += frameUs;
        if (frameUs > maxUs) {
            maxUs = frameUs;
        }
        if (frameUs <= 17000) {
            ++le17;
        } else if (frameUs <= 34000) {
            ++le34;
        } else if (frameUs <= 51000) {
            ++le51;
        } else {
            ++over51;
        }
        draws += st.drawCalls;
        triangles += st.triangles;
        itemsDrawn += st.itemsDrawn;
        culledFrustum += st.culledFrustum;
        culledFog += st.culledFog;
        floorsActive += static_cast<unsigned>(fl.active);
        floorsDrawn += static_cast<unsigned>(fl.drawn);
        floorsWindow += static_cast<unsigned>(fl.windowHidden);
        floorsSpan += static_cast<unsigned>(fl.culledSpan);
        floorsFrustum += static_cast<unsigned>(fl.culledFrustum);
        floorsFog += static_cast<unsigned>(fl.culledFog);
        floorsReach += static_cast<unsigned>(fl.keptByReach);
        signsDrawn += st.canvasTextsDrawn;
        glyphQuads += st.glyphQuads;
        skinnedDraws += st.skinnedDraws;
        bonesUploaded += st.bonesUploaded;
    }
    double Avg(std::uint64_t sum) const {
        return frames != 0 ? static_cast<double>(sum) / static_cast<double>(frames) : 0.0;
    }
};

} // namespace

struct RenderTest::Impl : public Tools {
    platform::Log *log = nullptr;
    const render::ResourceSet *resources = nullptr;
    std::unique_ptr<scene::Scene> scene;
    scene::SnapshotExchange exchange;
    scene::TripleBuffer<HudState> hud;
    LogQueue logQueue;
    render::SceneRenderer renderer;
    OverlayTest overlay; // the 2D layer test page (debug menu), M3 step 3.5
    SoundTest sound;     // the engine audio test page (debug menu), M4 step 4.3
    audio::Engine *audioEngine = nullptr;
    render::Mesh cube;
    bool cubeBuilt = false;
    const render::Font *font = nullptr;
    const render::Font *signFont = nullptr; // gfx/pretext.ttf.f128 (the atlas of the sign glyphs)
    scene::TextureId signTexture = kNoTexture;

    // entities
    EntityId camera = kNoEntity, vignette = kNoEntity;
    EntityId spinning[kRowCount] = {};
    unsigned spinningCount = 0;
    game::FloorStack floors;
    std::unique_ptr<WalkMode>
        walk; // M4 step 4.1: the collision world and the walker (declared after `scene`: it uses it)
    std::unique_ptr<AnimView> animView; // M4 step 4.2 (debug menu)
    EntityId doorEntity = kNoEntity;
    scene::ViewCull view;
    FlyPath path;

    // M7 step 7.1 commit A (D-153 item 11): the debug scenes are built when they are first opened from the debug menu and freed when
    // debug mode is turned off; the normal game (menu, Play, run) builds none of them. Each flag is written by the render thread
    // (which owns vitaGL and runs the jobs) and read by the simulation thread after the job has finished (acquire on jobDone).
    //   sceneBuilt  the test scene: scene, cube, camera, the 62 test floors, the test row, vignette (first "Render test scene" on)
    //   walkBuilt   the collision world and the walker (first WALK view or animation view: the latter places its models with it)
    //   animBuilt   the animation view's models
    //   soundBuilt  the sound page's listener and emitters (first sound page)
    //   pageBuilt   the 2D test page's fonts, pictures and string tables (first 2D page)
    enum Job : int { kJobNone = 0, kJobScene, kJobWalk, kJobAnim, kJobSound, kJobPage, kJobFree };
    std::atomic<int> jobRequest{kJobNone};
    std::atomic<bool> jobDone{true};
    std::atomic<bool> jobOk{true};
    bool sceneBuilt = false, walkBuilt = false, animBuilt = false, soundBuilt = false, pageBuilt = false;
    platform::EnterButton enterButton = platform::EnterButton::Cross;

    // M5 step 5.1: the game's run and its 2D layer
    std::unique_ptr<game::Run> gameRun;
    game::RunOverlay runOverlay;
    bool runMode = false; // false: the render test is up
    // M6 step 6.1: the app's screen layer, and the run's request to end (the pause screen's quit, ...) which the app flow takes
    ScreenLayer layer;
    bool layerTakes = false; // render thread: this frame's layer fills the display
    bool quitToMenu = false; // simulation thread
    unsigned seedPreset = 0;
    // M5 step 5.1 console finding: the last pad seen and the INPUT log countdown (the log line is debug mode's, D-153).
    TestInput lastInput;
    bool lastMoving = false;
    int inputLogCountdown = 0;
    game::Section runSection = game::Section::Upper;

    // M6 step 6.3 (D-153): debug mode. `dbg` is written by the app flow (enabled, menuOpen, inWorld) and by the menu (overlays) on
    // the simulation thread; the host copies what the render thread needs into the HudState (DebugHud). The tick and counter
    // numbers are measured only while debug mode is on.
    DebugState dbg;
    DebugHud dbgHud;                   // the numbers of the simulation thread (published with the HUD)
    std::uint64_t tickUsSum = 0;       // microseconds of the ticks since the last second boundary
    std::uint32_t tickUsMax = 0, tickCount = 0;
    std::uint64_t tickWindowStartUs = 0;
    game::RunCounters counterPrev;     // the readings a second ago

    // simulation-thread state
    float posX = kStartX, posY = kStartY, posZ = kStartZ;
    float yaw = kStartYaw, pitch = kStartPitch;
    unsigned fogIndex = 0, ambientIndex = 0, zoomIndex = 0, farIndex = 0;
    bool endingShown = false;
    std::uint32_t ticks = 0;
    unsigned verticalHeld = 0;
    int playerFloor = 0;
    FlyState flyState = FlyState::Idle;
    std::uint32_t flyRun = 0;
    int flySpeed = 1, flyFloor = 0;
    float flyDistance = 0;
    // the sign view (debug menu): the camera stands in front of one face of one floor's sign
    bool signView = false, signWalk = false;
    unsigned signFloorIndex = 0, signFace = 0, signTextIndex = 0;
    float signDist = kSignDistStart;
    float savedPose[5] = {}; // x, y, z, yaw, pitch before the view
    char signTextBuf[16] = {};

    // simulation thread <-> render thread: the profile switch (D-136)
    std::atomic<int> clockRequest{-1};         // a platform::ClockProfile asked for by Start, taken by TakeClockRequest
    std::atomic<int> appliedProfile{0};        // the profile whose clocks are set
    std::atomic<float> playerGamma{1.0f};      // M6 step 6.5: the display gamma of the Settings (any thread writes)
    std::atomic<std::uint32_t> reconfigSeq{0}; // bumped by ClocksApplied: the render thread follows
    std::atomic<int> reconfigProfile{0};
    std::atomic<bool> switchBusy{false}; // from the Start press until the render side is done

    // render-thread state
    std::uint64_t windowStartUs = 0, lastFrameUs = 0;
    Accumulator second, run;
    unsigned painterDrawCalls = 0; // painter::DrawCalls() after the last frame
    bool runActive = false;
    // M7 step 7.3 (D-157): what the memory log watches in the HUD the render thread shows (MEM: points at a new Play's first gameplay
    // frame and at the two endings)
    bool memRunModeSeen = false, memNewPlay = false;
    int memSequence = 0;
    void ServiceMemoryLog();
    // OPEN_ITEMS A4 (render thread): what a slow gameplay frame was doing. The line goes to the deferred boot.log (D-187), so the
    // frame that writes it waits for no card.
    struct FrameTimes {
        std::uint64_t start = 0, draw = 0, drawn = 0, end = 0;
    };
    FrameTimes lastTimes;
    platform::FileAccessTotals lastAccesses;
    bool lastWasPlay = false;
    std::uint64_t slowLineUs = 0;
    unsigned slowUnsaid = 0;
    void NoteSlowFrame(const FrameTimes &times);
    std::uint32_t runId = 0;
    std::uint64_t runStartUs = 0;
    int runProfile = 0, runSpeed = 1;
    std::uint32_t seenReconfigSeq = 0;
    bool reconfigureStarted = false;
    HudState shownHud;
    DebugRenderNumbers renderNumbers; // M6 step 6.3: the last whole second of the render thread, for the debug overlay

    ~Impl() {
        overlay.Shutdown();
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
    // M7 7.1 commit A: the lazy debug scenes. Build*/FreeTestWorld run on the RENDER thread (vitaGL: the cube mesh, the page's pictures);
    // the simulation thread asks through Ensure*, which blocks until the job is done.
    bool BuildWalk();
    bool BuildAnim();
    bool BuildSound();
    bool BuildPage();
    void FreeTestWorld(const char *why);
    bool RunJob(Job job);
    void RunPendingJob(int job);
    void FreeDebugScenes();
    bool EnsureScene() { return sceneBuilt || RunJob(kJobScene); }
    bool EnsureWalk() { return walkBuilt || (EnsureScene() && RunJob(kJobWalk)); }
    bool EnsureAnim() { return animBuilt || (EnsureWalk() && RunJob(kJobAnim)); }
    bool EnsureSound() { return soundBuilt || (EnsureScene() && RunJob(kJobSound)); }
    bool EnsurePage() { return pageBuilt || (EnsureScene() && RunJob(kJobPage)); }
    bool WalkActive() const { return walkBuilt && walk->Active(); }
    bool AnimActive() const { return animBuilt && animView->Active(); }
    void LogState(const char *what);
    int SignFloor() const { return kSignViewFloors[signFloorIndex]; }
    const char *SignText() { return SignTextFor(signTextIndex, SignFloor(), signTextBuf, sizeof signTextBuf); }
    void EnterSignView();
    void LeaveSignView();
    void PlaceSignCamera();
    void LogSign(const char *what);
    void StepSignView(std::uint32_t pressed);
    void CullAndPublish();
    void StartFly(bool fast);
    void StopFly(FlyState end);
    void StepFly();
    void StepFreeCamera(const TestInput &in);
    void ToggleWalk();
    void StepWalk(const TestInput &in);
    void ToggleAnimView();
    // M5 step 5.1 (the run)
    bool BuildRun(bool &ok);
    void StartGameRun(const char *why);
    void EnterRunMode();
    void SwitchToTestMode();
    void LeaveViews();
    void NoteTickTime(std::uint64_t us);
    void FillDebugHud(DebugHud &out);
    void RenderNumbersSecond(std::uint64_t nowUs);
    void DrawDebugLayer();
    void DrawTestOverlay();
    void TickRun(const TestInput &in);

    // --- debug::Tools (M6 step 6.3, D-153): what the debug menu may ask for. Simulation thread.
    bool RunLive() const override { return gameRun != nullptr && gameRun->Ready() && !gameRun->Idle() && runMode; }
    bool TestMode() const override { return !runMode; }
    void DisableDebug() override;
    void FreezeRun(bool frozen) override {
        if (runMode && gameRun != nullptr && gameRun->Ready()) {
            gameRun->SetSuspended(frozen);
        }
    }
    game::DebugReply EnterTestMode() override;
    game::DebugReply LeaveTestMode() override;
    TestView View() const override;
    game::DebugReply SetView(TestView view) override;
    bool Noclip() const override { return gameRun != nullptr && gameRun->DebugNoclip(); }
    game::DebugReply SetNoclip(bool on) override;
    int PlayerFloor() const override { return gameRun != nullptr ? gameRun->PlayerFloor() : 0; }
    int FloorCount() const override { return game::kEndingSceneFloor; }
    game::DebugReply JumpToFloor(int floor) override;
    void Restart() override;
    void RestartThen(int section, const game::DebugRequest &then) override;
    int SeedCount() const override { return static_cast<int>(kSeedPresetCount); }
    const char *SeedName(int index) const override;
    int Seed() const override { return static_cast<int>(seedPreset); }
    void SetSeed(int index) override;
    int SectionCount() const override { return game::kSectionCount; }
    const char *SectionLabel(int index) const override {
        return game::SectionName(static_cast<game::Section>(index));
    }
    int Section() const override { return static_cast<int>(runSection); }
    void SetSection(int index) override;
    int EnemyPresetCount() const override { return game::Run::DebugEnemyPresetCount(); }
    const char *EnemyPresetName(int index) const override { return game::Run::DebugEnemyPresetNameAt(index); }
    int EnemyPreset() const override { return gameRun != nullptr ? gameRun->DebugEnemyPreset() : 0; }
    void SetEnemyPreset(int index) override;
    game::DebugReply SpawnEnemy() override;
    game::DebugReply KillPlayer() override;
    int EventCount() const override { return game::kDebugEventCount; }
    const char *EventName(int index) const override { return game::DebugEventAt(index).name; }
    int Event() const override { return gameRun != nullptr ? gameRun->DebugEventIndex() : 0; }
    void SetEvent(int index) override;
    game::DebugReply ForceEvent() override;
    int SetPieceCount() const override { return game::kEventPresetCount; }
    const char *SetPieceName(int index) const override { return game::EventPresetAt(index).name; }
    int SetPiece() const override { return gameRun != nullptr ? gameRun->DebugEventPreset() : 0; }
    void SetSetPiece(int index) override;
    game::DebugReply ForceSetPiece() override;
    game::DebugReply JumpToEnding(int which) override;
    game::DebugReply AdvanceEvent() override;
    game::DebugReply PlayIntro() override;
    bool PicturesRussian() const override { return gameRun != nullptr && gameRun->Russian(); }
    void SetPicturesRussian(bool russian) override;
    game::DebugReply SkipSequence() override;
    // D-186: what RestartThen waits to do after the new run's first tick
    game::DebugRequest pendingRequest;
    void CarryOutPending();
    void LogInput(const TestInput &in, const game::GameInput &gin);
    void PublishRunHud();
    static void RunLogThunk(void *user, const char *line) { static_cast<LogQueue *>(user)->Push("%s", line); }
    static void OverlayThunk(void *user) { static_cast<Impl *>(user)->DrawLayeredOverlay(); }
    void DrawLayeredOverlay(); // M6 step 6.1: the app's layer, then (if it does not fill the display) DrawOverlay
    void DrawOverlay();
    void LogSecond(std::uint64_t nowUs);
    void TrackRun(std::uint64_t nowUs);
    void FinishRun(std::uint64_t nowUs, const char *how);
    void FollowProfileSwitch();
};

void RenderTest::Impl::BuildScene(bool &ok) {
    const std::uint64_t startUs = platform::MonotonicMicros();
    // a fresh scene starts at the start view with the game's presets (the state of a freshly launched test scene)
    posX = kStartX;
    posY = kStartY;
    posZ = kStartZ;
    yaw = kStartYaw;
    pitch = kStartPitch;
    fogIndex = ambientIndex = zoomIndex = farIndex = 0;
    endingShown = false;
    verticalHeld = 0;
    playerFloor = 0;
    flyState = FlyState::Idle;
    flyDistance = 0;
    signView = signWalk = false;
    signFloorIndex = signFace = signTextIndex = 0;
    signDist = kSignDistStart;
    spinningCount = 0;
    scene = std::make_unique<scene::Scene>();
    scene::Scene &s = *scene;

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
    // The floor signs (M3 step 3.6): the shared sign.jpg texture with the flags of a never-mipmapped canvas, and the
    // Pretext atlas of the glyphs.
    {
        const render::Texture *signGpu = resources->FindTexture("gfx/sign.jpg.t9");
        signFont = resources->FindFont("gfx/pretext.ttf.f128");
        if (signGpu == nullptr || signFont == nullptr) {
            log->Write("RENDER_TEST: FAIL %s is not in the loaded set\n",
                       signGpu == nullptr ? "gfx/sign.jpg.t9" : "gfx/pretext.ttf.f128");
            ok = false;
        } else {
            signTexture = s.AddTexture(signGpu, game::kSignTextureFlags);
        }
    }
    if (!ok) {
        return;
    }
    {
        game::SignResources sr;
        sr.cube = &cube;
        sr.texture = signTexture;
        sr.font = signFont;
        floors.SetSignResources(sr, &signFont->view);
    }

    // Camera (game.bb:473-477): CreateCamera, CameraRange 0.001 10, CameraFogMode 1, CameraFogRange 1 2.8, black.
    camera = s.CreateCamera();

    // The door and the label cube of CreateMap (game.bb:2272-2287), then the floors of the test layout
    // (debug/test_layout.h) placed by CreateFloor (game.bb:2042-2054): floor 0..60 and the ending floor 200.
    const scene::ModelGeometry cubeGeometry = render::MeshGeometry(cube);
    doorEntity = game::CreateDoorAndLabel(s, &cube, cubeGeometry, door, label).door;
    int added = 0;
    auto addFloor = [&](int floornum) {
        const char *name = RoomForFloor(floornum);
        const render::Mesh *mesh = name != nullptr ? FindMesh(name, ok) : nullptr;
        if (mesh == nullptr) {
            return;
        }
        game::FloorRoom room;
        room.mesh = mesh;
        room.geometry = render::MeshGeometry(*mesh);
        room.bounds.a = core::b3d::Vec3(mesh->boundsMin[0], mesh->boundsMin[1], mesh->boundsMin[2]);
        room.bounds.b = core::b3d::Vec3(mesh->boundsMax[0], mesh->boundsMax[1], mesh->boundsMax[2]);
        room.noFog = (mesh->fxUnion & scene::kFxNoFog) != 0;
        char numberText[16];
        const char *signText = SignTextFor(InitialSignTextIndex(floornum), floornum, numberText, sizeof numberText);
        if (floors.AddFloor(s, room, floornum, signText)) {
            ++added;
        } else {
            log->Write("RENDER_TEST: FAIL floor %d was not added\n", floornum);
            ok = false;
        }
    };
    for (int n = 0; n <= kLayoutLastFloor; ++n) {
        addFloor(n);
    }
    addFloor(kEndingFloor);
    log->Write("RENDER_TEST: floors added=%d of %d (0..%d and %d)\n", added, kLayoutFloorCount, kLayoutLastFloor,
               kEndingFloor);
    if (!ok) {
        return;
    }

    // The test row (not from game.bb; every entity command is one the game uses), in front of the start view.
    const EntityId row = s.CreatePivot();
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

    // Vignette (game.bb:663-668, OB-003, widened for 16:9): the engine's helper.
    vignette = scene::CreateVignette(s, camera, fog);

    // dreamfilter.bb CreateBlurImage (game.bb:481): the scene side; the renderer's history is made in Init. The test
    // scene calls UpdateBlur(0) once so that the history is never drawn until a blur preset is chosen (the game calls
    // UpdateBlur(0.4) or more every frame).
    s.CreateBlurImage();
    s.UpdateBlur(0.0f);

    s.CameraFogMode(camera, 1);
    ApplyZoomAndRange();
    ApplyFog();
    ApplyAmbient();
    ApplyCamera();
    log->Write("DEBUG_SCENE: built the test scene (%d floors, %d entities) in %u ms\n", added, s.EntityCount(),
               static_cast<unsigned>((platform::MonotonicMicros() - startUs) / 1000));
}

// --- the lazy debug scenes (M7 step 7.1 commit A, D-153 item 11)

bool RenderTest::Impl::BuildWalk() {
    const std::uint64_t startUs = platform::MonotonicMicros();
    // The collision world and the walker (M4 step 4.1); the collision table of game.bb:644-652.
    walk = std::make_unique<WalkMode>(*scene);
    bool ok = walk->Init(camera, doorEntity, *log);
    for (int n = 0; n <= kLayoutLastFloor; ++n) {
        walk->MarkFloor(floors.EntityOf(n)); // picks see the floors the window hides (D-139 item 6, step 4.1b)
    }
    walkBuilt = ok;
    log->Write("DEBUG_SCENE: built the WALK collision world %s in %u ms\n", ok ? "ok" : "FAILED",
               static_cast<unsigned>((platform::MonotonicMicros() - startUs) / 1000));
    return ok;
}

bool RenderTest::Impl::BuildAnim() {
    const std::uint64_t startUs = platform::MonotonicMicros();
    bool ok = true;
    // The animation view (M4 step 4.2): the five textures of CreateEnemy (game.bb:625-629), mental.b3d and spider.x.
    TextureId enemyTextures[5];
    const char *const names[5] = {"gfx/npc/mental.jpg.t9", "gfx/npc/173.jpg.t9", "gfx/npc/eyekiller.jpg.t9",
                                  "gfx/npc/clothwander.jpg.t9", "gfx/npc/unknown.jpg.t9"};
    for (unsigned i = 0; i < 5; ++i) {
        enemyTextures[i] = MakeTexture(names[i], ok);
    }
    const render::Mesh *mental = FindMesh("gfx/npc/mental.b3d.h", ok);
    const render::Mesh *spiderMesh = FindMesh("gfx/map/spider.x.h", ok);
    animView = std::make_unique<AnimView>(*scene);
    if (!animView->Init(mental, spiderMesh, enemyTextures, *log)) {
        ok = false;
    }
    // M6 step 6.3: the view places its models with the walker's picks (it has the collision world)
    FloorProbe probe;
    probe.user = walk.get();
    probe.floorBelow = [](void *user, float x, float fromY, float z, float drop, float &hitY) {
        return static_cast<WalkMode *>(user)->FloorBelow(x, fromY, z, drop, hitY);
    };
    probe.wallAhead = [](void *user, float x, float y, float z, float dx, float dz, float maxDist) {
        return static_cast<WalkMode *>(user)->WallAhead(x, y, z, dx, dz, maxDist);
    };
    animView->SetProbe(probe);
    animBuilt = ok;
    log->Write("DEBUG_SCENE: built the animation view %s in %u ms\n", ok ? "ok" : "FAILED",
               static_cast<unsigned>((platform::MonotonicMicros() - startUs) / 1000));
    return ok;
}

bool RenderTest::Impl::BuildSound() {
    const bool ok = sound.Init(audioEngine, *scene, camera, *log); // M4 step 4.3: the listener and the sound page
    soundBuilt = ok;
    log->Write("DEBUG_SCENE: built the sound page %s\n", ok ? "ok" : "FAILED");
    return ok;
}

bool RenderTest::Impl::BuildPage() {
    const bool ok = overlay.Init(*resources, enterButton, *log); // the 2D test page's pictures and string tables
    pageBuilt = ok;
    log->Write("DEBUG_SCENE: built the 2D test page %s\n", ok ? "ok" : "FAILED");
    return ok;
}

// Frees every debug scene that is built (render thread). The simulation thread has left the test scene first (DisableDebug) and
// has published an empty snapshot and the run's HUD (FreeDebugScenes), and the render thread takes the request before it acquires
// them, so the frame that runs this holds neither a snapshot nor a HUD that points into what is freed here (the cube mesh, the
// test entities).
void RenderTest::Impl::FreeTestWorld(const char *why) {
    if (!sceneBuilt) {
        return;
    }
    if (soundBuilt) {
        sound.Shutdown();
        soundBuilt = false;
    }
    if (pageBuilt) {
        overlay.Shutdown();
        pageBuilt = false;
    }
    animView.reset();
    animBuilt = false;
    walk.reset();
    walkBuilt = false;
    floors.Clear(*scene); // the sign cubes and the floor entities (the scene's destructor would free them anyway)
    scene.reset();
    if (cubeBuilt) {
        render::DestroyMesh(cube);
        cubeBuilt = false;
    }
    camera = vignette = doorEntity = kNoEntity;
    spinningCount = 0;
    signTexture = kNoTexture;
    sceneBuilt = false;
    log->Write("DEBUG_SCENE: freed the debug scenes (%s)\n", why);
}

// The simulation thread asks the render thread (the owner of vitaGL) to build or free a debug scene and waits for the answer. The
// render thread runs ServiceJob at the start of every Frame. Simulation thread only (InitGame, on the render thread, builds directly).
bool RenderTest::Impl::RunJob(Job job) {
    jobOk.store(false, std::memory_order_relaxed);
    jobDone.store(false, std::memory_order_relaxed);
    jobRequest.store(job, std::memory_order_release);
    constexpr std::uint64_t kTimeoutUs = 60u * 1000000u;
    const std::uint64_t startUs = platform::MonotonicMicros();
    while (!jobDone.load(std::memory_order_acquire)) {
        if (platform::MonotonicMicros() - startUs > kTimeoutUs) {
            logQueue.Push("DEBUG_SCENE: FAIL job %d did not finish in 60 s (the render thread is not drawing)", static_cast<int>(job));
            return false;
        }
        platform::SleepMicros(1000);
    }
    return jobOk.load(std::memory_order_acquire);
}

// Render thread, in Frame, with the request taken BEFORE the frame acquires the newest snapshot and HUD (so that a job the simulation
// thread asked for after publishing sees what it published).
void RenderTest::Impl::RunPendingJob(int job) {
    if (job == kJobNone) {
        return;
    }
    bool ok = false;
    switch (job) {
    case kJobScene: {
        bool built = true;
        BuildScene(built);
        sceneBuilt = true; // so that a failed build is freed again
        if (!built) {
            FreeTestWorld("the build failed");
        }
        ok = built;
        break;
    }
    case kJobWalk:
        ok = BuildWalk();
        break;
    case kJobAnim:
        ok = BuildAnim();
        break;
    case kJobSound:
        ok = BuildSound();
        break;
    case kJobPage:
        ok = BuildPage();
        break;
    case kJobFree:
        FreeTestWorld("debug mode off");
        ok = true;
        break;
    default:
        break;
    }
    log->Flush();
    // M7 step 7.3 (D-157): the debug scenes' memory, when they are built and when they are freed
    switch (job) {
    case kJobScene:
        render::memory_monitor::Point("debug scenes: the test world built");
        break;
    case kJobWalk:
        render::memory_monitor::Point("debug scenes: the walk scene built");
        break;
    case kJobAnim:
        render::memory_monitor::Point("debug scenes: the animation view built");
        break;
    case kJobSound:
        render::memory_monitor::Point("debug scenes: the sound page built");
        break;
    case kJobPage:
        render::memory_monitor::Point("debug scenes: the 2D page built");
        break;
    case kJobFree:
        render::memory_monitor::Point("debug mode off: the debug scenes freed");
        break;
    default:
        break;
    }
    jobOk.store(ok, std::memory_order_release);
    jobDone.store(true, std::memory_order_release);
}

// Render thread, once per frame after the frame is drawn (M7 step 7.3, D-157): the memory log's points that depend on what is shown.
// A new Play begins when the run mode rises; its first frame with the world showing (not the loading screen, the intro or a menu) is "the first
// gameplay frame". The run's sequence goes 0 -> 1 at the first ending's white-out (ENDING), 0 -> 2 at the second ending's credits (ENDING_2).
void RenderTest::Impl::ServiceMemoryLog() {
    const bool runMode = shownHud.runMode;
    if (runMode && !memRunModeSeen) {
        memNewPlay = true;
    }
    memRunModeSeen = runMode;
    const int sequence = runMode ? shownHud.run.sequence : 0;
    if (runMode && !layerTakes && sequence == 0 && memNewPlay) {
        memNewPlay = false;
        render::memory_monitor::Point("first gameplay frame");
    }
    if (sequence != memSequence) {
        if (sequence == 1) {
            render::memory_monitor::Point("ENDING (the first ending's white-out)");
        } else if (sequence == 2) {
            render::memory_monitor::Point("ENDING_2 (the credits)");
        }
        memSequence = sequence;
    }
    render::memory_monitor::Service(runMode && !layerTakes && sequence == 0);
}

// Simulation thread: debug mode is being turned off. The test scene has been left (the run is the mode). An empty snapshot and the
// run's HUD replace the test scene's last ones, then the render thread frees the scenes. The next tick of the run publishes its own
// frame (until then the display shows the layer, or a black frame).
void RenderTest::Impl::FreeDebugScenes() {
    if (!sceneBuilt || !runMode || gameRun == nullptr) {
        return;
    }
    if (soundBuilt) { // the page's channels stop through the simulation thread's ring, then the tick ends
        sound.StopAll();
        if (audioEngine != nullptr) {
            audioEngine->EndTick();
        }
    }
    scene::Snapshot &back = exchange.Back();
    back.itemCount = 0;
    back.cameraCount = 0;
    back.skinCount = 0;
    back.canvasTextCount = 0;
    back.blurCreated = false;
    exchange.Publish();
    PublishRunHud();
    RunJob(kJobFree);
}

// --- the sign view (DEBUG ONLY, debug menu) ---------------------------------------------------------------------

// The camera is put on the normal of the chosen face of the sign's cube, `signDist` away from its centre, looking at
// the centre (PlaceSign is the centre, game.bb:2113-2117; the cube is not rotated). Blitz forward = (-sin yaw cos
// pitch, -sin pitch, cos yaw cos pitch), a positive pitch looks down.
void RenderTest::Impl::PlaceSignCamera() {
    const game::SignPlacement p = game::PlaceSign(SignFloor());
    const float *n = core::blitz_cube::kNormals[signFace];
    posX = p.x + n[0] * signDist;
    posY = p.y + n[1] * signDist;
    posZ = p.z + n[2] * signDist;
    const float dx = -n[0], dy = -n[1], dz = -n[2];
    constexpr float kRadToDeg = 57.29577951308232f;
    yaw = (dx == 0.0f && dz == 0.0f) ? 0.0f : std::atan2(-dx, dz) * kRadToDeg;
    pitch = std::asin(-dy) * kRadToDeg;
    ApplyCamera();
}

void RenderTest::Impl::LogSign(const char *what) {
    logQueue.Push("SIGN: %s floor=%d face=%s dist=%.2f text=\"%s\" glyphs=%u fog=\"%s\" ambient=\"%s\" walk=%d", what,
                  SignFloor(), kFaceNames[signFace], static_cast<double>(signDist), SignText(),
                  floors.SignTextOf(SignFloor()) != nullptr ? floors.SignTextOf(SignFloor())->count : 0u,
                  kFogPresets[fogIndex].name, kAmbientPresets[ambientIndex].name, signWalk ? 1 : 0);
}

void RenderTest::Impl::EnterSignView() {
    signView = true;
    signWalk = false;
    savedPose[0] = posX;
    savedPose[1] = posY;
    savedPose[2] = posZ;
    savedPose[3] = yaw;
    savedPose[4] = pitch;
    signDist = kSignDistStart;
    signTextIndex = InitialSignTextIndex(SignFloor());
    PlaceSignCamera();
    LogSign("view on");
}

void RenderTest::Impl::LeaveSignView() {
    signView = false;
    signWalk = false;
    posX = savedPose[0];
    posY = savedPose[1];
    posZ = savedPose[2];
    yaw = savedPose[3];
    pitch = savedPose[4];
    ApplyCamera();
    logQueue.Push("SIGN: view off (camera back at %.2f,%.2f,%.2f)", static_cast<double>(posX),
                  static_cast<double>(posY), static_cast<double>(posZ));
}

void RenderTest::Impl::StepSignView(std::uint32_t pressed) {
    const char *what = nullptr;
    if ((pressed & kButtonCross) != 0) {
        signTextIndex = (signTextIndex + 1) % kSignTextCount;
        floors.SetSignText(SignFloor(), SignText());
        what = "text";
    }
    if ((pressed & kButtonCircle) != 0) {
        fogIndex = (fogIndex + 1) % kFogPresetCount;
        ApplyFog();
        what = "fog";
    }
    if ((pressed & kButtonTriangle) != 0) {
        signFace = (signFace + 1) % core::blitz_cube::kFaceCount;
        what = "face";
    }
    if ((pressed & kButtonSquare) != 0) {
        signWalk = !signWalk;
        if (signWalk) {
            signDist = kSignDistMin;
        }
        what = signWalk ? "walk away start" : "walk away stop";
    }
    if ((pressed & (kButtonLeft | kButtonRight)) != 0) {
        signFloorIndex =
            (signFloorIndex + ((pressed & kButtonRight) != 0 ? 1 : kSignViewFloorCount - 1)) % kSignViewFloorCount;
        signTextIndex = InitialSignTextIndex(SignFloor());
        what = "floor";
    }
    if ((pressed & kButtonUp) != 0 && signDist > kSignDistMin) {
        signDist -= kSignDistStep;
        signWalk = false;
        what = "distance";
    }
    if ((pressed & kButtonDown) != 0 && signDist < kSignDistMax) {
        signDist += kSignDistStep;
        signWalk = false;
        what = "distance";
    }
    if (signDist < kSignDistMin) {
        signDist = kSignDistMin;
    }
    if (signWalk) {
        signDist += kSignWalkPerTick;
        if (signDist >= kSignDistMax) {
            signDist = kSignDistMax;
            signWalk = false;
            what = "walk away end";
        }
    }
    PlaceSignCamera();
    if (what != nullptr) {
        LogSign(what);
    }
}

void RenderTest::Impl::LogState(const char *what) {
    logQueue.Push("RENDER_TEST: %s pos=%.3f,%.3f,%.3f yaw=%.1f pitch=%.1f floor=%d place=%s fog=\"%s\" amb=\"%s\" "
                  "zoom=%.1f far=%.0f",
                  what, static_cast<double>(posX), static_cast<double>(posY), static_cast<double>(posZ),
                  static_cast<double>(yaw), static_cast<double>(pitch), playerFloor, endingShown ? "ending" : "floors",
                  kFogPresets[fogIndex].name, kAmbientPresets[ambientIndex].name,
                  static_cast<double>(kZoomPresets[zoomIndex]), static_cast<double>(kFarPresets[farIndex]));
}

// The culling layers, then the snapshot. Simulation thread (and Init, before it exists), once per loop pass.
void RenderTest::Impl::CullAndPublish() {
    // The floor the player is on: PlayerFloor = (-EntityY(collider) - 0.3) / 2 + 0.1 (game.bb:827, 1032) with the
    // collider 0.58 below the camera (game.bb:1859). D-136: the debug camera stands in for the collider.
    playerFloor = game::PlayerFloorAtY(posY - kCameraAboveCollider);
    view.Begin(scene->WorldTransform(camera), *scene->Camera(camera), scene->CameraCount());
    floors.Update(*scene, view, playerFloor);
    scene->Publish(exchange.Back());
    exchange.Publish();

    HudState &h = hud.Back();
    h.runMode = false;
    h.pos[0] = posX;
    h.pos[1] = posY;
    h.pos[2] = posZ;
    h.yaw = yaw;
    h.pitch = pitch;
    h.zoom = kZoomPresets[zoomIndex];
    h.nearRange = kNearRange;
    h.farRange = kFarPresets[farIndex];
    h.fog = kFogPresets[fogIndex].name;
    h.ambient = kAmbientPresets[ambientIndex].name;
    h.place = endingShown ? "endingScene (floor 200)" : "floors 0..60";
    h.ambientPacked = scene->Ambient();
    // The test scene's text: the "HUD lines" overlay while debug mode is on, and always when there is no run to go back to (the run
    // could not be built: this scene is all there is, and its text is how that is diagnosed).
    h.visible = (dbg.enabled && dbg.overlays.hudLines) || gameRun == nullptr || !gameRun->Ready();
    FillDebugHud(h.dbg);
    h.overlay = pageBuilt ? overlay.State() : OverlayState{};
    h.sound = soundBuilt ? sound.Hud() : SoundHud{};
    h.ticks = ticks;
    h.playerFloor = playerFloor;
    h.floors = floors.Stats();
    h.fogDistanceActive = view.FogDistanceActive();
    h.fogLimitedFar = view.FogLimitedFar();
    h.profile = static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire));
    h.flyRun = flyRun;
    h.flyState = flyState;
    h.flySpeed = flySpeed;
    h.flyFloor = flyFloor;
    h.flyDistance = flyDistance;
    h.flyTotal = path.TotalLength();
    if (walkBuilt) {
        walk->Fill(h.walk);
    } else {
        h.walk = WalkHud{};
    }
    if (animBuilt) {
        animView->Publish(logQueue);
        animView->Fill(h.anim);
    } else {
        h.anim = AnimHud{};
    }
    h.signView = signView;
    h.signWalk = signWalk;
    if (signView) {
        h.signFloor = SignFloor();
        h.signFace = kFaceNames[signFace];
        h.signDist = signDist;
        const draw2d::CanvasText *t = floors.SignTextOf(SignFloor());
        h.signGlyphs = t != nullptr ? t->count : 0u;
        std::snprintf(h.signText, sizeof h.signText, "%s", SignText());
    }
    hud.Publish();
}

void RenderTest::Impl::StartFly(bool fast) {
    // A run starts from the game's defaults so that runs are comparable: fog 1..2.8 black, ambient Brightness, zoom 1,
    // CameraRange 0.001..10.
    fogIndex = ambientIndex = zoomIndex = farIndex = 0;
    ApplyFog();
    ApplyAmbient();
    ApplyZoomAndRange();
    endingShown = false;
    flySpeed = fast ? 4 : 1;
    flyDistance = 0.0f;
    ++flyRun;
    flyState = FlyState::Running;
    const FlyPose p = path.At(0.0f);
    posX = p.x;
    posY = p.y;
    posZ = p.z;
    yaw = p.yaw;
    pitch = 0.0f;
    flyFloor = p.floor;
    ApplyCamera();
    logQueue.Push("FLY: run %u start speed=x%d walking=%.2f units/s path=%.1f units (floor 0 down to %d and back) "
                  "profile=%s",
                  flyRun, flySpeed, static_cast<double>(kFlyWalkSpeed * 60.0f * static_cast<float>(flySpeed)),
                  static_cast<double>(path.TotalLength()), kFlyLastFloor,
                  platform::ClockProfileName(
                      static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire))));
}

void RenderTest::Impl::StopFly(FlyState end) {
    flyState = end;
    logQueue.Push("FLY: run %u %s at %.1f of %.1f units (floor %d)", flyRun, FlyStateName(end),
                  static_cast<double>(flyDistance), static_cast<double>(path.TotalLength()), flyFloor);
}

void RenderTest::Impl::StepFly() {
    flyDistance += kFlyWalkSpeed * static_cast<float>(flySpeed);
    if (flyDistance >= path.TotalLength()) {
        flyDistance = path.TotalLength();
    }
    const FlyPose p = path.At(flyDistance);
    posX = p.x;
    posY = p.y;
    posZ = p.z;
    yaw = p.yaw;
    pitch = 0.0f;
    flyFloor = p.floor;
    ApplyCamera();
    if (flyDistance >= path.TotalLength()) {
        StopFly(FlyState::Finished);
    }
}

// Free camera: the sticks, L / R. The camera is a scene entity moved with MoveEntity as game.bb moves its camera
// (game.bb:1859-1860) and rotated with RotateEntity (game.bb:1853).
void RenderTest::Impl::StepFreeCamera(const TestInput &in) {
    const float mx = Deadzone(in.moveX), my = Deadzone(in.moveY);
    const float strafe = mx * (mx < 0 ? -mx : mx) * kMoveMax;
    const float forward = -my * (my < 0 ? -my : my) * kMoveMax;
    float up = 0.0f;
    if (in.rHeld != in.lHeld) {
        if (verticalHeld < kVerticalRampTicks) {
            ++verticalHeld;
        }
        const float t = static_cast<float>(verticalHeld) / static_cast<float>(kVerticalRampTicks);
        up = (kVerticalMin + (kVerticalMax - kVerticalMin) * t) * (in.rHeld ? 1.0f : -1.0f);
    } else {
        verticalHeld = 0;
    }
    yaw -= Deadzone(in.lookX) * kLookSpeed;
    pitch += Deadzone(in.lookY) * kLookSpeed;
    if (pitch > 89.0f) {
        pitch = 89.0f;
    }
    if (pitch < -89.0f) {
        pitch = -89.0f;
    }
    if (yaw > 180.0f) {
        yaw -= 360.0f;
    }
    if (yaw < -180.0f) {
        yaw += 360.0f;
    }
    scene->RotateEntity(camera, pitch, yaw, 0.0f);
    if (strafe != 0.0f || forward != 0.0f || up != 0.0f) {
        scene->MoveEntity(camera, strafe, up, forward);
        posX = scene->EntityX(camera);
        posY = scene->EntityY(camera);
        posZ = scene->EntityZ(camera);
    }
}

// --- WALK mode (DEBUG ONLY, debug menu, M4 step 4.1) -----------------------------------------------------------

int FloorOfEntity(void *user, EntityId e) {
    const game::FloorStack &stack = *static_cast<const game::FloorStack *>(user);
    for (int n = 0; n <= kLayoutLastFloor; ++n) {
        if (stack.EntityOf(n) == e) {
            return n;
        }
    }
    return stack.EntityOf(kEndingFloor) == e ? kEndingFloor : -1;
}

void RenderTest::Impl::ToggleWalk() {
    if (!EnsureWalk()) {
        logQueue.Push("WALK: FAIL the collision world could not be built");
        return;
    }
    WalkPose pose;
    pose.x = posX;
    pose.y = posY;
    pose.z = posZ;
    pose.yaw = yaw;
    pose.pitch = pitch;
    if (walk->Active()) {
        walk->Leave(pose);
        posX = pose.x;
        posY = pose.y;
        posZ = pose.z;
        ApplyCamera();
        logQueue.Push("WALK: left, free camera at %.3f,%.3f,%.3f", static_cast<double>(posX), static_cast<double>(posY),
                      static_cast<double>(posZ));
        return;
    }
    if (endingShown) {
        logQueue.Push("WALK: not on the ending scene (the walker lives on floors 0..%d)", kLayoutLastFloor);
        return;
    }
    // WalkMode takes the ROOM index (floor 0 is the game start, Left / Right step rooms), not PlayerFloor. PlayerFloor
    // is room + 1 on a floor: a collider standing in room n sits at y = -2n - 1.276 and PlayerFloorAtY gives n + 1
    // (floor_placement.h, game.bb:1032). So the room is PlayerFloor - 1 of the collider that Enter places, at
    // pose.y - kCameraAboveCollider (walk_mode.cpp puts it at pose.y - 0.58). Room 0 gives PlayerFloor 1, or 0 at the
    // game start, and both end at 0 after the clamp. In mid-air a collider counts as the room whose band of heights it
    // is in: room n covers y from -2n - 3.1 to -2n - 1.1, so 0.18 above a standing collider is already the room above.
    int floornum = game::PlayerFloorAtY(pose.y - kCameraAboveCollider) - 1;
    if (floornum < 0) {
        floornum = 0;
    }
    if (floornum > kLayoutLastFloor) {
        floornum = kLayoutLastFloor;
    }
    walk->Enter(pose, floornum);
    logQueue.Push("WALK: entered floor=%d collider at %.3f,%.3f,%.3f radii 0.20/0.72 (game.bb:489-491)", floornum,
                  static_cast<double>(posX), static_cast<double>(posY - kCameraAboveCollider),
                  static_cast<double>(posZ));
}

void RenderTest::Impl::StepWalk(const TestInput &in) {
    WalkPose pose;
    pose.x = posX;
    pose.y = posY;
    pose.z = posZ;
    pose.yaw = yaw;
    pose.pitch = pitch;
    const render::ProfileSettings settings =
        render::SettingsFor(static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire)));
    WalkMode::FloorLookup lookup;
    lookup.of = &FloorOfEntity;
    lookup.user = &floors;
    walk->Tick(in, pose, settings.updateWorldEveryNthTick, ticks, logQueue, lookup, kLayoutLastFloor);
    posX = pose.x;
    posY = pose.y;
    posZ = pose.z;
    yaw = pose.yaw;
    pitch = pose.pitch;
    ApplyCamera();
}

// --- the animation view (DEBUG ONLY, debug menu, M4 step 4.2) --------------------------------------------------

void RenderTest::Impl::ToggleAnimView() {
    if (!EnsureAnim()) {
        logQueue.Push("ANIM_VIEW: FAIL the models could not be built");
        return;
    }
    AnimViewPose pose;
    pose.x = posX;
    pose.y = posY;
    pose.z = posZ;
    pose.yaw = yaw;
    pose.pitch = pitch;
    if (animView->Active()) {
        animView->Leave(pose);
        logQueue.Push("ANIM_VIEW: left");
    } else {
        animView->Enter(pose, logQueue);
        logQueue.Push("ANIM_VIEW: entered, camera %.2f %.2f %.2f yaw %.0f pitch %.0f", static_cast<double>(pose.x),
                      static_cast<double>(pose.y), static_cast<double>(pose.z), static_cast<double>(pose.yaw),
                      static_cast<double>(pose.pitch));
    }
    posX = pose.x;
    posY = pose.y;
    posZ = pose.z;
    yaw = pose.yaw;
    pitch = pose.pitch;
    ApplyCamera();
}

// --- M6 step 6.3 (D-153): debug::Tools, the host's side of the debug menu. Each call is what a chord of steps 5.1 to 5.4 did, with the
// same effect; the run tools work only while the run is the mode (RunLive), the test views only while the test scene is.

namespace {
game::DebugReply Refused(game::DebugRefusal why) {
    game::DebugReply reply;
    reply.refusal = why;
    return reply;
}
} // namespace

game::DebugReply RenderTest::Impl::EnterTestMode() {
    if (!runMode) {
        return {};
    }
    if (!EnsureScene()) { // the first time: the render thread builds the debug scene (D-153 item 11)
        logQueue.Push("DEBUG: the test scene could not be built; staying in the run");
        return Refused(game::DebugRefusal::NoTestScene);
    }
    SwitchToTestMode();
    dbg.overlays.hudLines = true; // the views are their text: it is on while the test scene is up
    return {};
}

game::DebugReply RenderTest::Impl::LeaveTestMode() {
    if (runMode) {
        return {};
    }
    if (gameRun == nullptr || !gameRun->Ready()) {
        logQueue.Push("DEBUG: there is no run to go back to (it could not be built); the test scene stays");
        return Refused(game::DebugRefusal::NoRunToReturn);
    }
    LeaveViews();
    EnterRunMode();
    if (dbg.menuOpen) {
        gameRun->SetSuspended(true); // the menu is still open: the run waits (the app flow lets it go when the menu closes)
    }
    return {};
}

// Whatever view is on is left (the free camera is not a view).
void RenderTest::Impl::LeaveViews() {
    if (flyState == FlyState::Running) {
        StopFly(FlyState::Cancelled);
    }
    if (signView) {
        LeaveSignView();
    }
    if (WalkActive()) {
        ToggleWalk();
    }
    if (AnimActive()) {
        ToggleAnimView();
    }
    if (pageBuilt && overlay.SetOpen(false, logQueue)) {
        scene->UpdateBlur(0.0f); // dreamfilter.bb UpdateBlur(0) once: the history is no longer drawn
    }
    if (soundBuilt) {
        sound.SetOpen(false, logQueue);
    }
}

TestView RenderTest::Impl::View() const {
    if (signView) {
        return TestView::SignView;
    }
    if (WalkActive()) {
        return TestView::Walk;
    }
    if (AnimActive()) {
        return TestView::Animation;
    }
    if (pageBuilt && overlay.State().open) {
        return TestView::Page2D;
    }
    if (soundBuilt && sound.Open()) {
        return TestView::SoundPage;
    }
    return TestView::Free;
}

game::DebugReply RenderTest::Impl::SetView(TestView view) {
    if (runMode) {
        return Refused(game::DebugRefusal::ViewFailed); // the menu's row is grey in the run
    }
    LeaveViews();
    switch (view) {
    case TestView::Free:
        break;
    case TestView::SignView:
        EnterSignView();
        break;
    case TestView::Walk:
        ToggleWalk();
        break;
    case TestView::Animation:
        ToggleAnimView();
        break;
    case TestView::Page2D:
        if (EnsurePage()) {
            overlay.SetOpen(true, logQueue);
        }
        break;
    case TestView::SoundPage:
        if (EnsureSound()) {
            sound.SetOpen(true, logQueue);
        }
        break;
    }
    logQueue.Push("DEBUG: test view %d", static_cast<int>(View()));
    return View() == view ? game::DebugReply{} : Refused(game::DebugRefusal::ViewFailed);
}

game::DebugReply RenderTest::Impl::SetNoclip(bool on) {
    return RunLive() ? gameRun->DebugSetNoclip(on) : Refused(game::DebugRefusal::NotReady);
}

game::DebugReply RenderTest::Impl::JumpToFloor(int floor) {
    return RunLive() ? gameRun->DebugJumpToFloor(floor) : Refused(game::DebugRefusal::NotReady);
}

void RenderTest::Impl::Restart() {
    if (RunLive()) {
        StartGameRun("debug restart");
    }
}

void RenderTest::Impl::RestartThen(int section, const game::DebugRequest &then) {
    if (RunLive()) {
        SetSection(section);
        StartGameRun("debug restart for an action of the menu");
        pendingRequest = then; // after StartGameRun, which forgets an older one
    }
}

// TickRun, after the first tick of the run that RestartThen started: the floors are built and the collision world has
// had its first update. The menu offered this section because the action can be done there (game/debug_rules.h).
void RenderTest::Impl::CarryOutPending() {
    const game::DebugRequest request = pendingRequest;
    pendingRequest = game::DebugRequest{};
    game::DebugReply reply;
    switch (request.action) {
    case game::DebugAction::JumpToFloor:
        reply = JumpToFloor(request.arg);
        break;
    case game::DebugAction::ForceEvent:
        SetEvent(request.arg);
        reply = ForceEvent();
        break;
    case game::DebugAction::ForceSetPiece:
        SetSetPiece(request.arg);
        reply = ForceSetPiece();
        break;
    case game::DebugAction::JumpToEnding:
        reply = JumpToEnding(request.arg);
        break;
    default:
        return;
    }
    logQueue.Push("DEBUG: the action of the menu after the restart: %s %s", reply.Ok() ? "done" : "REFUSED",
                  game::DebugRefusalKey(reply.refusal));
}

const char *RenderTest::Impl::SeedName(int index) const {
    static const char *const kNames[kSeedPresetCount] = {"random (MilliSecs)", "1", "2", "3", "12345", "87087", "20261203"};
    return kNames[static_cast<unsigned>(index) % kSeedPresetCount];
}

void RenderTest::Impl::SetSeed(int index) {
    seedPreset = static_cast<unsigned>(index) % kSeedPresetCount;
}

void RenderTest::Impl::SetSection(int index) {
    runSection = static_cast<game::Section>(((index % game::kSectionCount) + game::kSectionCount) % game::kSectionCount);
}

void RenderTest::Impl::SetEnemyPreset(int index) {
    if (gameRun != nullptr) {
        gameRun->DebugSetEnemyPreset(index);
    }
}

game::DebugReply RenderTest::Impl::SpawnEnemy() {
    return RunLive() ? gameRun->DebugSpawnEnemy() : Refused(game::DebugRefusal::NotReady);
}

game::DebugReply RenderTest::Impl::KillPlayer() {
    return RunLive() ? gameRun->DebugKill() : Refused(game::DebugRefusal::NotReady);
}

void RenderTest::Impl::SetEvent(int index) {
    if (gameRun != nullptr) {
        gameRun->DebugSetEvent(index);
    }
}

game::DebugReply RenderTest::Impl::ForceEvent() {
    return RunLive() ? gameRun->DebugForceEvent() : Refused(game::DebugRefusal::NotReady);
}

void RenderTest::Impl::SetSetPiece(int index) {
    if (gameRun != nullptr) {
        gameRun->DebugSetEventPreset(index);
    }
}

game::DebugReply RenderTest::Impl::ForceSetPiece() {
    return RunLive() ? gameRun->DebugForceSetPiece() : Refused(game::DebugRefusal::NotReady);
}

game::DebugReply RenderTest::Impl::JumpToEnding(int which) {
    return RunLive() ? gameRun->DebugJumpToEnding(which) : Refused(game::DebugRefusal::NotReady);
}

game::DebugReply RenderTest::Impl::AdvanceEvent() {
    return RunLive() ? gameRun->DebugAdvanceEvent() : Refused(game::DebugRefusal::NotReady);
}

game::DebugReply RenderTest::Impl::PlayIntro() {
    if (!RunLive()) {
        return Refused(game::DebugRefusal::NotReady);
    }
    // With Skip intro on the set was loaded without the intro's assets (game/intro_assets.h, D-183).
    const render::Texture *picture = resources != nullptr ? resources->FindTexture(game::kIntroPictureEntries[0]) : nullptr;
    if (picture == nullptr || !picture->Valid()) {
        logQueue.Push("DEBUG: the intro is not loaded (Skip intro is on): turn it off and press Play again");
        return Refused(game::DebugRefusal::IntroNotLoaded);
    }
    return gameRun->DebugPlayIntro();
}

void RenderTest::Impl::SetPicturesRussian(bool russian) {
    if (gameRun != nullptr) {
        gameRun->SetRussian(russian);
        logQueue.Push("GAME: debug language of the intro pictures: %s (the voice stays English until M6 step 6.6)",
                      russian ? "ru" : "en");
    }
}

game::DebugReply RenderTest::Impl::SkipSequence() {
    return RunLive() ? gameRun->DebugSkipSequence() : Refused(game::DebugRefusal::NotReady);
}

// The simulation's own numbers, once a real second: ticks per second, the time of a tick, the picks and the audio.
void RenderTest::Impl::NoteTickTime(std::uint64_t us) {
    const std::uint64_t now = platform::MonotonicMicros();
    if (tickWindowStartUs == 0) {
        tickWindowStartUs = now;
    }
    tickUsSum += us;
    if (us > tickUsMax) {
        tickUsMax = static_cast<std::uint32_t>(us);
    }
    ++tickCount;
    if (now - tickWindowStartUs < 1000000) {
        return;
    }
    const double seconds = static_cast<double>(now - tickWindowStartUs) / 1000000.0;
    dbgHud.ticksPerSecond = static_cast<std::uint32_t>(static_cast<double>(tickCount) / seconds + 0.5);
    dbgHud.tickUsAvg = static_cast<std::uint32_t>(tickUsSum / tickCount);
    dbgHud.tickUsMax = tickUsMax;
    if (dbg.overlays.counters && gameRun != nullptr && RunLive()) {
        game::RunCounters cur;
        gameRun->FillDebugCounters(cur);
        const auto diff = [seconds](std::uint32_t a, std::uint32_t b) {
            return a >= b ? static_cast<std::uint32_t>(static_cast<double>(a - b) / seconds + 0.5) : 0u;
        };
        dbgHud.picksPerSecond = diff(cur.picks, counterPrev.picks);
        dbgHud.visibilityPerSecond = diff(cur.visibilityTests, counterPrev.visibilityTests);
        dbgHud.pickUsPerSecond = diff(cur.pickMicros, counterPrev.pickMicros);
        dbgHud.updatesPerSecond = diff(cur.collisionUpdates, counterPrev.collisionUpdates);
        dbgHud.hitsPerSecond = diff(cur.collisions, counterPrev.collisions);
        dbgHud.counters = cur;
        counterPrev = cur;
    }
    tickWindowStartUs = now;
    tickUsSum = 0;
    tickUsMax = 0;
    tickCount = 0;
}

// The debug mode's part of the HUD (simulation thread). With debug mode off it is empty: nothing is drawn and nothing is measured.
void RenderTest::Impl::FillDebugHud(DebugHud &out) {
    out = dbgHud;
    out.enabled = dbg.enabled;
    out.overlays = dbg.enabled ? dbg.overlays : DebugOverlays{};
    out.testMode = !runMode;
    out.noclip = gameRun != nullptr && gameRun->DebugNoclip();
    out.held = HeldMask(lastInput);
    out.rawLX = lastInput.rawLX;
    out.rawLY = lastInput.rawLY;
    out.rawRX = lastInput.rawRX;
    out.rawRY = lastInput.rawRY;
    out.leftX = lastInput.moveX;
    out.leftY = lastInput.moveY;
    out.rightX = lastInput.lookX;
    out.rightY = lastInput.lookY;
    out.updateWorldEveryNth = render::SettingsFor(static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire)))
                                  .updateWorldEveryNthTick;
    if (!dbg.enabled) {
        out = DebugHud{};
    }
}

// --- M5 step 5.1: the game's run

bool RenderTest::Impl::BuildRun(bool &ok) {
    gameRun = std::make_unique<game::Run>();
    game::RunSetup setup;
    setup.resources = resources;
    setup.audio = audioEngine;
    setup.exchange = &exchange;
    setup.log = log;
    setup.sink = &RunLogThunk;
    setup.sinkUser = &logQueue;
    const render::ProfileSettings profile =
        render::SettingsFor(static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire)));
    setup.updateWorldEveryNthTick = profile.updateWorldEveryNthTick;
    if (!gameRun->Init(setup)) {
        ok = false;
        return false;
    }
    return true;
}

// Starts a run of the chosen section with the chosen seed (index 0 of the presets is `SeedRnd MilliSecs()`), on the
// calling thread (the main thread at boot, the simulation thread for the debug menu's restart).
void RenderTest::Impl::StartGameRun(const char *why) {
    const std::int32_t preset = kSeedPresets[seedPreset];
    const bool forced = preset != 0;
    const std::int32_t seed = forced ? preset : game::Run::MilliSecs();
    inputLogCountdown = 0; // an INPUT line on the first tick of the new run
    logQueue.Push("GAME: %s: new run section=%s seed=%d (%s)", why, game::SectionName(runSection),
                  static_cast<int>(seed), forced ? "forced preset" : "MilliSecs");
    pendingRequest = game::DebugRequest{}; // D-186: it was for the run that ends here
    gameRun->StartRun(runSection, seed, forced);
}

void RenderTest::Impl::EnterRunMode() {
    runMode = true;
    const auto profile = static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire));
    gameRun->SetUpdateWorldEveryNthTick(render::SettingsFor(profile).updateWorldEveryNthTick);
    gameRun->SetSuspended(false);
    logQueue.Push("MODE: run");
}

void RenderTest::Impl::SwitchToTestMode() {
    runMode = false;
    gameRun->SetSuspended(true); // the voices of the run wait
    logQueue.Push("MODE: render test (debug menu: Test views)");
    CullAndPublish();
}

// One tick of the RUN mode: the game's own tick (M6 step 6.3: the debug chords are gone; the debug menu is the app flow's, and
// while it is open the game does not tick at all).
// Console finding of 2026-12-03: the raw sticks, the dead-zoned left magnitude and whether the game got a movement key,
// once at the start of a run (the countdown is 0) and every 10 s, so that a run that walks by itself shows its rest
// values. Since M6 step 6.3 the line is written only while debug mode is on (D-153); the values are always kept for the HUD.
void RenderTest::Impl::LogInput(const TestInput &in, const game::GameInput &gin) {
    lastInput = in;
    lastMoving = gin.forward || gin.back || gin.left || gin.right;
    if (!dbg.enabled) {
        inputLogCountdown = 0; // the first line after debug mode is switched on comes at once
        return;
    }
    if (inputLogCountdown > 0) {
        --inputLogCountdown;
        return;
    }
    inputLogCountdown = 600; // 10 s of ticks
    const float mag = std::sqrt(in.moveX * in.moveX + in.moveY * in.moveY);
    logQueue.Push("INPUT: left raw=%u,%u right raw=%u,%u left_mag=%.3f moving=%d", static_cast<unsigned>(in.rawLX),
                  static_cast<unsigned>(in.rawLY), static_cast<unsigned>(in.rawRX), static_cast<unsigned>(in.rawRY),
                  static_cast<double>(mag), lastMoving ? 1 : 0);
}

void RenderTest::Impl::TickRun(const TestInput &in) {
    const game::GameInput &gin = in.game;
    LogInput(in, gin);
    const std::uint64_t t0 = dbg.enabled ? platform::MonotonicMicros() : 0;
    gameRun->Tick(gin);
    if (pendingRequest.action != game::DebugAction::None && gameRun->CurrentPhase() == game::Run::Phase::Playing) {
        CarryOutPending();
    }
    if (dbg.enabled) {
        NoteTickTime(platform::MonotonicMicros() - t0);
    } else {
        tickWindowStartUs = 0; // the window starts afresh when debug mode is switched on
        tickUsSum = tickUsMax = tickCount = 0;
    }
    if (gameRun->QuitRequested()) {
        // The pause screen's quit (game.bb:957-959), the death screen's quit (5527) and the end of the credits (4352) leave
        // the original's main loop. M6 step 6.1: the app flow decides what follows (the main menu) and ends the run
        // (TakeQuitToMenu, EndPlay); until then nothing else ticks.
        gameRun->ClearQuitRequest();
        quitToMenu = true;
        logQueue.Push("GAME: the run asks to end (the pause or death screen's quit, or the credits are over)");
    }
}

void RenderTest::Impl::PublishRunHud() {
    HudState &h = hud.Back();
    h.runMode = true;
    gameRun->FillHud(h.run);
    h.run.debugShown = dbg.enabled && dbg.overlays.hudLines; // the run's own lines: only while the overlay is on (D-153)
    FillDebugHud(h.dbg);
    h.run.rawLX = lastInput.rawLX;
    h.run.rawLY = lastInput.rawLY;
    h.run.rawRX = lastInput.rawRX;
    h.run.rawRY = lastInput.rawRY;
    h.run.leftX = lastInput.moveX;
    h.run.leftY = lastInput.moveY;
    h.run.rightX = lastInput.lookX;
    h.run.rightY = lastInput.lookY;
    h.run.leftMag = std::sqrt(lastInput.moveX * lastInput.moveX + lastInput.moveY * lastInput.moveY);
    h.run.moving = lastMoving;
    h.overlay = OverlayState{};
    h.sound.open = false;
    h.floors = gameRun->Floors();
    h.playerFloor = h.run.playerFloor;
    h.profile = static_cast<platform::ClockProfile>(appliedProfile.load(std::memory_order_acquire));
    h.ticks = ticks;
    h.signView = h.signWalk = false;
    h.walk.active = false;
    h.anim.active = false;
    h.flyState = FlyState::Idle;
    hud.Publish();
}

RenderTest::RenderTest() : impl_(std::make_unique<Impl>()) {}
RenderTest::~RenderTest() = default;

bool RenderTest::InitRenderer(platform::Log &log, platform::ClockProfile profile) {
    Impl &d = *impl_;
    d.log = &log;
    const render::ProfileSettings settings = render::SettingsFor(profile);
    d.appliedProfile.store(static_cast<int>(profile), std::memory_order_relaxed);
    d.reconfigProfile.store(static_cast<int>(profile), std::memory_order_relaxed);
    if (!d.renderer.Init(settings.msaaSamples, settings.vsyncInterval, log)) {
        log.Write("RENDER_TEST: FAIL the scene renderer did not initialise\n");
        log.Flush();
        return false;
    }
    if (!d.renderer.CreateBlurImage()) {
        log.Write("RENDER_TEST: FAIL the blur image could not be created\n");
        log.Flush();
        return false;
    }
    rendererReady_ = true;
    log.Write("RENDER_TEST: renderer ready profile=%s msaa=%d vsync_interval=%d (M6 step 6.6: the menus draw through it; the game's world is built at the first Play)\n",
              platform::ClockProfileName(profile), d.renderer.Samples(), d.renderer.VsyncInterval());
    log.Flush();
    return true;
}

bool RenderTest::Init(const render::ResourceSet &resources, platform::Log &log, platform::ClockProfile profile,
                      platform::EnterButton enterButton) {
    return InitRenderer(log, profile) && InitGame(resources, log, profile, enterButton);
}

bool RenderTest::InitGame(const render::ResourceSet &resources, platform::Log &log, platform::ClockProfile profile,
                          platform::EnterButton enterButton) {
    Impl &d = *impl_;
    d.log = &log;
    d.resources = &resources;
    if (!rendererReady_) {
        log.Write("RENDER_TEST: FAIL InitGame before InitRenderer\n");
        log.Flush();
        return false;
    }
    d.enterButton = enterButton;
    // M7 step 7.1 (D-153 item 11): the game set builds NO debug scene here. The test scene, WALK, the animation view, the sound page and
    // the 2D page are built when the debug menu first opens them and freed when debug mode goes off. Only the HUD font (the debug
    // marker and overlays draw with it) is looked up.
    d.font = resources.FindFont("gfx/courier.ttf.f18");
    if (d.font == nullptr) {
        log.Write("RENDER_TEST: FAIL font gfx/courier.ttf.f18 is not in the loaded set\n");
        log.Flush();
        return false;
    }
    // M5 step 5.1: the game's run is the default mode. If it cannot start (a FAIL line says why) the render test is
    // shown instead, so that the debug views still work.
    bool runOk = false;
    {
        bool ignored = true;
        runOk = d.BuildRun(ignored) && d.runOverlay.Init(resources, enterButton, log);
    }
    if (runOk) {
        // M6 step 6.1: the run is built and idle; Play (BeginPlay) starts it. The first frames show no world: the app's
        // layer takes the display.
        d.runMode = true;
        log.Write("RENDER_TEST: game part ready; no debug scene is built (they are built from the debug menu, D-153 item 11)\n");
        log.Flush();
        ready_ = true;
        return true;
    }
    log.Write("GAME: the run did not start; the render test is shown instead (debug host)\n");
    // The fallback is the one case where the debug scenes are built here, on this (render) thread: they are all there is to show.
    bool built = true;
    d.BuildScene(built);
    d.sceneBuilt = true;
    if (!built || !d.BuildWalk() || !d.BuildAnim() || !d.BuildSound() || !d.BuildPage()) {
        log.Flush();
        return false;
    }
    // First snapshot, so that the first frame already has a scene; the simulation thread takes over the scene after
    // this function returns (the caller hands over with a release store).
    d.CullAndPublish();
    log.Write("RENDER_TEST: init ok profile=%s msaa=%d vsync_interval=%d entities=%d items_in_first_snapshot=%u "
              "cameras=%u\n",
              platform::ClockProfileName(profile), d.renderer.Samples(), d.renderer.VsyncInterval(),
              d.scene->EntityCount(), d.exchange.Front().itemCount, d.exchange.Front().cameraCount);
    const game::FloorStats &fs = d.floors.Stats();
    log.Write("RENDER_TEST: floors total=%d active=%d window=%d..%d hidden_by_window=%d span_culled=%d "
              "frustum_culled=%d fog_culled=%d drawn=%d (first update, player floor %d)\n",
              fs.total, fs.active, fs.windowLo, fs.windowHi, fs.windowHidden, fs.culledSpan, fs.culledFrustum,
              fs.culledFog, fs.drawn, d.playerFloor);
    log.Write(
        "RENDER_TEST: start view pos=%.3f,%.3f,%.3f yaw=%.1f pitch=%.1f (game.bb:805-806, 1853, 1859) "
        "fog=1..2.8 black (3166) ambient=Brightness %.0f (3171) range=%.3f..%.1f (474) zoom=1 fly_path=%.1f units\n",
        static_cast<double>(kStartX), static_cast<double>(kStartY), static_cast<double>(kStartZ),
        static_cast<double>(kStartYaw), static_cast<double>(kStartPitch), static_cast<double>(kBrightness),
        static_cast<double>(kNearRange), static_cast<double>(kFarPresets[0]),
        static_cast<double>(d.path.TotalLength()));
    log.Flush();
    ready_ = true;
    return true;
}

void RenderTest::Tick(const TestInput &rawInput) {
    Impl &d = *impl_;
    if (!ready_) {
        return;
    }
    ++d.ticks;
    d.lastInput = rawInput; // the pad of this tick, for the input overlay (also in the test scene)
    if (d.runMode) { // M5 step 5.1: the game
        d.TickRun(rawInput);
        return;
    }
    if (!d.sceneBuilt) {
        return; // not reachable: the test scene is the mode only after it was built
    }
    const std::uint64_t tickStartUs = d.dbg.enabled ? platform::MonotonicMicros() : 0; // the stats overlay's tick time
    // M4 step 4.3: the engine audio page takes the pad while it is open; `in` is what is left.
    TestInput in = rawInput;
    if (d.soundBuilt) {
        d.sound.Tick(in, *d.scene, d.logQueue);
    }
    bool changed = false;
    const char *what = nullptr;
    const bool flying = d.flyState == FlyState::Running;

    // The 2D test page (M3 step 3.5) takes the buttons while it is open; the sticks still move the camera.
    bool callUpdateBlur = false;
    float blurPower = 0.0f;
    const bool pageTookInput = d.pageBuilt && d.overlay.Tick(in.pressed, d.logQueue, callUpdateBlur, blurPower);
    if (callUpdateBlur) {
        d.scene->UpdateBlur(blurPower); // dreamfilter.bb UpdateBlur, once per tick
    }
    // The views are entered and left from the debug menu (SetView); the buttons below are what a view does once it is on.
    const std::uint32_t pressed = (d.pageBuilt && d.overlay.State().open) || pageTookInput ? 0u : in.pressed;
    if (d.signView) {
        // The sign view takes the pad: the camera follows the sign, not the sticks.
        d.StepSignView(pressed);
    } else if (d.AnimActive()) {
        // The animation view: its buttons (anim_view.h); the sticks and L / R still move the camera.
        d.animView->Tick(pressed, d.logQueue);
        d.StepFreeCamera(in);
    } else if (d.WalkActive()) {
        // The walker takes the pad (the free camera's own buttons are off)
        TestInput walkIn = in;
        walkIn.pressed = pressed & ~static_cast<std::uint32_t>(kButtonTriangle | kButtonUp);
        d.StepWalk(walkIn);
    } else if ((pressed & kButtonUp) != 0) {
        if (flying) {
            d.StopFly(FlyState::Cancelled);
        } else {
            d.StartFly(in.rHeld);
        }
    } else if (flying) {
        // A run keeps its views: only Up (cancel) is read.
        d.StepFly();
    } else {
        if ((pressed & kButtonCross) != 0) {
            d.fogIndex = (d.fogIndex + 1) % kFogPresetCount;
            d.ApplyFog();
            what = "fog";
            changed = true;
        }
        if ((pressed & kButtonCircle) != 0) {
            d.ambientIndex = (d.ambientIndex + 1) % kAmbientPresetCount;
            d.ApplyAmbient();
            what = "ambient";
            changed = true;
        }
        if ((pressed & kButtonTriangle) != 0) {
            d.StartView();
            what = "start view";
            changed = true;
        }
        if ((pressed & kButtonSquare) != 0) {
            d.endingShown = !d.endingShown;
            d.StartView();
            what = "place";
            changed = true;
        }
        if ((pressed & kButtonDown) != 0) {
            d.zoomIndex = (d.zoomIndex + 1) % kZoomPresetCount;
            d.ApplyZoomAndRange();
            what = "zoom";
            changed = true;
        }
        if ((pressed & (kButtonLeft | kButtonRight)) != 0) {
            d.farIndex = (d.farIndex + ((pressed & kButtonRight) != 0 ? 1 : kFarPresetCount - 1)) % kFarPresetCount;
            d.ApplyZoomAndRange();
            what = "camera range";
            changed = true;
        }
        d.StepFreeCamera(in);
    }
    for (unsigned i = 0; i < d.spinningCount; ++i) {
        d.scene->TurnEntity(d.spinning[i], 0.0f, kRowSpinDegrees, 0.0f);
    }
    if (d.soundBuilt) {
        d.sound.EndTick(*d.scene); // RenderWorld's audio side and the end of the tick for the audio thread (M4 step 4.3)
    } else if (d.audioEngine != nullptr) {
        d.audioEngine->EndTick(); // the end of the tick for the audio thread (the run's voices wait while this scene is up)
    }
    if (changed) {
        d.LogState(what);
    }
    if (d.dbg.enabled) {
        d.NoteTickTime(platform::MonotonicMicros() - tickStartUs);
    }
}

void RenderTest::Publish() {
    Impl &d = *impl_;
    if (!ready_) {
        return;
    }
    if (d.runMode) {
        d.PublishRunHud(); // the run publishes its own frames inside Tick, at game.bb:1283
        return;
    }
    d.CullAndPublish();
}

bool RenderTest::TakeClockRequest(platform::ClockProfile &out) {
    const int v = impl_->clockRequest.exchange(-1, std::memory_order_acq_rel);
    if (v < 0) {
        return false;
    }
    out = static_cast<platform::ClockProfile>(v);
    return true;
}

void RenderTest::ClocksApplied(platform::ClockProfile profile, bool verified) {
    Impl &d = *impl_;
    d.logQueue.Push("PROFILE: clocks applied profile=%s verified=%s", platform::ClockProfileName(profile),
                    verified ? "yes" : "no");
    d.appliedProfile.store(static_cast<int>(profile), std::memory_order_release);
    d.reconfigProfile.store(static_cast<int>(profile), std::memory_order_release);
    d.reconfigSeq.fetch_add(1, std::memory_order_acq_rel);
    if (d.gameRun !=
        nullptr) { // M6 step 6.5: a Mode change in the middle of a run: UpdateWorld every Nth tick follows the profile
        d.gameRun->SetUpdateWorldEveryNthTick(render::SettingsFor(profile).updateWorldEveryNthTick);
    }
}

void RenderTest::SetAudio(audio::Engine *engine) {
    impl_->audioEngine = engine;
}

// --- M6 step 6.1: the app flow's entry points

void RenderTest::SetScreenLayer(const ScreenLayer &layer) {
    impl_->layer = layer;
}

bool RenderTest::RunReady() const {
    const Impl &d = *impl_;
    return d.gameRun != nullptr && d.gameRun->Ready() && d.runMode;
}

void RenderTest::BeginPlay(game::Section section, bool playIntro, bool russian) {
    Impl &d = *impl_;
    if (!ready_ || d.gameRun == nullptr || !d.gameRun->Ready()) {
        return;
    }
    d.runSection = section;
    d.quitToMenu = false;
    d.EnterRunMode(); // the profile's UpdateWorld rate, the voices of the run, mode = run
    d.StartGameRun("play (main menu)");
    d.gameRun->SetRussian(russian);
    d.gameRun->BeginIntro(playIntro); // right after StartRun, as the original's start flow (game.bb:742-801)
    d.PublishRunHud();                // the HUD of the new run before the app says "run"
}

bool RenderTest::BeginContinue(bool russian) {
    Impl &d = *impl_;
    if (!ready_ || d.gameRun == nullptr || !d.gameRun->Ready() || !core::RunSave().HasRun()) {
        return false;
    }
    const unsigned section = core::RunSave().Info().section;
    if (section < static_cast<unsigned>(game::kSectionCount)) {
        d.runSection = static_cast<game::Section>(section); // what the debug menu's restart starts
    }
    d.quitToMenu = false;
    d.pendingRequest = game::DebugRequest{};
    d.inputLogCountdown = 0;
    d.EnterRunMode();
    d.logQueue.Push("GAME: continue (main menu): the saved run, section=%s floor=%u", game::SectionName(d.runSection),
                    static_cast<unsigned>(core::RunSave().Info().floor));
    if (!d.gameRun->ContinueSavedRun()) {
        d.logQueue.Push("GAME: FAIL the saved run was refused");
        return false;
    }
    d.gameRun->SetRussian(russian);
    d.PublishRunHud();
    return true;
}

void RenderTest::EndPlay() {
    Impl &d = *impl_;
    d.pendingRequest = game::DebugRequest{};
    if (d.gameRun != nullptr) {
        d.gameRun->EndRun();
    }
    d.quitToMenu = false;
}

game::Run::Phase RenderTest::RunPhase() const {
    const Impl &d = *impl_;
    return d.gameRun != nullptr && d.runMode ? d.gameRun->CurrentPhase() : game::Run::Phase::Idle;
}

bool RenderTest::TakeQuitToMenu() {
    Impl &d = *impl_;
    const bool quit = d.quitToMenu;
    d.quitToMenu = false;
    return quit;
}

void RenderTest::PostLog(const char *line) {
    impl_->logQueue.Push("%s", line);
}

DebugAccess RenderTest::DebugApi() {
    return DebugAccess{impl_->dbg, *impl_};
}

void RenderTest::DebugDisable() {
    impl_->DisableDebug();
}

void RenderTest::Impl::DisableDebug() {
    if (gameRun != nullptr) {
        gameRun->DebugSetNoclip(false); // the player is put back where it was
    }
    if (!runMode) {
        LeaveTestMode(); // the views are left, the run goes on (no effect if the run could not be built)
    }
    // the menu, if it is open, is closed by the app flow, which then lets the run go (D-186: or brings its pause back)
    pendingRequest = game::DebugRequest{};
    dbg.overlays = DebugOverlays{};
    dbg.enabled = false;
    logQueue.Push("DEBUG: debug mode off");
    FreeDebugScenes(); // M7 7.1 (D-153 item 11): the debug scenes built since debug mode went on are freed
}

// --- M6 step 6.5 (D-152)

game::Run *RenderTest::GameRun() {
    return impl_->gameRun.get();
}

void RenderTest::SetDisplayGamma(float gamma) {
    impl_->playerGamma.store(gamma, std::memory_order_release);
}

bool RenderTest::RequestProfile(platform::ClockProfile profile) {
    Impl &d = *impl_;
    if (d.appliedProfile.load(std::memory_order_acquire) == static_cast<int>(profile)) {
        return true;
    }
    if (d.switchBusy.load(std::memory_order_acquire)) {
        return false; // a switch is under way; the app asks again next tick
    }
    d.switchBusy.store(true, std::memory_order_release);
    d.clockRequest.store(static_cast<int>(profile), std::memory_order_release);
    d.logQueue.Push("PROFILE: switch requested %s -> %s (the Mode setting)",
                    platform::ClockProfileName(
                        static_cast<platform::ClockProfile>(d.appliedProfile.load(std::memory_order_acquire))),
                    platform::ClockProfileName(profile));
    return false;
}

void RenderTest::Impl::DrawLayeredOverlay() {
    if (layerTakes) { // a menu or the loading screen fills the display: nothing of the world's 2D layers
        if (layer.draw != nullptr) {
            layer.draw(layer.user);
        }
        return;
    }
    DrawOverlay();
    if (layer.draw != nullptr) { // over the world: the layer draws what it has (nothing, until step 6.5's pause menu)
        layer.draw(layer.user);
    }
}

void RenderTest::Impl::DrawOverlay() {
    if (shownHud.runMode) { // M5 step 5.1: the game's 2D layer (and its debug lines while the overlay is on)
        runOverlay.Draw(shownHud.run);
    } else {
        DrawTestOverlay();
    }
    DrawDebugLayer();
}

// The marker and the overlays of the debug menu (debug_overlay.h): nothing at all unless debug mode is on. The sound page has the screen.
void RenderTest::Impl::DrawDebugLayer() {
    if (!shownHud.dbg.enabled || font == nullptr || (!shownHud.runMode && shownHud.sound.open)) {
        return;
    }
    DrawDebugOverlay(*font, shownHud.dbg, renderNumbers, shownHud.runMode ? 0 : 1);
}

void RenderTest::Impl::DrawTestOverlay() {
    // M4 step 4.3: the engine audio page (draws nothing while it is closed; while it is open it has the screen)
    SoundTest::Draw(font, shownHud.sound);
    if (pageBuilt) {
        overlay.Draw(shownHud.overlay); // the 2D layer test page (draws nothing while it is closed)
    }
    if (!shownHud.visible || shownHud.sound.open || font == nullptr) {
        return;
    }
    painter::Begin2d();
    const render::FrameStats &st = renderer.Stats();
    const game::FloorStats &fl = shownHud.floors;
    const painter::Color white{1.0f, 1.0f, 1.0f, 1.0f};
    const painter::Color yellow{1.0f, 0.9f, 0.3f, 1.0f};
    const painter::Color green{0.5f, 1.0f, 0.5f, 1.0f};
    char line[200];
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
    std::snprintf(line, sizeof line, "FLOOR %d  window %d..%d  %s", shownHud.playerFloor, fl.windowLo, fl.windowHi,
                  shownHud.place);
    put(green);
    std::snprintf(line, sizeof line, "floors %d: active %d drawn %d | hidden %d span %d frustum %d fog %d reach %d",
                  fl.total, fl.active, fl.drawn, fl.windowHidden, fl.culledSpan, fl.culledFrustum, fl.culledFog,
                  fl.keptByReach);
    put(white);
    std::snprintf(line, sizeof line, "fog (X) %s  distance culling %s (far %.1f)", shownHud.fog,
                  shownHud.fogDistanceActive ? "ON" : "off", static_cast<double>(shownHud.fogLimitedFar));
    put(yellow);
    std::snprintf(line, sizeof line, "ambient (O) %s  packed 0x%08X", shownHud.ambient, shownHud.ambientPacked);
    put(yellow);
    std::snprintf(line, sizeof line, "draws %u tris %u | entities drawn %u culled frustum %u fog %u | skipped %u",
                  st.drawCalls, st.triangles, st.itemsDrawn, st.culledFrustum, st.culledFog, st.surfacesSkipped);
    put(white);
    std::snprintf(line, sizeof line, "PROFILE (debug menu) %s  msaa %dx  vsync %d%s",
                  platform::ClockProfileName(shownHud.profile), renderer.Samples(), renderer.VsyncInterval(),
                  renderer.Reconfiguring() ? "  SWITCHING" : "");
    put(green);
    if (shownHud.flyState == FlyState::Idle) {
        std::snprintf(line, sizeof line, "fly-through (Up): idle, %.0f units, R+Up = x4",
                      static_cast<double>(shownHud.flyTotal));
    } else {
        std::snprintf(line, sizeof line, "fly-through run %u %s x%d  %.1f%%  floor %d", shownHud.flyRun,
                      FlyStateName(shownHud.flyState), shownHud.flySpeed,
                      shownHud.flyTotal > 0 ? static_cast<double>(shownHud.flyDistance / shownHud.flyTotal * 100.0f)
                                            : 0.0,
                      shownHud.flyFloor);
    }
    put(green);
    if (shownHud.signView) {
        std::snprintf(line, sizeof line,
                      "SIGN VIEW floor %d face %s dist %.2f%s text \"%s\" glyphs %u | quads %u signs %u",
                      shownHud.signFloor, shownHud.signFace, static_cast<double>(shownHud.signDist),
                      shownHud.signWalk ? " (walking away)" : "", shownHud.signText, shownHud.signGlyphs, st.glyphQuads,
                      st.canvasTextsDrawn);
        put(yellow);
    }
    if (shownHud.walk.active) {
        const WalkHud &w = shownHud.walk;
        std::snprintf(
            line, sizeof line,
            "WALK floor %d  y %.3f  drop %.3f  ground %s  collisions %d  UpdateWorld every %d tick  records %d",
            w.floor, static_cast<double>(w.colliderY), static_cast<double>(w.dropSpeed), w.onFloor ? "yes" : "no",
            w.collisions, w.everyNthTick, w.recordsUsed);
        put(yellow);
        std::snprintf(line, sizeof line,
                      "world/s: updates %u sweeps %u passes %u cand %u rej %u tri %u/%u hits %u | UpdateWorld avg %u "
                      "us max %u us",
                      w.second.updates, w.second.sweeps, w.second.passes, w.second.candidates, w.second.broadRejected,
                      w.second.trianglesTested, w.second.leafTriangles, w.second.collisions, w.updateAvgUs,
                      w.updateMaxUs);
        put(yellow);
        std::snprintf(line, sizeof line, "pivot %s  visible %s  in view %s | door in view %s | pick down %s floor %d",
                      w.pivotPlaced ? "placed" : "off", w.pivotVisible ? "yes" : "no", w.pivotInView ? "yes" : "no",
                      w.doorInView ? "yes" : "no", w.pickDist >= 0 ? "hit" : "-", w.pickFloor);
        put(yellow);
    }
    if (shownHud.anim.active) {
        const AnimHud &a = shownHud.anim;
        std::snprintf(line, sizeof line,
                      "ANIM VIEW %s | skinned draws %u bones uploaded %u | skin us avg %u max %u per tick, poses/s %u, "
                      "animators %u | spider %s x %.2f",
                      a.paused ? "PAUSED" : "running", st.skinnedDraws, st.bonesUploaded, a.skinAvgUs, a.skinMaxUs,
                      a.posesPerSecond, a.animated, a.spiderRunning ? "running" : "stopped",
                      static_cast<double>(a.spiderX));
        put(yellow);
        for (unsigned i = 0; i < kAnimViewInstances; ++i) {
            std::snprintf(line, sizeof line, "%c%u  %-30s %-16s t=%8.3f", a.selected == i ? '>' : ' ', i,
                          a.instances[i].range, a.instances[i].texture, static_cast<double>(a.instances[i].time));
            put(a.selected == i ? green : white);
        }
    }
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
    if (shownHud.anim.active) {
        std::snprintf(
            line, sizeof line,
            "ANIM: X pause O step [] next range Left/Right select Down texture Up spider /\\ reset  (debug menu: leave)");
    } else if (shownHud.walk.active) {
        std::snprintf(
            line, sizeof line,
            "WALK: stick move  L sprint  X respawn  O probes  [] pivot  Down pivot off  L/R floor  (debug menu: leave)");
    } else if (shownHud.signView) {
        std::snprintf(line, sizeof line,
                      "SIGN VIEW: X text O fog /\\ face [] walk away L/R floor Up/Down dist  (debug menu: leave)");
    } else {
        std::snprintf(line, sizeof line,
                      "X fog O ambient /\\ start [] place Up fly Down zoom L/R range  (debug menu: Test views)");
    }
    painter::DrawText(*font, line, 8, painter::kScreenHeight - step - 4, white);
}

// M6 step 6.3 (D-153): the numbers of the last second for the debug overlay (render thread; only while the overlay is on).
void RenderTest::Impl::RenderNumbersSecond(std::uint64_t nowUs) {
    const Accumulator &a = second;
    DebugRenderNumbers &n = renderNumbers;
    if (a.frames == 0) {
        return;
    }
    const double seconds = static_cast<double>(nowUs - windowStartUs) / 1000000.0;
    n.valid = true;
    n.fps = static_cast<double>(a.frames) / seconds;
    n.frameMsAvg = a.Avg(a.sumUs) / 1000.0;
    n.frameMsMax = static_cast<double>(a.maxUs) / 1000.0;
    n.draws = a.Avg(a.draws);
    n.draws2d = a.Avg(a.draws2d);
    n.triangles = a.Avg(a.triangles);
    n.floorsActive = a.Avg(a.floorsActive);
    n.floorsDrawn = a.Avg(a.floorsDrawn);
    n.msaa = renderer.Samples();
    n.vsyncInterval = renderer.VsyncInterval();
    n.profile = shownHud.profile;
    if (shownHud.dbg.overlays.perf) {
        const render::MemorySnapshot mem = render::TakeMemorySnapshot();
        n.memoryValid = mem.kernel.valid;
        n.vglVram = mem.vglVram;
        n.vglRam = mem.vglRam;
        n.vglPhycont = mem.vglPhycont;
        n.kernel = mem.kernel;
    }
}

// One line per second (D-108 evidence): the averages over the second. Since M6 step 6.3 only while debug mode is on (D-153).
void RenderTest::Impl::LogSecond(std::uint64_t nowUs) {
    const Accumulator &a = second;
    if (a.frames == 0) {
        return;
    }
    const double seconds = static_cast<double>(nowUs - windowStartUs) / 1000000.0;
    const render::FrameStats &st = renderer.Stats();
    log->Write(
        "RENDER_TEST: stats mode=%s profile=%s msaa=%d vsync=%d fps=%.1f frame_ms_avg=%.2f frame_ms_max=%.2f "
        "draws=%.0f tris=%.0f | floors active=%.1f drawn=%.1f window_hidden=%.1f span=%.1f frustum=%.1f fog=%.1f "
        "| entities drawn=%.1f culled_frustum=%.1f culled_fog=%.1f | floor=%d fog_dist=%d fly=%s draws_2d=%.0f "
        "skipped=%u dropped=%u log_dropped=%u | 2d page=%d blur=%.2f gamma=%.2f picture=%d text=%d lang=%s fade=%.2f "
        "blur_drawn=%d history_copied=%d | signs drawn=%.1f glyph_quads=%.1f sign_view=%d floor=%d face=%s dist=%.2f\n",
        layerTakes ? "menu" : (shownHud.runMode ? "run" : "test"), platform::ClockProfileName(shownHud.profile),
        renderer.Samples(),
        renderer.VsyncInterval(), static_cast<double>(a.frames) / seconds, a.Avg(a.sumUs) / 1000.0,
        static_cast<double>(a.maxUs) / 1000.0, a.Avg(a.draws), a.Avg(a.triangles), a.Avg(a.floorsActive),
        a.Avg(a.floorsDrawn), a.Avg(a.floorsWindow), a.Avg(a.floorsSpan), a.Avg(a.floorsFrustum), a.Avg(a.floorsFog),
        a.Avg(a.itemsDrawn), a.Avg(a.culledFrustum), a.Avg(a.culledFog), shownHud.playerFloor,
        shownHud.fogDistanceActive ? 1 : 0, FlyStateName(shownHud.flyState), a.Avg(a.draws2d), st.surfacesSkipped,
        st.itemsDropped,
        logQueue.Dropped(), shownHud.overlay.open ? 1 : 0, static_cast<double>(kBlurPresets[shownHud.overlay.blur]),
        static_cast<double>(renderer.DisplayGamma()), shownHud.overlay.picture, shownHud.overlay.text,
        shownHud.overlay.russian ? "ru" : "en", static_cast<double>(shownHud.overlay.fadeAlpha), st.blurDrawn ? 1 : 0,
        st.historyCopied ? 1 : 0, a.Avg(a.signsDrawn), a.Avg(a.glyphQuads), shownHud.signView ? 1 : 0,
        shownHud.signFloor, shownHud.signFace, static_cast<double>(shownHud.signDist));
    if (shownHud.anim.active) {
        // M4 step 4.2: what the animation view costs. Instances drawn and bones uploaded are the render thread's
        // averages per frame over the second; the skinning time is the simulation thread's (the poses of the last 60
        // ticks).
        log->Write(
            "ANIM_VIEW: stats instances_drawn=%.1f bones_uploaded=%.0f | skin_us_avg_per_tick=%u skin_us_max_tick=%u "
            "poses_per_s=%u animators=%u | frame_ms_avg=%.2f frame_ms_max=%.2f fps=%.1f paused=%d\n",
            a.Avg(a.skinnedDraws), a.Avg(a.bonesUploaded), shownHud.anim.skinAvgUs, shownHud.anim.skinMaxUs,
            shownHud.anim.posesPerSecond, shownHud.anim.animated, a.Avg(a.sumUs) / 1000.0,
            static_cast<double>(a.maxUs) / 1000.0, static_cast<double>(a.frames) / seconds,
            shownHud.anim.paused ? 1 : 0);
    }
    log->Flush();
}

void RenderTest::Impl::FinishRun(std::uint64_t nowUs, const char *how) {
    const Accumulator &a = run;
    const double seconds = static_cast<double>(nowUs - runStartUs) / 1000000.0;
    const double frames = static_cast<double>(a.frames);
    log->Write("FLY: summary run=%u %s profile=%s speed=x%d seconds=%.1f frames=%llu fps_avg=%.1f frame_ms_avg=%.2f "
               "frame_ms_max=%.2f\n",
               runId, how, platform::ClockProfileName(static_cast<platform::ClockProfile>(runProfile)), runSpeed,
               seconds, static_cast<unsigned long long>(a.frames), frames / (seconds > 0 ? seconds : 1.0),
               a.Avg(a.sumUs) / 1000.0, static_cast<double>(a.maxUs) / 1000.0);
    log->Write(
        "FLY: summary run=%u frames_ms le17=%llu le34=%llu le51=%llu over51=%llu | per frame draws=%.0f tris=%.0f "
        "entities_drawn=%.1f culled_frustum=%.1f culled_fog=%.1f | floors active=%.1f drawn=%.1f window_hidden=%.1f "
        "span=%.1f frustum=%.1f fog=%.1f kept_by_reach=%.1f\n",
        runId, static_cast<unsigned long long>(a.le17), static_cast<unsigned long long>(a.le34),
        static_cast<unsigned long long>(a.le51), static_cast<unsigned long long>(a.over51), a.Avg(a.draws),
        a.Avg(a.triangles), a.Avg(a.itemsDrawn), a.Avg(a.culledFrustum), a.Avg(a.culledFog), a.Avg(a.floorsActive),
        a.Avg(a.floorsDrawn), a.Avg(a.floorsWindow), a.Avg(a.floorsSpan), a.Avg(a.floorsFrustum), a.Avg(a.floorsFog),
        a.Avg(a.floorsReach));
    log->Flush();
    runActive = false;
    run = Accumulator{};
}

// Starts and ends the measured window of a fly-through run from the HUD state the simulation published.
void RenderTest::Impl::TrackRun(std::uint64_t nowUs) {
    if (shownHud.flyState == FlyState::Running) {
        if (runActive && shownHud.flyRun != runId) {
            FinishRun(nowUs, "replaced");
        }
        if (!runActive) {
            runActive = true;
            runId = shownHud.flyRun;
            runStartUs = nowUs;
            runProfile = static_cast<int>(shownHud.profile);
            runSpeed = shownHud.flySpeed;
            run = Accumulator{};
        }
    } else if (runActive) {
        FinishRun(nowUs, shownHud.flyState == FlyState::Finished ? "finished" : "cancelled");
    }
}

// The simulation thread applied the clocks of a new profile (ClocksApplied): switch the vsync interval and the MSAA
// target.
void RenderTest::Impl::FollowProfileSwitch() {
    const std::uint32_t seq = reconfigSeq.load(std::memory_order_acquire);
    if (seq != seenReconfigSeq) {
        seenReconfigSeq = seq;
        const auto profile = static_cast<platform::ClockProfile>(reconfigProfile.load(std::memory_order_acquire));
        const render::ProfileSettings s = render::SettingsFor(profile);
        log->Write(
            "PROFILE: render switch to %s: msaa %dx -> %dx, vsync interval %d -> %d (updateWorld every %d tick(s): "
            "hook only)\n",
            platform::ClockProfileName(profile), renderer.Samples(), s.msaaSamples, renderer.VsyncInterval(),
            s.vsyncInterval, s.updateWorldEveryNthTick);
        renderer.RequestReconfigure(s.msaaSamples, s.vsyncInterval);
        reconfigureStarted = true;
    }
}

void RenderTest::Impl::NoteSlowFrame(const FrameTimes &times) {
    const platform::FileAccessTotals accesses = platform::ReadFileAccessTotals();
    const bool play = shownHud.runMode && !layerTakes;
    const std::uint32_t intervalUs = static_cast<std::uint32_t>(renderer.VsyncInterval()) * 16667u;
    // from the end of one frame to the end of the next; only between two gameplay frames (not across a load or a menu), and not
    // across a pause by the system (over 2 s)
    const std::uint64_t took = lastTimes.end != 0 ? times.end - lastTimes.end : 0;
    if (play && lastWasPlay && took > intervalUs + kSlowFrameExtraUs && took < 2000000) {
        if (slowLineUs != 0 && times.end - slowLineUs < kSlowFrameEveryUs) {
            ++slowUnsaid;
        } else {
            slowLineUs = times.end;
            const render::FrameStats &st = renderer.Stats();
            const auto ms = [](std::uint64_t us) { return static_cast<unsigned long>((us + 500) / 1000); };
            log->Write("SLOWFRAME: %lu ms between two frames (floor %d): outside the frame %lu ms, jobs and snapshot %lu ms, draw %lu ms "
                       "of it swap %lu ms, memory log %lu ms; file accesses meanwhile (all threads) %lu, %lu KiB, %lu ms; draws %u, "
                       "triangles %u, skinned %u, signs %u; %u more slow frames not logged\n",
                       ms(took), shownHud.playerFloor, ms(times.start - lastTimes.end), ms(times.draw - times.start),
                       ms(times.drawn - times.draw), ms(st.swapMicros), ms(times.end - times.drawn),
                       static_cast<unsigned long>(accesses.count - lastAccesses.count),
                       static_cast<unsigned long>((accesses.bytes - lastAccesses.bytes) >> 10),
                       ms(accesses.micros - lastAccesses.micros), st.drawCalls, st.triangles, st.skinnedDraws, st.canvasTextsDrawn,
                       slowUnsaid);
            slowUnsaid = 0;
        }
    }
    lastWasPlay = play;
    lastTimes = times;
    lastAccesses = accesses;
}

void RenderTest::Frame() {
    Impl &d = *impl_;
    if (!rendererReady_) {
        return;
    }
    Impl::FrameTimes times;
    times.start = platform::MonotonicMicros();
    char line[LogQueue::kLineBytes];
    while (d.logQueue.Pop(line)) {
        d.log->Write("%s\n", line);
    }
    // M6 step 6.1: the app's state first, then the run's snapshot. The simulation thread publishes in the opposite order (the
    // run's snapshot and HUD, then the app's view), so a new view is never paired with an older snapshot.
    // M7 7.1: a request to build or free a debug scene is taken BEFORE the snapshot and the HUD are acquired and carried out after, so
    // that a free the simulation thread asked for (after publishing an empty snapshot) never leaves the frame holding a stale one.
    const int pendingJob = d.jobRequest.exchange(Impl::kJobNone, std::memory_order_acq_rel);
    d.layerTakes = d.layer.poll != nullptr && d.layer.poll(d.layer.user);
    d.exchange.Acquire();
    if (d.hud.Acquire()) {
        d.shownHud = d.hud.Front();
    }
    d.RunPendingJob(pendingJob);
    d.FollowProfileSwitch();
    d.renderer.SetDisplayGamma(d.playerGamma.load(std::memory_order_acquire) * kGammaPresets[d.shownHud.overlay.gamma]);
    render::FrameHooks hooks;
    hooks.overlay = &Impl::OverlayThunk;
    hooks.user = &d;
    times.draw = platform::MonotonicMicros();
    // a menu or the loading screen: the 2D layer alone, no scene pass (SceneRenderer::DrawOverlayFrame); a profile switch that
    // is under way (render test only) needs the real frames to finish
    if (d.layerTakes && !d.renderer.Reconfiguring()) {
        d.renderer.DrawOverlayFrame(hooks);
    } else {
        d.renderer.DrawFrame(d.exchange.Front(), hooks);
    }

    times.drawn = platform::MonotonicMicros();
    const unsigned draws2d = painter::DrawCalls() - d.painterDrawCalls; // this frame's 2D layer (D-189)
    d.painterDrawCalls += draws2d;

    d.ServiceMemoryLog();
    const std::uint64_t now = platform::MonotonicMicros();
    times.end = now;
    d.NoteSlowFrame(times);
    const render::FrameStats &st = d.renderer.Stats();
    if (st.reconfiguring || d.renderer.Reconfiguring()) {
        // Black frames of a switch are not measurements: start the windows again afterwards.
        d.lastFrameUs = 0;
        d.windowStartUs = 0;
        d.second = Accumulator{};
        return;
    }
    if (d.reconfigureStarted) {
        d.reconfigureStarted = false;
        d.switchBusy.store(false, std::memory_order_release);
        d.log->Write("PROFILE: render switch done: msaa=%dx vsync_interval=%d\n", d.renderer.Samples(),
                     d.renderer.VsyncInterval());
        d.log->Flush();
        d.lastFrameUs = now;
        return;
    }
    d.TrackRun(now);
    if (d.lastFrameUs != 0) {
        const std::uint64_t frameUs = now - d.lastFrameUs;
        d.second.Add(frameUs, st, d.shownHud.floors, draws2d);
        if (d.runActive) {
            d.run.Add(frameUs, st, d.shownHud.floors, draws2d);
        }
    }
    d.lastFrameUs = now;
    if (d.windowStartUs == 0) {
        d.windowStartUs = now;
    } else if (now - d.windowStartUs >= kStatsIntervalUs) {
        if (d.shownHud.dbg.enabled) { // hidden: nothing is written (the normal boot and error lines only)
            d.RenderNumbersSecond(now);
            d.LogSecond(now);
        } else {
            d.renderNumbers = DebugRenderNumbers{};
        }
        d.windowStartUs = now;
        d.second = Accumulator{};
    }
}

} // namespace debug
