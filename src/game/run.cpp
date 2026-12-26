#include "game/run.h"
#include "game/run_start.h"

#include "core/blitz_math.h"
#include "core/run_save.h"
#include "core/save_data.h"
#include "engine/audio/audio.h"
#include "engine/audio/sound_scene.h"
#include "engine/collision/world.h"
#include "engine/render/mesh.h"
#include "engine/render/resource_set.h"
#include "engine/scene/scene.h"
#include "engine/scene/view_cull.h"
#include "engine/scene/vignette.h"
#include "game/collision_types.h"
#include "game/death.h"
#include "game/death_loop.h"
#include "game/run_snapshot.h"
#include "game/safe_point.h"
#include "game/debug_events.h"
#include "game/enemies.h"
#include "game/events/act_ending.h"
#include "game/events/act_ending_2.h"
#include "game/events/event_debug.h"
#include "game/floor_placement.h"
#include "game/game_audio.h"
#include "game/game_context.h"
#include "game/generation.h"
#include "game/glimpses.h"
#include "game/intro_host.h"
#include "game/intro_loop.h"
#include "game/intro_skip.h"
#include "game/pause_blur.h"
#include "game/player_loop.h"
#include "game/resources.h"
#include "game/scene_host.h"
#include "game/screen_state.h"
#include "game/sequence_clock.h"
#include "game/sounds.h"
#include "game/state.h"
#include "game/teleport.h"
#include "game/update_floors.h"
#include "platform/runtime.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace game {
namespace {

// game.bb:488-491: the player's pivot (the start place and facing: run_start.h).
constexpr float kPivotStartX = -2.5f, kPivotStartY = -1.3f, kPivotStartZ = -0.5f; // 489 (before the run starts)

} // namespace

struct Run::Impl {
    // --- what the run owns
    std::unique_ptr<scene::Scene> scene;
    std::unique_ptr<collision::World> world;
    FloorStack floors;
    scene::ViewCull view;
    render::Mesh cube;
    bool cubeBuilt = false;
    GameResources res;
    GameState state;
    Sounds snd;
    GameAudio audio;
    std::unique_ptr<audio::SoundScene> soundScene;
    core::blitz::Random rng;
    PlayerSettings cfg;
    GameLog log;
    scene::SnapshotExchange *exchange = nullptr;
    int everyNth = 1;
    bool ready = false;

    // --- the run in progress
    Section section = Section::Upper;
    std::int32_t seed = 0;
    bool seedForced = false;
    bool classicRun = false; // D-195, D-197: the balance column of the run, for its save
    scene::EntityId doorEntity = scene::kNoEntity, labelEntity = scene::kNoEntity; // CreateMap's door and label cubes
    std::uint32_t ticks = 0;
    bool doRender = true;
    // the pause screen: one pass of its loop every 20 ms (`Delay 20`, game.bb:921) = 50 per second: the accumulator
    // adds 50 per 1/60 s tick and a pass costs 60 (units of 1/3 ms)
    int pauseAccum = 0;
    bool startHit = false;         // KeyHit(1) latched until the next call that reads it
    bool pauseLoopEntered = false; // the first paused tick has run the iteration's IntroLight; the loop passes do not
    // M6 step 6.5 (D-152): the pause menu's Quit (confirmed) is read by the loop's next pass where the original reads
    // `KeyDown(57)` (game.bb:957-960); it replaces the enter-button rule of D-142 item 9.
    bool pauseQuitFromMenu = false;
    bool pauseTitleShown = true; // the app hides "PAUSED" while its Settings / Controls pages are on top of it
    // D-171 (post-port, presentation only): the pause screen's blur build-up with a cap and the fast recovery after the
    // resume; the game's own BlurTimer is untouched (game/pause_blur.h).
    PauseBlur pauseBlur;
    // A16 (D-186, debug only): the pause put away while the debug menu is up (game/debug_rules.h)
    HeldPause heldPause;
    bool quitRequested = false;
    bool suspended = false;
    bool cantPauseShown = false;
    int cantPauseGrey = 0;
    int floorsBuilt = 0;
    // the death screen (game.bb:5482-5530): one pass of its loop every 20 ms (`Delay 20`), like the pause screen's
    int deathAccum = 0;
    bool deathQuitArmed = false; // DEVIATION(D-143, as D-142 item 9): the enter button must be up once before it quits
    int restarts = 0;            // RestartGame calls of this run (the log and the HUD)
    // M5 step 5.4: the blocking loops of the original as sequences (docs/ARCHITECTURE.md "Sequences")
    ScreenState screen; // what the 2D side shows: the last Flip of a sequence (the intro, the credits)
    bool seqActive =
        false; // a handler of UpdateFloors began a loop (white-out or credits): the rest of its tick is owed
    int seqResumeFloor = 0;   // the floor whose handler began it
    SequenceClock seqClock;   // the clock of the loop's passes (game/sequence_clock.h)
    int seqPasses = 0;        // passes run (the HUD)
    // C10 (D-178): the credits' music, by ticks since the loop's first pass
    int creditsTick = 0;
    credits_music::Cue creditsCue;
    void CreditsMusicTick();
    bool introActive = false; // the "SCP done" screen / the intro (game.bb:742-801)
    bool idle = true;         // M6 step 6.1: no run is going (before the first StartRun, after EndRun): Tick does nothing
    IntroState intro;
    SequenceClock introClock;
    bool introArmed = false, introPrevHeld = false, introKeyLatch = false;
    IntroSkip introSkip; // M6 step 6.5: hold the enter button for 1 s or press it three times (plan 15.5, D-152)
    void SkipIntro();
    bool russian = false; // the language of the intro pictures
    int eventPreset = 0;  // the debug tools: the set-piece preset the debug menu forces
    AdvanceState advance; // the debug menu's next milestone: the chain in progress (debug_events.h)
    bool debugNoKill =
        false; // the milestones in the middle of a chase: the player cannot be killed until the event is over
    bool SequenceTick();
    void BeginSequence();
    void BeginIntro(bool playIntro);
    void IntroTick(const GameInput &in);
    void AfterFloors(const GameInput &in);
    static void PublishThunk(void *user);
    // the debug enemy spawner (step 5.2): which preset the next spawn makes, and the enemies it made (they kill on
    // touch)
    int enemyPreset = 0;
    int forcedEvent = 0; // step 5.3: the event the debug menu forces (an index of game/events/event_debug.h)
    // M6 step 6.3 (D-153): noclip. `noclipHome` is where the collider stood when it began (a valid place).
    bool noclip = false;
    float noclipHomeX = 0, noclipHomeY = 0, noclipHomeZ = 0, noclipHomeYaw = 0;
    void NoclipStep(const GameInput &in);
    void SetNoclip(bool on);
    // timing diagnostics (console finding of step 5.2: one simulation stall of 2.8 s): the phases of a RestartGame in
    // microseconds, and the slow ticks (over 50 ms) of the run
    std::uint64_t restartT0 = 0;
    std::uint64_t restartFreeUs = 0, restartMapUs = 0, restartSceneUs = 0, restartGlimpseUs = 0;
    bool restartedThisTick = false;
    int slowTicksLogged = 0;
    int debugEnemies[kMaxEnemies] = {};
    int debugEnemyCount = 0;
    void DebugTouchKills();

    // --- the Host of player_loop.h over the scene, the audio and the RNG
    struct LoopHost {
        Impl &d;
        int Rand(int from, int to) { return d.rng.Rand(from, to); }
        float ColliderX() { return d.scene->EntityX(d.state.collider); }
        float ColliderY() { return d.scene->EntityY(d.state.collider); }
        float ColliderZ() { return d.scene->EntityZ(d.state.collider); }
        float ColliderYaw() { return d.scene->EntityYaw(d.state.collider); }
        void MoveCollider(float x, float y, float z) { d.scene->MoveEntity(d.state.collider, x, y, z); }
        void TurnCollider(float p, float y, float r) { d.scene->TurnEntity(d.state.collider, p, y, r); }
        void RotateCollider(float p, float y, float r) { d.scene->RotateEntity(d.state.collider, p, y, r); }
        void PositionCamera(float x, float y, float z) { d.scene->PositionEntity(d.state.camera, x, y, z); }
        void MoveCamera(float x, float y, float z) { d.scene->MoveEntity(d.state.camera, x, y, z); }
        void TurnCamera(float p, float y, float r) { d.scene->TurnEntity(d.state.camera, p, y, r); }
        void RotateCamera(float p, float y, float r) { d.scene->RotateEntity(d.state.camera, p, y, r); }
        void CameraZoom(float zoom) { d.scene->CameraZoom(d.state.camera, zoom); }
        void CameraFogRange(float near, float far) { d.scene->CameraFogRange(d.state.camera, near, far); }
        void AmbientLight(float v) { d.scene->AmbientLight(v, v, v); }
        void UpdateBlur(float power) { d.scene->UpdateBlur(power); }
        audio::ChannelId PlaySound(audio::SoundId sound) { return d.audio.PlaySound(sound); }
        bool ChannelPlaying(audio::ChannelId channel) { return d.audio.ChannelPlaying(channel); }
        void ChannelVolume(audio::ChannelId channel, float volume) { d.audio.ChannelVolume(channel, volume); }
        void LoopSound(audio::SoundId sound) { d.audio.LoopSound(sound); }
        void EmitSoundCollider(audio::SoundId sound) { d.audio.EmitSound(sound, *d.scene, d.state.collider); }
        void EmitSoundAmbient(audio::SoundId sound) { d.audio.EmitSound(sound, *d.scene, d.state.SoundEmitter); }
        void PositionSoundEmitter(float x, float y, float z) { d.scene->PositionEntity(d.state.SoundEmitter, x, y, z); }
        int CountCollisions() { return d.world->CountCollisions(d.state.collider); }
        float CollisionY(int i) { return d.world->CollisionY(d.state.collider, i); }
    };

    // The Host of death_loop.h (RestartGame, the death screen's passes) over the run: the scene host plus what only the
    // run can do (the floor stack, the door and label, the map and the glimpse sprites, the published frame).
    struct RunHost : SceneHost {
        RunHost(Impl &impl, GameContext &g) : SceneHost(g), d(impl) {}
        Impl &d;
        // RenderWorld of the death screen's pass: the snapshot is taken in UpdateBlur, right after it, so that the
        // renderer draws the frame and copies it into the blur history (the convention of PauseStep and the main loop).
        void RenderWorld() {}
        void UpdateBlur(float power) {
            d.scene->UpdateBlur(power);
            d.PublishFrame();
        }
        void FreeFloors() {
            d.restartT0 = platform::MonotonicMicros(); // RestartGame starts here (game.bb:5349)
            d.FreeFloorsOnly();
        }
        void FreeEnemyEmitter(scene::EntityId e) { FreeEntity(e); }
        void FreeDoorAndLabel() { d.FreeDoorAndLabel(); }
        void CreateMap() {
            const std::uint64_t a = platform::MonotonicMicros();
            d.restartFreeUs = a - d.restartT0; // everything freed before the new map
            game::CreateMap(d.rng, d.state.section, d.state.plan);
            const std::uint64_t b = platform::MonotonicMicros();
            d.BuildFloors();
            const std::uint64_t c = platform::MonotonicMicros();
            d.restartMapUs = b - a;   // the plan: the Rand draws
            d.restartSceneUs = c - b; // the scene: door, label, 168 floors and signs
        }
        void CreateGlimpses() {
            const std::uint64_t a = platform::MonotonicMicros();
            game::CreateGlimpses(d.rng, d.state.section, d.state.plan);
            GameContext g = d.Context();
            CreateGlimpseSprites(g);
            d.restartGlimpseUs = platform::MonotonicMicros() - a;
        }
    };

    GameContext Context() { return GameContext{state, *scene, *world, floors, rng, audio, snd, res, cfg, log}; }

    ~Impl() {
        if (cubeBuilt) {
            render::DestroyMesh(cube);
        }
    }

    bool KeyHitStart() { // KeyHit(1): the presses since the last call
        const bool hit = startHit;
        startHit = false;
        return hit;
    }

    void ResetState();
    void TearDown();
    void FreeFloorsOnly();
    void FreeDoorAndLabel();
    bool DeathPass(const GameInput &in);
    void AfterKill(const GameInput &in);
    bool BuildFloors();
    void PublishFrame();
    void PauseStep(const GameInput &in);
    void EndPauseBlur();
    // --- the debug tools (D-186)
    DebugFacts Facts() const;
    DebugReply Allowed(DebugAction action, const char *what);
    void DropHeldPause();
    void Tick(const GameInput &in);
    void StartRun(Section sec, std::int32_t sd, bool forced);
    void LogActs();

    // --- D-197: saving between floors (safe_point.h, run_snapshot.h, core/run_save.h)
    int savedFloor = 0;         // the deepest floor of this map that was saved, or its first floor
    bool neverSave = false;     // a debug tool changed this run: it is played on, never saved
    bool loadedHeld = false;    // the run was loaded and stands where it was saved: the save is still on the card
    std::uint8_t snapshot[core::kRunPayloadCapacity];
    void SaveTick();
    bool ContinueSavedRun();
    void PrepareRun();
};

// The Globals at their values at program start (game.bb:405-711), except the player's settings and the entities that
// the whole program keeps (the camera, the collider, the sound emitter, the vignette). A placement new: GameState is
// large and the simulation thread's stack is 64 KiB.
void Run::Impl::ResetState() {
    const float sensitivity = state.Sensitivity;
    const scene::EntityId camera = state.camera, collider = state.collider, emitter = state.SoundEmitter,
                          vignette = state.vignette;
    state.~GameState();
    new (&state) GameState();
    state.Sensitivity = sensitivity;
    state.camera = camera;
    state.collider = collider;
    state.SoundEmitter = emitter;
    state.vignette = vignette;
}

// The floors, signs and the door and label pair of the old run. The first part of what RestartGame frees
// (game.bb:5349-5353: For room.FLOORS = Each FLOORS: FreeEntity room\mesh, room\sign) and, for the door and the label,
// DEVIATION(D-142): the original leaks a new pair of cubes at every CreateMap; two identical cubes in the same place
// change nothing, and the entity pool of this port is finite.
void Run::Impl::FreeFloorsOnly() {
    for (int n = 0; n <= kFloorAmount; ++n) {
        const scene::EntityId e = floors.EntityOf(n);
        if (e != scene::kNoEntity) {
            world->SetPickWhenHidden(e, false);
            audio.EntityFreed(*scene, e);
            const scene::EntityId sign = floors.SignOf(n);
            if (sign != scene::kNoEntity) {
                audio.EntityFreed(*scene, sign);
            }
        }
    }
    floors.Clear(*scene);
}

void Run::Impl::FreeDoorAndLabel() {
    for (const scene::EntityId e : {doorEntity, labelEntity}) {
        if (e != scene::kNoEntity) {
            audio.EntityFreed(*scene, e);
            scene->FreeEntity(e);
        }
    }
    doorEntity = labelEntity = scene::kNoEntity;
    state.door = state.label = scene::kNoEntity;
}

// What a new run (the debug menu's restart) does with the entities of the old run: everything RestartGame
// frees, plus the channels. RestartGame itself (a death) is death_loop.h.
// A14: EVERY channel of the run, not only the five the game keeps (a radio message, a sting or any other `PlaySound` whose
// channel is not kept, 2D, 3D or streamed): in the original the program ends on each way out, and all sound with it. The
// port goes on to the menu (whose music is not a channel) or to a new run.
void Run::Impl::TearDown() {
    if (!ready) {
        return;
    }
    for (int k = 0; k < state.glimpses.Size(); ++k) {
        audio.EntityFreed(*scene, state.glimpses[k].obj);
        scene->FreeEntity(state.glimpses[k].obj);
    }
    state.glimpses.Clear();
    for (int k = 0; k < state.objects.Size(); ++k) {
        audio.EntityFreed(*scene, state.objects[k].mesh);
        scene->FreeEntity(state.objects[k].mesh);
    }
    state.objects.Clear();
    for (int h = state.enemies.First(); h >= 0; h = state.enemies.Next(h)) {
        const Enemy &e = *state.enemies.Get(h);
        audio.EntityFreed(*scene, e.obj);
        scene->FreeEntity(e.obj);
        audio.EntityFreed(*scene, e.collider);
        scene->FreeEntity(e.collider);
        audio.EntityFreed(*scene, e.soundemitter);
        scene->FreeEntity(e.soundemitter);
    }
    state.enemies.Clear();
    FreeFloorsOnly();
    FreeDoorAndLabel();
    const unsigned stopped = audio.StopAllChannels();
    log.Write("GAME: run torn down: %u sounds stopped (every channel of the run)", stopped);
}

// game.bb:2271-2288 (the door and the label) and the CreateFloor calls of 2554-2745, from the plan.
bool Run::Impl::BuildFloors() {
    const MapPlan &plan = state.plan;
    const DoorAndLabel dl = CreateDoorAndLabel(*scene, res.cube, res.cubeGeometry, res.doorTexture, res.labelTexture);
    doorEntity = dl.door;
    labelEntity = dl.label;
    state.door = dl.door; // the globals `door` and `label` (501) get their handles here
    state.label = dl.label;
    floorsBuilt = 0;
    bool ok = true;
    for (int i = 0; i <= kFloorAmount; ++i) {
        const FloorPlan &fp = plan.floors[i];
        if (fp.room == Room::None) {
            continue;
        }
        FloorRoom room;
        if (!LookupFloorRoom(res, fp.room, room)) {
            log.Write("GAME: FAIL the mesh of floor %d (%s) is not in the loaded set", i, RoomName(fp.room));
            ok = false;
            continue;
        }
        if (!floors.AddFloor(*scene, room, i, fp.hasSign ? fp.sign : nullptr)) {
            log.Write("GAME: FAIL floor %d was not added (entity pool or floor stack full)", i);
            ok = false;
            continue;
        }
        world->SetPickWhenHidden(floors.EntityOf(i), true); // picks see the floors the window hides (D-139 item 6)
        ++floorsBuilt;
    }
    return ok;
}

// RenderWorld (game.bb:1283): the audio side effects of RenderWorld, then the culling layers and the snapshot for the
// render thread. The floor window follows PlayerFloor.
void Run::Impl::PublishFrame() {
    audio.RenderWorld(*scene);
    // ORIGINAL-BUG(OB-043) / DEVIATION(D-177): every published frame, so that every CameraZoom (game.bb:1205, 4223, 4368)
    // is covered
    scene::FitVignette(*scene, state.vignette, scene->Camera(state.camera)->zoom);
    view.Begin(scene->WorldTransform(state.camera), *scene->Camera(state.camera), scene->CameraCount());
    // The window follows where the collider IS (M5 step 5.4, console finding C): PlayerFloor was computed at the start
    // of the tick, before a teleport of this tick moved the player.
    floors.Update(*scene, view, PlayerFloorAtY(scene->EntityY(state.collider)));
    if (exchange != nullptr) {
        scene->Publish(exchange->Back());
        exchange->Publish();
    }
}

void Run::Impl::LogActs() {
    // The non-zero FloorActions of the map in a few lines: "floor:ACT/timer". Not a comparison with the PC (the seed
    // differs), a record for the owner's notes.
    char line[176];
    int len = 0;
    int lines = 0;
    line[0] = '\0';
    for (int i = 0; i <= kFloorAmount; ++i) {
        const int act = state.plan.floorActions[i];
        if (act == 0 || (state.plan.floorTimer[i] == 0 && act != ACT_TRANSITION)) {
            continue;
        }
        char item[40];
        const int n = std::snprintf(item, sizeof item, " %d:%s/%d", i, ActName(act), state.plan.floorTimer[i]);
        if (len + n >= static_cast<int>(sizeof line) - 1) {
            log.Write("GAME: acts%s", line);
            ++lines;
            len = 0;
            line[0] = '\0';
        }
        std::memcpy(line + len, item, static_cast<std::size_t>(n) + 1);
        len += n;
    }
    if (len > 0 && lines < 8) {
        log.Write("GAME: acts%s", line);
    }
}

// What a new run and a loaded one (D-197) do first: the old run goes, everything of this class is as at the first start.
void Run::Impl::PrepareRun() {
    TearDown();
    ResetState();
    idle = false; // M6 step 6.1: a run is going from here
    savedFloor = 0;
    neverSave = false;
    loadedHeld = false;
    ticks = 0;
    // D-186 (port only): the blur history still holds the picture of the run before; the original starts a run in a new
    // program, with a black one
    scene->DropBlurHistory();
    pauseAccum = 0;
    pauseBlur.Reset();
    heldPause.Reset();
    scene->SetBlurTexelOffset(0.0f);
    deathAccum = 0;
    deathQuitArmed = false;
    slowTicksLogged = 0;
    restarts = 0;
    debugEnemyCount = 0;
    advance = AdvanceState{};
    debugNoKill = false;
    noclip = false; // a new run starts with the collider's type set again below (the run start code), so noclip is simply over
    startHit = false;
    pauseQuitFromMenu = false;
    pauseTitleShown = true;
    quitRequested = false;
    cantPauseShown = false;
    pauseLoopEntered = false;
    screen = ScreenState{}; // M5 step 5.4: no sequence, no intro
    seqActive = false;
    seqClock.Start();
    seqPasses = 0;
    introActive = false;
}

// --- game.bb:707-849 for one section
void Run::Impl::StartRun(Section sec, std::int32_t sd, bool forced) {
    PrepareRun();
    core::RunSave().Drop(); // D-197: a new game replaces the saved run (the menu has asked)
    // D-195: the run's balance numbers, by the Settings row as it is now; nothing changes them until the next run (the
    // row is grayed out during a run, and a death's RestartGame keeps them).
    const bool classic = core::Save().Settings().classicBalance != 0;
    state.balance = BalanceFor(classic);
    classicRun = classic;
    section = sec;
    state.section = sec; // M5 step 5.4: the launcher's choice, which the events change (3646, 4040)
    // M6 step 6.2: the run's statistics and the menu's default section, written once per run start (port only).
    core::Save().CountRunStarted();
    core::Save().SetLastSection(static_cast<unsigned>(sec));
    core::Save().Commit();
    seed = sd;
    seedForced = forced;
    GameContext g = Context();
    audio.SetGamePaused(false);

    // 486, 678: the lights and the fog before the first tick
    scene->AmbientLight(static_cast<float>(cfg.Brightness + 34), static_cast<float>(cfg.Brightness + 34),
                        static_cast<float>(cfg.Brightness + 34));
    scene->CameraFogRange(state.camera, 1.0f, 6.3f);
    scene->CameraZoom(state.camera, 1.0f);
    // 489-491 (and RestartGame 5376-5379): the pivot of the player at the pre-run place
    scene->EntityType(state.collider, 0);
    scene->PositionEntity(state.collider, kPivotStartX, kPivotStartY, kPivotStartZ);
    scene->EntityRadius(state.collider, state.ColliderXRadius, state.ColliderYRadius);
    scene->EntityType(state.collider, hit_player);

    // 402, 707
    rng.Seed(seed);
    state.AmbientTimer = rng.Rand(500, 2000);

    // 716-720: CreateMap, then CreateGlimpses
    CreateMap(rng, section, state.plan);
    const bool floorsOk = BuildFloors();
    CreateGlimpses(rng, section, state.plan);
    CreateGlimpseSprites(g);

    // 729-801: the "SCP done" screen and the intro run BEFORE the first tick, after the map is made: the host starts
    // them with Run::BeginIntro right after this call (M5 step 5.4); without it the run starts as with skipintro on,
    // and without the done screen (the main menu of M6 owns that flow). Neither draws a random number, so the order of
    // the RNG (the match timer below) is the original's either way.
    // 805-823: the start position and the facing (run_start.h; D-160 item 1: every run starts as the first one does)
    PlaceColliderAtRunStart(*scene, state.collider, section, state.ColliderDefaultY, state.GameStarted,
                            state.DeepMusicON);
    state.PlayerFloor = PlayerFloorAtY(scene->EntityY(state.collider)); // 827
    state.collider_oldy = scene->EntityY(state.collider);
    savedFloor = state.PlayerFloor; // D-197: the first save is one floor further
    // 847
    state.MatchTimer = rng.Rand(15600, 30000);

    log.Write("GAME: run start section=%s balance=%s seed=%d%s floors=%d glimpses=%d entities=%d ambient_timer=%d "
              "match_timer=%d player_floor=%d%s",
              SectionName(section), BalanceName(classic), static_cast<int>(seed),
              forced ? " (forced)" : " (MilliSecs)", floorsBuilt,
              state.glimpses.Size(), scene->EntityCount(), state.AmbientTimer, state.MatchTimer, state.PlayerFloor,
              floorsOk ? "" : " FAIL: some floors are missing");
    LogActs();
    // The first snapshot, which the render thread draws until the first Tick publishes. The original's first rendered
    // frame is the first tick's, with introtimer = 150: ambient 0 and fog 0.1 .. 0.1 (game.bb:882-884), i.e. black; the
    // same two commands here keep a bright frame of the stairwell from the origin off the screen at the start.
    scene->AmbientLight(0.0f, 0.0f, 0.0f);
    scene->CameraFogRange(state.camera, 0.1f, 0.1f);
    PublishFrame();
}

// --- game.bb:887-934: one pass of `While IsPaused`
void Run::Impl::PauseStep(const GameInput &in) {
    GameState &s = state;
    // 889-891: Cls, RenderWorld, UpdateBlur(0.97), BlurTimer = 250. (The texts of 892-918 are drawn by the render
    // thread from the HUD: game/run_overlay.cpp.) The blur is applied before the snapshot so that the renderer copies
    // this frame into the history, as the original's UpdateBlur does after its RenderWorld.
    // DEVIATION(D-171, owner request 2026-12-12): presentation only, `BlurTimer = 250` stays (the enemies read it,
    // 1975). (a) The renderer samples the history bilinear and a fraction of a texel off (`PauseBlur::kTexelOffset`), as
    // Blitz3D's D3D7 sprite does by half a texel; that is what makes the picture visibly blur while paused on the PC, and
    // an exactly sampled feedback of a still picture does not;
    // (b) the build-up stops after `PauseBlur::kBuildUpPasses` passes: later passes leave the history alone (no
    // UpdateBlur) and the renderer keeps drawing the held picture with the last power (0.97).
    scene->SetBlurTexelOffset(PauseBlur::kTexelOffset);
    if (pauseBlur.BuildUpPass()) {
        scene->UpdateBlur(PauseBlur::kPausePower);
        if (pauseBlur.Passes() == PauseBlur::kBuildUpPasses) {
            log.Write("GAME: pause blur: the build-up is held after %d passes (%.1f s); the picture stays as it is until the resume",
                      PauseBlur::kBuildUpPasses, static_cast<double>(PauseBlur::kBuildUpPasses) / 50.0);
        }
    }
    s.BlurTimer = PauseBlur::kPauseBlurTimer;
    PublishFrame();
    // 920-933
    if (s.PauseTimer > 200) {
        s.PauseBool = true;
    } else if (s.PauseTimer < 100) {
        s.PauseBool = false;
    }
    if (s.PauseBool) {
        s.PauseTimer = s.PauseTimer - 1;
    } else {
        s.PauseTimer = s.PauseTimer + 1;
    }
    // 936-947: KeyDown(12) and KeyDown(13), "-" and "=" change `Sensitivity` (+-0.01, +-0.05 after a long press) and
    // PutINIValue stores it; 949 `Sensitivity = Max(0.1, Min(10, Sensitivity))`, 950 `SensTimer = Max(0, SensTimer -
    // 1)`. DEVIATION(D-152): the D-pad keys of M5 (D-142 item 9) are gone; the look sensitivity is the Settings row of
    // the pause menu (range 0.1 .. 10, kept by the save data), so nothing in this pass changes it. The clamp stays.
    s.Sensitivity = core::blitz::Max(0.1f, core::blitz::Min(10.0f, s.Sensitivity));
    s.SensTimer = core::blitz::ToInt(core::blitz::Max(0.0f, static_cast<float>(s.SensTimer - 1)));
    // 952-956: KeyHit(1) ends the pause (Start, or the pause menu's Resume: Run::RequestResume latches the same hit)
    if (KeyHitStart()) {
        s.IsPaused = false;
        s.PauseTimer = 0;
        audio.SetGamePaused(false);
    }
    // 957-960: KeyDown(57) quits. DEVIATION(D-142 item 9, D-152): the enter button is the menu's confirm now; the quit
    // is the pause menu's "Quit to main menu" after its confirmation dialog (Run::RequestQuit), read by this pass.
    if (pauseQuitFromMenu) {
        pauseQuitFromMenu = false;
        s.QUIT = false;
        s.IsPaused = false;
        quitRequested = true; // the voices stay paused: EndRun stops them and only then lifts the pause (A14)
    }
    // D-171: the loop ends (a resume, or the quit): exact sampling again, and the 250-tick tail of the blur that
    // `BlurTimer = 250` leaves is recovered in `PauseBlur::kRecoveryTicks` ticks instead (AfterKill).
    if (!s.IsPaused) {
        EndPauseBlur();
    }
}

void Run::Impl::EndPauseBlur() {
    log.Write("GAME: pause blur: the pause ended after %d build-up passes; the blur recovers in %d ticks (BlurTimer "
              "stays %.0f)",
              pauseBlur.Passes(), PauseBlur::kRecoveryTicks, static_cast<double>(state.BlurTimer));
    scene->SetBlurTexelOffset(0.0f);
    pauseBlur.EndPause();
}

// --- one pass of `While QUIT`, game.bb:852-1865 (solo)
void Run::Impl::Tick(const GameInput &in) {
    GameState &s = state;
    LoopHost host{*this};
    GameContext g = Context();
    ++ticks;
    s.MouseDown1 = in.interact; // M5 step 5.4: MouseDown(1), read by the events

    // 742-801 (M5 step 5.4): the "SCP done" screen and the intro run before the first tick of the run.
    if (introActive) {
        // DEVIATION(D-154, owner 2026-12-07): a Start (Esc) pressed during the done screen or the intro is IGNORED. Blitz's KeyHit(1)
        // counts the presses since its last call and the intro never calls it, so the original would pause the run at once after the
        // intro; the owner finds that confusing ("ignore pause during the intro"). The latch is cleared every intro tick.
        startHit = false;
        IntroTick(in);
        return;
    }
    startHit = startHit || in.pauseHit;
    // 4012-4017, 4294-4357 (M5 step 5.4): a blocking loop of an ending started inside UpdateFloors on an earlier tick.
    // The original does nothing else while it runs; when it is over the handler carries on after it, UpdateFloors goes
    // on with the floors after that one and part B, and the rest of the iteration follows.
    if (seqActive) {
        if (!state.events.ending.whiteout) {
            CreditsMusicTick();
        }
        if (!SequenceTick()) {
            audio.EndTick();
            return;
        }
        UpdateFloors(g, seqResumeFloor);
        if (SequencePending(s)) {
            BeginSequence();
            audio.EndTick();
            return;
        }
        AfterFloors(in);
        return;
    }

    // 5482-5530: the iteration is inside Kill's death-screen loop. Only the loop's pass runs (one per 20 ms); the pass
    // that ends in a restart goes on with the rest of the iteration, the code after `If KillTimer>0 Then Kill()` (1283
    // on).
    if (s.DeathScreen) {
        deathAccum += 50; // 50 per 1/60 s; a pass costs 60: 50 passes per second (Delay 20)
        bool goOn = false;
        if (deathAccum >= 60) {
            deathAccum -= 60;
            goOn = DeathPass(in);
        }
        if (!goOn) {
            audio.EndTick();
            return;
        }
        AfterKill(in);
        return;
    }

    // 870-885: the match lights up. The pause loop of 887-934 runs INSIDE one iteration, after this block, so a pause
    // runs it once (on its first tick) and the loop's own passes do not.
    if (!(s.IsPaused && pauseLoopEntered)) {
        IntroLight(s, host, snd, cfg);
    }

    // 887-934: While IsPaused. Each tick that has a pass due runs one; the loop ends inside a pass, and the rest of the
    // iteration (the code after the loop) then runs in the same tick.
    if (s.IsPaused) {
        pauseLoopEntered = true;
        pauseAccum += 50; // 50 per 1/60 s; a pass costs 60: 50 passes per second (Delay 20)
        if (pauseAccum >= 60) {
            pauseAccum -= 60;
            PauseStep(in);
        }
        if (s.IsPaused || !s.QUIT) {
            audio.EndTick();
            return;
        }
        pauseLoopEntered = false;
    }

    // 963-984: Esc
    if (KeyHitStart()) {
        if (s.KillTimer == 0) {
            const bool timerRunning =
                s.PlayerFloor >= 0 && s.PlayerFloor <= kFloorAmount && s.FloorTimer(s.PlayerFloor) > 1;
            if (timerRunning && s.GameStarted) {
                s.PauseTimer = 150; // "Can't pause on this floor" (the text is drawn by the overlay)
            } else {
                s.IsPaused = true;
                s.PauseTimer = 100;
                pauseAccum = 10; // the first pass of the loop is not delayed: it runs on the next tick
                pauseLoopEntered = false;
                pauseTitleShown = true;
                audio.SetGamePaused(true);
            }
        }
    }

    // 963-995: the frame limit as the D-108 profile (UpdateWorld and RenderWorld every Nth tick)
    doRender = (s.elapsedloops % everyNth) == 0;
    s.elapsedloops = s.elapsedloops + 1;

    // 1008-1040: the music, PlayerFloor, the fog breathing
    MusicAndFog(s, host, snd);
    // M6 step 6.2 (port only, no game.bb line): the deepest PlayerFloor ever reached goes into the save data's
    // statistics (kept in memory here, written at the next commit moment: a run's start, a death, an ending, quit).
    if (s.PlayerFloor >= 0) {
        core::Save().NoteFloor(static_cast<unsigned>(s.PlayerFloor));
    }
    // 1041-1122: sprint, stamina, the match flicker, stamina regeneration
    float speedMultiplier = SprintAndStamina(s, host, in, snd, cfg);
    if (noclip) {
        // M6 step 6.3 (D-153, port only): the debug menu's free-flying camera replaces the player's movement and gravity;
        // everything else of the tick (the enemies, the floors, the events, the glimpses) runs as it does
        NoclipStep(in);
        UpdateEnemies(g);
    } else {
        // 1124-1208: movement
        Movement(s, host, in, snd, speedMultiplier);
        // 1209-1211
        UpdateEnemies(g);
        // 1213-1262: the input history, gravity, the floor contact, ambient sounds, the fall
        GravityAndSounds(s, host, snd, speedMultiplier);
    }
    // 1264
    UpdateFloors(g);
    DebugAdvanceTick(g, advance, debugNoKill); // the debug milestone chain: what it waited for may have happened
    if (SequencePending(s)) { // M5 step 5.4: a handler began a blocking loop; the rest of this iteration waits for it
        BeginSequence();
        audio.EndTick();
        return;
    }
    AfterFloors(in);
}

// 1265-1283: what follows UpdateFloors in the iteration. Split out of Tick in M5 step 5.4: after a blocking loop of an
// ending the iteration goes on here.
void Run::Impl::AfterFloors(const GameInput &in) {
    GameState &s = state;
    GameContext g = Context();
    // DEVIATION(D-195, OB-045; both balances): the monsters no event can reach any more, two floors behind the player
    PruneLeftoverEnemies(g);
    // 1266-1267
    UpdateGlimpses(g);
    DebugTouchKills();
    if (debugNoKill || noclip) {
        s.KillTimer = 0; // the debug milestones that land in a chase (game/debug_events.h); noclip cannot die (D-153)
    }
    // 1269
    if (s.KillTimer > 0) {
        core::RunSave().Drop(); // D-197: at the hit, seconds before the death screen; nothing happens the next times
        loadedHeld = false;
        Kill(g);
        if (s.DeathScreen) { // 5480-5482: the loop's first pass runs at once, the next ones every 20 ms
            core::Save().CountDeath(); // M6 step 6.2: one death per death screen; written with the statistics
            core::Save().Commit();
            deathAccum = 0;
            deathQuitArmed = !in.quitHeld;
            if (!DeathPass(in)) {
                audio.EndTick();
                return;
            }
        }
    }
    AfterKill(in);
}

// --- M5 step 5.4: the blocking loops of the original as sequences (docs/ARCHITECTURE.md "Sequences")

void Run::Impl::PublishThunk(void *user) {
    static_cast<Impl *>(user)->PublishFrame();
}

// UpdateFloors returned because a handler began a loop: remember where to carry on and start the loop's clock. The
// first pass runs on the next tick (the loop's first statements ran in this tick's handler).
void Run::Impl::BeginSequence() {
    seqActive = true;
    seqClock.Start();
    seqPasses = 0;
    creditsTick = 0;
    creditsCue = {};
    seqResumeFloor = state.events.ending.whiteout ? state.events.ending.floor : state.events.ending_2.floor;
    log.Write("GAME: sequence begins: %s on floor %d (the original's blocking loop of %s)",
              state.events.ending.whiteout ? "white-out" : "credits", seqResumeFloor,
              state.events.ending.whiteout ? "game.bb:4012-4017" : "game.bb:4294-4357");
}

// C10 (D-178): the envelope of the track under the credits, and its log lines. Counted in ticks, so that a system suspend
// stops it with the credits. Reads and writes nothing of the game.
void Run::Impl::CreditsMusicTick() {
    creditsCue = credits_music::CueAt(creditsTick, russian);
    const double seconds = static_cast<double>(creditsTick) / credits_music::kTicksPerSecond;
    switch (credits_music::MarkAt(creditsTick, russian)) {
    case credits_music::Mark::Start:
        log.Write("GAME: credits music: start at tick %d (%.2f s), fading in over %d ticks; the first sung words are due at "
                  "tick %d",
                  creditsTick, seconds, credits_music::kFadeInTicks, credits_music::kCardTick);
        break;
    case credits_music::Mark::Ducked:
        log.Write("GAME: credits music: under the speech at tick %d (%.2f s): level %.3f (%.1f dB)", creditsTick, seconds,
                  static_cast<double>(creditsCue.level), static_cast<double>(credits_music::DuckDb(russian)));
        break;
    case credits_music::Mark::Rise:
        log.Write("GAME: credits music: the speech is over, the rise starts at tick %d (%.2f s)", creditsTick, seconds);
        break;
    case credits_music::Mark::Normal:
        log.Write("GAME: credits music: normal level reached at tick %d (%.2f s)", creditsTick, seconds);
        break;
    case credits_music::Mark::None:
        break;
    }
    ++creditsTick;
}

// One tick of a loop's clock: the passes that are due run, each on the original's own times (its Delays, and the
// vertical blank of each Flip, game/sequence_clock.h). True once the last pass has run and its Delay has passed: the
// iteration goes on.
bool Run::Impl::SequenceTick() {
    GameContext g = Context();
    const bool done = seqClock.Tick([&]() {
        PassTiming timing;
        bool over;
        if (state.events.ending.whiteout) {
            over = EndingWhiteoutStep(g, timing); // 4012-4017: Cls, UpdateWorld, RenderWorld, Delay 20 (31 passes)
        } else {
            FramePublisher publisher;
            publisher.publish = &Impl::PublishThunk;
            publisher.user = this;
            over = Ending2CreditsStep(g, screen, publisher, timing); // 4294-4357: one pass of the credits, Delay 16
        }
        PassCost cost;
        cost.delayMs = timing.delayMs;
        cost.flips = timing.flips;
        cost.over = over;
        return cost;
    });
    seqPasses = seqClock.Passes();
    if (!done) {
        return false;
    }
    seqActive = false;
    if (!state.QUIT) { // 4352: the credits are over, `While QUIT` of the main loop ends with this iteration
        core::RunSave().Drop(); // D-197: the run is over
        core::Save().MarkEnding(1); // M6 step 6.2: ENDING_2 seen (port only; the original keeps nothing of it)
        core::Save().Commit();
        quitRequested = true;
        log.Write(
            "GAME: the credits are over (QUIT = False, game.bb:4352): the host decides what follows (M6: the menu)");
    } else {
        log.Write("GAME: sequence over after %d passes: the handler carries on (game.bb:4018)", seqPasses);
    }
    return true;
}

// --- M5 step 5.4: the "SCP done" screen and the intro (game.bb:742-801), before the first tick of the run

void Run::Impl::BeginIntro(bool playIntro) {
    intro = IntroState{};
    intro.playIntro = playIntro;
    introActive = true;
    introClock.Start();
    introArmed = false;
    introPrevHeld = false;
    introKeyLatch = false;
    introSkip.Reset();
    screen = ScreenState{};
    screen.kind = ScreenKind::Black; // the screen before the first Flip of 748
    log.Write("GAME: intro begins: the done screen%s, language %s (game.bb:742-801)",
              playIntro ? " and the intro" : " only", russian ? "ru" : "en");
}

void Run::Impl::IntroTick(const GameInput &in) {
    // KeyHit(57): the enter button went down. DEVIATION(D-142 item 9, as the pause screen's quit): it must have been up
    // once since the screen came up, so that the button that started the run does not skip the screen.
    if (!in.quitHeld) {
        introArmed = true;
    }
    if (in.quitHeld && introArmed && !introPrevHeld) {
        introKeyLatch = true;
    }
    introPrevHeld = in.quitHeld;
    // M6 step 6.5 (plan 15.5, D-152): the player's skip. Port only, no game.bb line: the original has none. Only once
    // the intro proper runs (the pictures and the voice, `pc` >= 4: not on the done screen, which already waits for the
    // button). Owner, 2026-12-07 (D-154, changing D-152): ALWAYS, also on the very first play; the "seen once" condition (the save data's
    // `introSeen`) is gone, `introSeen` is still recorded below.
    if (intro.playIntro && intro.pc >= 4 && intro.pc < 99) {
        if (introSkip.Tick(in.quitHeld)) {
            SkipIntro();
        }
    } else {
        introSkip.Reset();
    }
    const bool finished = introClock.Tick([&]() {
        IntroHost host(audio, screen, introKeyLatch);
        PassCost cost;
        cost.over = IntroStep(intro, state, host, snd); // runs up to the next Delay of the original
        cost.delayMs = host.delayMs;
        cost.flips = host.flips;
        return cost;
    });
    if (finished) {
        introActive = false;
        screen = ScreenState{}; // the world again
        if (intro.playIntro) {
            core::Save().MarkIntroSeen(); // M6 step 6.2: the intro played to its end or was skipped by the player
            core::Save().Commit();
        }
        log.Write("GAME: intro over: the first tick of the run follows");
    }
    audio.EndTick();
}

// M6 step 6.5: the player's skip ends the intro exactly where the original's own last statement does: `pc = 99` is the
// state IntroStep reaches by itself after the second voice (case 11, game.bb:795-797) and is the debug skip's state of
// step 5.4 (Run::DebugSkipSequence). IntroStep takes no random-number source (the Host has no Rand: the intro cannot
// draw one), so the RNG is untouched whatever `pc` it is skipped from. The two things a skip adds to that state: the
// intro's voice stops (a natural end has no voice playing; the debug skip lets it run on), and the clock starts again
// so that the pass that ends the sequence runs on the next tick instead of after the Delay the skipped pass still owed.
void Run::Impl::SkipIntro() {
    audio.StopChannel(state.SoundChannel); // game.bb:774, 794: the intro's two voice lines
    intro.pc = 99;
    introClock.Start();
    introSkip.Reset();
    log.Write("GAME: the intro was skipped by the player (hold %d ticks or %d presses of the enter button, plan 15.5)",
              IntroSkip::kHoldTicks, IntroSkip::kPressesToSkip);
}

// DEBUG (step 5.2): nothing in UpdateEnemies kills the player, the events do (`If
// Distance2(EntityX(CurrEnemy\collider), ...) < 0.8 Then KillTimer = max(KillTimer, 1)`, game.bb:4896 and a dozen
// more). Until they are ported (steps 5.3 and 5.4) the enemies of the debug spawner (debug menu) kill the player the
// same way, right after UpdateFloors / UpdateGlimpses, where the events run. Not original logic: the owner sees the
// kill, the death screen and the restart without waiting for an event.
void Run::Impl::DebugTouchKills() {
    GameState &s = state;
    int kept = 0;
    for (int k = 0; k < debugEnemyCount; ++k) {
        const Enemy *e = EnemyOf(s, debugEnemies[k]);
        if (e == nullptr) {
            continue; // deleted: forget it
        }
        debugEnemies[kept++] = debugEnemies[k];
        const float dist = core::blitz::Distance2(scene->EntityX(e->collider), scene->EntityY(e->collider),
                                                  scene->EntityZ(e->collider), scene->EntityX(s.collider),
                                                  scene->EntityY(s.collider), scene->EntityZ(s.collider));
        if (dist < 0.8f && s.KillTimer == 0) {
            s.KillTimer = 1; // KillTimer = max(KillTimer, 1) with KillTimer = 0
            log.Write("GAME: debug enemy #%d touched the player (Distance2 %.2f < 0.8): KillTimer = 1", debugEnemies[k],
                      static_cast<double>(dist));
        }
    }
    debugEnemyCount = kept;
}

// One pass of the death screen's loop (game.bb:5482-5530, death_loop.h) with the keys of this tick. True when the pass
// restarted the game (RestartGame ran, KillTimer is 0) and the rest of the iteration follows; false while the screen
// goes on and after a quit.
bool Run::Impl::DeathPass(const GameInput &in) {
    GameContext g = Context();
    RunHost host(*this, g);
    if (!in.quitHeld) {
        deathQuitArmed = true;
    }
    const bool keyHit = KeyHitStart();
    const bool quitKey = in.quitHeld && deathQuitArmed;
    const DeathStep result = DeathScreenPass(state, host, snd, state.section, cfg.Brightness, keyHit, quitKey);
    if (result == DeathStep::Quit) { // 5527 If KeyDown(57) Then End: QUIT = False, the host decides (M6: the main menu)
        state.QUIT = false;
        quitRequested = true;
        return false;
    }
    if (result == DeathStep::Restarted) {
        ++restarts;
        savedFloor = state.PlayerFloor; // D-197: a new map
        deathAccum = 0;
        restartedThisTick = true;
        const std::uint64_t total = platform::MonotonicMicros() - restartT0;
        log.Write("GAME: restart #%d took %.1f ms (free %.1f, CreateMap %.1f, glimpses %.1f, scene %.1f)", restarts,
                  static_cast<double>(total) / 1000.0, static_cast<double>(restartFreeUs) / 1000.0,
                  static_cast<double>(restartMapUs) / 1000.0, static_cast<double>(restartGlimpseUs) / 1000.0,
                  static_cast<double>(restartSceneUs) / 1000.0);
        log.Write("GAME: restart #%d (RestartGame, game.bb:5348) section=%s floors=%d glimpses=%d entities=%d "
                  "player_floor=%d started=%d",
                  restarts, SectionName(state.section), floorsBuilt, state.glimpses.Size(), scene->EntityCount(),
                  state.PlayerFloor, state.GameStarted ? 1 : 0);
        LogActs();
        return true;
    }
    return false;
}

// The rest of one iteration, from the line after `If KillTimer>0 Then Kill()` (game.bb:1271) to the end of the loop.
void Run::Impl::AfterKill(const GameInput &in) {
    GameState &s = state;
    // 1283: If DoRender Then UpdateWorld : RenderWorld
    const bool renderedThisTick = doRender;
    if (doRender) {
        // The floor under the player must collide, wherever UpdateFloors or an event just put him (FloorStack::Follow).
        floors.Follow(*scene, PlayerFloorAtY(scene->EntityY(state.collider)));
        world->UpdateWorld();
    }
    // 1285-1302 comes right after RenderWorld; the snapshot is taken after it so that it carries this tick's UpdateBlur
    // (the renderer draws the frame, then copies it into the blur history).
    LoopHost host{*this};
    {
        // DEVIATION(D-171, owner request 2026-12-12): presentation only. In the 250 ticks after a resume the original
        // passes 0.7 + BlurTimer/1000 (0.95 falling to 0.7) and the camera smears heavily for about 4 s. While the tail
        // is still the pause's own (nothing but this block's countdown has changed BlurTimer), the power handed to the
        // renderer is the short ramp of `PauseBlur::RampPower` instead; BlurTimer itself is counted exactly as the
        // original counts it, and any other source of blur (an event, the death) gets the original's power.
        struct TailHost {
            LoopHost &base;
            float tailPower;
            bool tail;
            void UpdateBlur(float power) { base.UpdateBlur(tail ? tailPower : power); }
        };
        const bool tail = pauseBlur.TailThisTick(s.BlurTimer, s.KillTimer);
        TailHost tailHost{host, tail ? pauseBlur.TailPower() : 0.0f, tail};
        BlurByState(s, tailHost);
        pauseBlur.BlockDone(tail, s.BlurTimer);
    }
    if (renderedThisTick) {
        PublishFrame();
    }

    // 1843-1848: "Can't pause on this floor": the grey is the value before the decrement
    cantPauseShown = s.PauseTimer > 0 && !s.IsPaused;
    cantPauseGrey = s.PauseTimer;
    if (cantPauseShown) {
        s.PauseTimer = s.PauseTimer - 1;
    }
    // 1850-1854
    if (!s.IsPaused) {
        MouseLook(s, host, LookStickToMouseSpeed(in.lookX), LookStickToMouseSpeed(in.lookY), cfg);
    } else {
        FrozenCamera(s, host);
    }
    // 1856-1864
    if (renderedThisTick) {
        FollowCamera(s, host);
        SaveTick();
    }
    audio.EndTick();
}

// D-197, at the end of a rendered tick of normal play (the last thing that changes the game's state): writes the run at the first
// safe point of a floor deeper than the last one, and lets go of a loaded save once the run has left the place it was saved at.
void Run::Impl::SaveTick() {
    GameState &s = state;
    const bool safe = IsSafePoint(s, audio.ChannelPlaying(s.SoundChannel));
    if (loadedHeld && (s.PlayerFloor != savedFloor || s.enemies.Size() != 0 || s.KillTimer != 0)) {
        loadedHeld = false;
        core::RunSave().Drop();
        log.Write("GAME: the loaded run has left floor %d: its save is removed", savedFloor);
    }
    if (neverSave || !safe || s.PlayerFloor <= savedFloor) {
        return;
    }
    RunExtras extras;
    extras.seed = seed;
    extras.classic = classicRun;
    extras.door = doorEntity;
    extras.label = labelEntity;
    GameContext g = Context();
    savedFloor = s.PlayerFloor;
    const std::size_t size = WriteRunSnapshot(g, extras, snapshot, sizeof snapshot);
    if (size == 0) {
        log.Write("GAME: FAIL the run could not be saved on floor %d (its state does not fit the format)", s.PlayerFloor);
        return;
    }
    core::RunInfo info;
    info.section = static_cast<std::uint8_t>(s.section);
    info.classicBalance = classicRun ? 1 : 0;
    info.floor = static_cast<std::uint16_t>(s.PlayerFloor);
    core::RunSave().Store(info, snapshot, size);
    log.Write("GAME: the run is saved on floor %d (%u bytes, tick %u)", s.PlayerFloor, static_cast<unsigned>(size),
              static_cast<unsigned>(ticks));
}

bool Run::Impl::ContinueSavedRun() {
    const core::RunSaveState &saved = core::RunSave();
    if (!saved.HasRun()) {
        return false;
    }
    PrepareRun();
    GameContext g = Context();
    audio.SetGamePaused(false);
    RunSnapshotReader reader(saved.Payload(), saved.PayloadSize());
    RunExtras extras;
    bool ok = reader.ReadRunState(g, extras) && BuildFloors();
    if (ok) {
        extras.door = doorEntity;
        extras.label = labelEntity;
        ok = reader.ReadRunScene(g, extras);
    }
    if (!ok) {
        TearDown();
        ResetState();
        idle = true;
        core::RunSave().Drop();
        log.Write("GAME: FAIL the saved run does not hold together: it is removed");
        return false;
    }
    classicRun = extras.classic;
    seed = extras.seed;
    seedForced = false;
    section = state.section;
    savedFloor = state.PlayerFloor;
    loadedHeld = true;
    log.Write("GAME: run continued section=%s balance=%s floor=%d glimpses=%d entities=%d", SectionName(section),
              BalanceName(classicRun), state.PlayerFloor, state.glimpses.Size(), scene->EntityCount());
    PublishFrame();
    return true;
}

// --- the public side

Run::Run() : impl_(std::make_unique<Impl>()) {}
Run::~Run() = default;

bool Run::Ready() const {
    return impl_->ready;
}

bool Run::Init(const RunSetup &setup) {
    Impl &d = *impl_;
    d.log.Set(setup.sink, setup.sinkUser);
    d.exchange = setup.exchange;
    d.everyNth = setup.updateWorldEveryNthTick < 1 ? 1 : setup.updateWorldEveryNthTick;
    platform::Log *boot = setup.log;
    auto fail = [&](const char *what) {
        if (boot != nullptr) {
            boot->Write("GAME: FAIL %s\n", what);
            boot->Flush();
        }
        return false;
    };
    if (setup.resources == nullptr || setup.exchange == nullptr) {
        return fail("the run needs the resource set and a snapshot exchange");
    }
    d.scene = std::make_unique<scene::Scene>();
    d.world = std::make_unique<collision::World>(*d.scene);
    scene::Scene &s = *d.scene;

    const char *cubeError = nullptr;
    if (!render::CreateCubeMesh(d.cube, cubeError)) {
        return fail("CreateCube");
    }
    d.cubeBuilt = true;
    GameLog bootLog; // Init runs on the main thread: its lines go straight to boot.log
    if (boot != nullptr) {
        bootLog.Set([](void *user, const char *line) { static_cast<platform::Log *>(user)->Write("%s\n", line); },
                    boot);
    }
    if (!BuildGameResources(*setup.resources, s, &d.cube, d.res, bootLog)) {
        return fail("a texture or the sign font of the game set is missing (see the GAME: lines above)");
    }

    // The signs of the floors: the shared sign.jpg and the Pretext atlas (D-138)
    d.floors.SetSignResources(d.res.sign, &d.res.sign.font->view);

    GameState &st = d.state;
    // 472-478: the camera, its range, fog and the listener (microphone = CreateListener(camera))
    st.camera = s.CreateCamera();
    s.CameraRange(st.camera, 0.001f, 10.0f);
    s.CameraFogMode(st.camera, 1);
    s.CameraFogRange(st.camera, 1.0f, 2.5f);
    s.CameraFogColor(st.camera, 0.0f, 0.0f, 0.0f);
    d.audio.Bind(setup.audio, nullptr);
    if (setup.audio != nullptr) {
        d.soundScene = std::make_unique<audio::SoundScene>(*setup.audio);
        if (!d.soundScene->CreateListener(s, st.camera)) {
            return fail("CreateListener");
        }
        d.audio.Bind(setup.audio, d.soundScene.get());
    }
    s.CreateBlurImage(); // 481
    // 486: AmbientLight Brightness+34
    s.AmbientLight(static_cast<float>(d.cfg.Brightness + 34), static_cast<float>(d.cfg.Brightness + 34),
                   static_cast<float>(d.cfg.Brightness + 34));
    // 488-491: the player's pivot
    st.collider = s.CreatePivot();
    s.PositionEntity(st.collider, kPivotStartX, kPivotStartY, kPivotStartZ);
    s.EntityType(st.collider, hit_player);
    s.EntityRadius(st.collider, st.ColliderXRadius, st.ColliderYRadius);
    // 504-505: the sound emitter
    st.SoundEmitter = s.CreatePivot();
    s.ScaleEntity(st.SoundEmitter, 0.1f, 0.1f, 0.1f);
    // 644-652: the collision table
    const int refused = SetupCollisions(*d.world);
    if (refused != 0) {
        return fail("the collision table was refused");
    }
    // 659-668: the vignette (OB-003, D-137)
    st.vignette = scene::CreateVignette(s, st.camera, d.res.fogTexture);
    // 678: the fog of the start
    s.CameraFogRange(st.camera, 1.0f, 6.3f);

    // 517-615: the sounds
    if (boot != nullptr) {
        LoadGameSounds(d.audio, d.snd, *boot);
    }
    d.ready = true;
    if (boot != nullptr) {
        boot->Write("GAME: run ready entities=%d textures ok, sounds %u loaded %u missing, audio %s\n", s.EntityCount(),
                    d.snd.loaded, d.snd.missing, setup.audio != nullptr ? "on" : "OFF (no SoLoud)");
        boot->Flush();
    }
    return true;
}

std::int32_t Run::MilliSecs() {
    return static_cast<std::int32_t>(platform::MonotonicMicros() / 1000);
}

void Run::StartRun(Section section, std::int32_t seed, bool forced) {
    if (impl_->ready) {
        impl_->StartRun(section, seed, forced);
    }
}

bool Run::ContinueSavedRun() {
    return impl_->ready && impl_->ContinueSavedRun();
}

void Run::Tick(const GameInput &input) {
    if (!impl_->ready || impl_->suspended || impl_->idle) {
        return;
    }
    Impl &d = *impl_;
    d.restartedThisTick = false;
    const collision::Stats picksBefore = d.world->PeekStats();
    const audio::EngineStats audioBefore = d.audio.Active() ? d.audio.Engine()->Stats() : audio::EngineStats{};
    const std::uint64_t t0 = platform::MonotonicMicros();
    d.Tick(input);
    const std::uint64_t us = platform::MonotonicMicros() - t0;
    if (us > 50000) { // a tick of the simulation over 50 ms (the budget is 16.7 ms): where the stalls are
        if (d.slowTicksLogged < 20) {
            ++d.slowTicksLogged;
            const char *state = d.restartedThisTick     ? "restart"
                                : d.state.DeathScreen   ? "death screen"
                                : d.state.KillTimer > 0 ? "dying"
                                                        : "alive";
            // step 5.3: what the picks cost in this tick (EntityVisible and LinePick calls, their time, the box tests
            // and the candidates that reached a mesh)
            const collision::Stats &now = d.world->PeekStats();
            d.log.Write(
                "GAME: slow tick %.1f ms at tick %u (state: %s, enemies %d; picks: %u EntityVisible + %u LinePick = "
                "%.1f ms, %u box tests, %u candidates)",
                static_cast<double>(us) / 1000.0, static_cast<unsigned>(d.ticks), state, d.state.enemies.Size(),
                now.visibilityTests - picksBefore.visibilityTests, now.picks - picksBefore.picks,
                static_cast<double>(now.pickMicros - picksBefore.pickMicros) / 1000.0,
                now.pickBoxTests - picksBefore.pickBoxTests, now.pickCandidates - picksBefore.pickCandidates);
            // step 5.3 (console finding: one core at 100% during BLUR): the audio side of this tick. The calls are the
            // plays this tick asked for (PlaySound, PlaySoundAt, EmitSound); refused and noSlot are the plays the
            // engine could not start; failed are the ones the mixer gave no voice (counted so far, not per tick); the
            // ring high-water mark is the most commands that ever waited at once
            if (d.audio.Active()) {
                const audio::EngineStats a = d.audio.Engine()->Stats();
                d.log.Write(
                    "GAME: slow tick audio: %u plays this tick, refused %u (+%u), no slot %u (+%u), voices failed "
                    "%u (+%u), voices playing %u (mixed %u), command ring high-water %u of %u",
                    a.plays - audioBefore.plays, a.refused, a.refused - audioBefore.refused, a.noSlot,
                    a.noSlot - audioBefore.noSlot, a.playFailed, a.playFailed - audioBefore.playFailed, a.voices,
                    a.activeVoices, a.queue.highWater, static_cast<unsigned>(audio::CommandQueue::kCapacity));
            }
        } else if (d.slowTicksLogged == 20) {
            ++d.slowTicksLogged;
            d.log.Write("GAME: slow tick lines stop here (20 per run)");
        }
    }
}

void Run::BeginIntro(bool playIntro) {
    if (impl_->ready) {
        impl_->BeginIntro(playIntro);
    }
}

bool Run::IntroActive() const {
    return impl_->introActive;
}

void Run::SetRussian(bool russian) {
    impl_->russian = russian;
}

bool Run::Russian() const {
    return impl_->russian;
}

void Run::SetSuspended(bool suspended) {
    Impl &d = *impl_;
    d.suspended = suspended;
    // while the render test is up the voices are held; the pause screen's own state is kept, also while the debug menu
    // has it put away (D-186)
    d.audio.SetGamePaused(suspended || d.state.IsPaused || d.heldPause.Held());
}

bool Run::QuitRequested() const {
    return impl_->quitRequested;
}

void Run::ClearQuitRequest() {
    impl_->quitRequested = false;
    impl_->state.QUIT = true;
}

// M6 step 6.1: the way out of a run for the app flow. The pause screen's quit, the death screen's quit and the end of the
// credits leave the original's main loop with QUIT = False (game.bb:957-959, 5527, 4352) and the program ends there; the port's
// host decides what follows, and it is the main menu. What a new run does first (the debug menu's restart) is exactly
// what ends this one: the entities of the run are freed and its channels stopped (TearDown), then the run waits for the next
// StartRun. No tick runs in between; nothing of the run's logic changes.
void Run::EndRun() {
    Impl &d = *impl_;
    if (!d.ready || d.idle) {
        return;
    }
    d.TearDown();
    d.audio.SetGamePaused(false); // the pause screen holds the voices; the next run must not inherit that
    d.audio.EndTick(); // no tick follows in the menu: the run's queued commands are consumed now, not in the next run
    d.quitRequested = false;
    d.state.QUIT = true;
    d.heldPause.Reset();
    d.idle = true;
    d.log.Write("GAME: run ended: the entities are freed and every sound of the run is stopped; the host decides what follows");
}

bool Run::Idle() const {
    return impl_->idle;
}

// --- M6 step 6.5 (D-152): the pause menu and the settings of the app

void Run::RequestResume() {
    Impl &d = *impl_;
    if (d.ready && !d.idle && d.state.IsPaused) {
        d.startHit = true; // the Esc of 949, read by the next pass of the pause loop
    }
}

void Run::RequestQuit() {
    Impl &d = *impl_;
    if (d.ready && !d.idle && d.state.IsPaused) {
        d.pauseQuitFromMenu = true; // the Space of 957, read by the next pass of the pause loop
    }
}

// The pause rule of game.bb:963-984 for a suspend: `If KeyHit(1) Then If KillTimer = 0 Then If (FloorTimer(PlayerFloor)
// > 1 And GameStarted) Then PauseTimer = 150 Else IsPaused = True ...`. Same test, no key, so no PauseTimer = 150 (the
// "Can't pause on this floor" text) when it refuses: the run simply goes on, as the original's would after a sleep.
bool Run::OpenPauseIfAllowed() {
    Impl &d = *impl_;
    GameState &s = d.state;
    if (!d.ready || d.idle || d.introActive || d.seqActive || s.DeathScreen || s.IsPaused || s.KillTimer != 0) {
        return false;
    }
    const bool timerRunning = s.PlayerFloor >= 0 && s.PlayerFloor <= kFloorAmount && s.FloorTimer(s.PlayerFloor) > 1;
    if (timerRunning && s.GameStarted) {
        d.log.Write(
            "GAME: resumed from suspend on floor %d: pausing is not allowed here (FloorTimer %d), the run goes on",
            s.PlayerFloor, s.FloorTimer(s.PlayerFloor));
        return false;
    }
    s.IsPaused = true;
    s.PauseTimer = 100;
    d.pauseAccum = 10; // the first pass of the loop is not delayed: it runs on the next tick (as the Esc block above)
    d.pauseLoopEntered = false;
    d.pauseTitleShown = true;
    d.startHit = false; // a Start press from before the suspend must not close the screen at once
    d.audio.SetGamePaused(true);
    d.log.Write("GAME: resumed from suspend on floor %d: the pause screen is open (plan 15.4)", s.PlayerFloor);
    return true;
}

void Run::SetPauseTitleShown(bool shown) {
    impl_->pauseTitleShown = shown;
}

void Run::SetPlayerSettings(int brightness, float sensitivity, bool invertLookY) {
    Impl &d = *impl_;
    d.cfg.Brightness = brightness < 10 ? 10 : (brightness > 150 ? 150 : brightness);
    d.state.Sensitivity = core::blitz::Max(0.1f, core::blitz::Min(10.0f, sensitivity));
    d.cfg.InvertMouse = invertLookY;
}

// The phase of the run that Tick is in, in the order Tick tests them (the intro, a blocking loop of an ending, the death
// screen, the pause screen). Read-only.
Run::Phase Run::CurrentPhase() const {
    const Impl &d = *impl_;
    if (!d.ready || d.idle) {
        return Phase::Idle;
    }
    if (d.introActive) {
        return Phase::Intro;
    }
    if (d.seqActive) {
        return d.state.events.ending.whiteout ? Phase::WhiteOut : Phase::Credits;
    }
    if (d.state.DeathScreen) {
        return Phase::Dead;
    }
    return d.state.IsPaused ? Phase::Paused : Phase::Playing;
}

credits_music::Cue Run::CreditsMusicCue() const {
    const Impl &d = *impl_;
    return d.ready && !d.idle && d.seqActive && !d.state.events.ending.whiteout ? d.creditsCue : credits_music::Cue{};
}

void Run::SetUpdateWorldEveryNthTick(int n) {
    impl_->everyNth = n < 1 ? 1 : n;
}

// --- the debug tools and their answers (D-186): nothing refuses without saying why

DebugFacts Run::Impl::Facts() const {
    DebugFacts f;
    f.ready = ready && !idle;
    f.intro = introActive;
    f.sequence = seqActive;
    f.deathScreen = state.DeathScreen;
    f.dying = state.KillTimer > 0;
    f.noclip = noclip;
    f.noKill = debugNoKill;
    return f;
}

DebugReply Run::Impl::Allowed(DebugAction action, const char *what) {
    DebugReply reply;
    reply.refusal = PhaseRefusal(action, Facts());
    if (!reply.Ok()) {
        log.Write("GAME: debug %s refused: %s", what, DebugRefusalKey(reply.refusal));
    } else {
        neverSave = true; // D-197: every debug tool that changes the run comes through here
    }
    return reply;
}

// A tool moved the player or changed the world while the pause was put away: the pause does not come back. It ends as a
// resume ends it (game.bb:952-956), and the frozen picture of the old place is not drawn over the new one.
void Run::Impl::DropHeldPause() {
    if (!heldPause.Drop()) {
        return;
    }
    state.PauseTimer = 0;
    pauseLoopEntered = false;
    EndPauseBlur();
    scene->DropBlurHistory();
    log.Write("GAME: debug: the game goes on after this; the pause screen does not come back");
}

bool Run::DebugHoldPause() {
    Impl &d = *impl_;
    if (!d.ready || d.idle || d.pauseQuitFromMenu || !d.heldPause.Hold(d.state.IsPaused)) {
        return false;
    }
    d.log.Write("GAME: debug: the pause is put away (%d blur passes); the debug menu holds the run",
                d.pauseBlur.Passes());
    return true;
}

bool Run::DebugReturnPause() {
    Impl &d = *impl_;
    if (!d.ready || d.idle || !d.heldPause.Return(d.state.IsPaused)) {
        return false;
    }
    d.pauseTitleShown = true;
    d.startHit = false; // a Start press from before must not close the screen at once
    d.audio.SetGamePaused(true);
    d.log.Write("GAME: debug: the pause screen is back, as it was");
    return true;
}

DebugReply Run::DebugJumpToFloor(int floor) {
    Impl &d = *impl_;
    DebugReply reply = d.Allowed(DebugAction::JumpToFloor, "floor jump");
    if (!reply.Ok()) {
        return reply;
    }
    const int to = floor < 0 ? 0 : (floor > kEndingSceneFloor ? kEndingSceneFloor : floor);
    reply = CheckFloorJump(d.state.section, d.state.PlayerFloor, floor, d.state.plan.floors[to].room != Room::None,
                           to > 0 && d.state.plan.floors[to - 1].room == Room::MapNothing);
    if (!reply.Ok()) {
        d.log.Write("GAME: debug jump to floor %d refused: %s (from floor %d, section %s)", floor,
                    DebugRefusalKey(reply.refusal), d.state.PlayerFloor, SectionName(d.state.section));
        return reply;
    }
    d.DropHeldPause();
    GameContext g = d.Context();
    TeleportToFloor(g, to);
    // TeleportToFloor leaves PlayerFloor = num / 2 until the next tick measures the collider (game.bb:5540); the menu
    // holds the ticks, and its next step or force counts from here
    d.state.PlayerFloor = to;
    d.log.Write("GAME: debug jump to floor %d (TeleportToFloor, game.bb:5537)", to);
    return reply;
}

// --- the debug tools of step 5.2 (simulation thread). The presets are the enemies of the original's events: texture
// and speed as `CreateEnemy(...) : CurrEnemy\speed = ...` set them (game.bb:3006 mental 0.013, 3158 mental 0.035, 4604
// and 4738 173 still, 3677 clothwander, 5158 eyekiller, 4253 unknown, 4882 173 0.01); the last entry removes every
// enemy.
namespace {
struct EnemyPreset {
    const char *name;
    scene::TextureId GameResources::*texture; // nullptr member: not an enemy (the "remove all" entry)
    float speed;
    bool removeAll;
};
const EnemyPreset kEnemyPresets[] = {
    {"mental 0.013 (slow)", &GameResources::mental, 0.013f, false},
    {"mental 0.035 (fast)", &GameResources::mental, 0.035f, false},
    {"mental 0.0 (still, idle anim)", &GameResources::mental, 0.0f, false},
    {"173 0.0 (still)", &GameResources::tex173, 0.0f, false},
    {"173 0.01 (trick)", &GameResources::tex173, 0.01f, false},
    {"173 0.035 (charge)", &GameResources::tex173, 0.035f, false},
    {"eyekiller 0.0", &GameResources::eyekiller, 0.0f, false},
    {"clothwander 0.0", &GameResources::clothwandertex, 0.0f, false},
    {"unknown 0.01", &GameResources::unknownTex, 0.01f, false},
    {"REMOVE ALL ENEMIES", nullptr, 0.0f, true},
};
constexpr int kEnemyPresetCount = static_cast<int>(sizeof(kEnemyPresets) / sizeof(kEnemyPresets[0]));
} // namespace

int Run::DebugEnemyPresetCount() {
    return kEnemyPresetCount;
}

const char *Run::DebugEnemyPresetNameAt(int index) {
    return kEnemyPresets[((index % kEnemyPresetCount) + kEnemyPresetCount) % kEnemyPresetCount].name;
}

int Run::DebugEnemyPreset() const {
    return impl_->enemyPreset;
}

void Run::DebugSetEnemyPreset(int index) {
    Impl &d = *impl_;
    d.enemyPreset = ((index % kEnemyPresetCount) + kEnemyPresetCount) % kEnemyPresetCount;
    d.log.Write("GAME: debug enemy preset: %s", kEnemyPresets[d.enemyPreset].name);
}

// The spawner (debug menu): makes the enemy of the preset 2.5 units in front of the player at the level of the player's feet (the
// events place theirs at FloorY - 0.5, CreateEnemy adds 0.2), or removes them all. It goes through CreateEnemy, so the
// enemy is the original's in every respect, including the first-tick animation quirk.
DebugReply Run::DebugSpawnEnemy() {
    Impl &d = *impl_;
    DebugReply reply = d.Allowed(DebugAction::SpawnEnemy, "spawn");
    if (!reply.Ok()) {
        return reply;
    }
    GameContext g = d.Context();
    const EnemyPreset &preset = kEnemyPresets[d.enemyPreset];
    if (preset.removeAll) {
        int n = 0;
        for (int h = d.state.enemies.First(); h >= 0;) {
            const int next = d.state.enemies.Next(h);
            DeleteEnemy(g, h);
            ++n;
            h = next;
        }
        d.log.Write("GAME: debug: %d enemies removed", n);
        if (n == 0) {
            reply.refusal = DebugRefusal::NoEnemy;
        } else {
            d.DropHeldPause();
        }
        return reply;
    }
    // a pivot 2.5 units ahead of the collider along its yaw (MoveEntity is along the entity's own axes)
    const scene::EntityId probe = d.scene->CreatePivot();
    if (probe == scene::kNoEntity) {
        d.log.Write("GAME: debug spawn: no entity left");
        reply.refusal = DebugRefusal::NoRoomForEnemy;
        return reply;
    }
    d.scene->PositionEntity(probe, d.scene->EntityX(d.state.collider), d.scene->EntityY(d.state.collider),
                            d.scene->EntityZ(d.state.collider));
    d.scene->RotateEntity(probe, 0.0f, d.scene->EntityYaw(d.state.collider), 0.0f);
    d.scene->MoveEntity(probe, 0.0f, 0.0f, 2.5f);
    const float x = d.scene->EntityX(probe), z = d.scene->EntityZ(probe);
    d.scene->FreeEntity(probe);
    // The height. The player's collider stands 0.724 above the floor, so `EntityY(collider) - 0.5` put the enemy's
    // ellipsoid (y radius 0.5) 0.276 INTO the floor, where Blitz's sweep ignores the plane (collision.cpp:205). The
    // events use FloorY - 0.5 with FloorY = -1-(PlayerFloor-1)*2 (game.bb:2893, 4383). Here: pick straight down from
    // FloorY + 0.5 over the spawn point and put the collider 0.5 + 0.01 above the surface, so its bottom is 1 cm above
    // it (also on stairs); CreateEnemy adds 0.2 itself. On a miss: FloorY - 0.5 as the events do. DEBUG ONLY:
    // CreateEnemy is the original's.
    const float floorY = static_cast<float>(-1 - (d.state.PlayerFloor - 1) * 2);
    float y = floorY - 0.5f;
    const char *how = "FloorY-0.5 (the pick missed)";
    if (d.world->LinePick(x, floorY + 0.5f, z, 0.0f, -3.0f, 0.0f) != scene::kNoEntity) {
        y = (d.world->PickedY() + 0.5f + 0.01f) - 0.2f;
        how = "PickedY+0.5+0.01";
    }
    const int h = CreateEnemy(g, x, y, z, g.res.*(preset.texture));
    Enemy *e = EnemyOf(d.state, h);
    if (e != nullptr) {
        e->speed = preset.speed;
        d.state.CurrEnemy = h; // CurrEnemy = CreateEnemy(...) as the events do
        if (d.debugEnemyCount < kMaxEnemies) {
            d.debugEnemies[d.debugEnemyCount++] = h; // kills on touch (DebugTouchKills)
        }
        d.log.Write("GAME: debug spawn %s at %.2f %.2f %.2f, collider y %.3f = %s, FloorY %.1f (enemies %d of %d)",
                    preset.name, static_cast<double>(x), static_cast<double>(y), static_cast<double>(z),
                    static_cast<double>(d.scene->EntityY(e->collider)), how, static_cast<double>(floorY),
                    d.state.enemies.Size(), HandlePool<Enemy, kMaxEnemies>::Capacity());
        d.DropHeldPause();
    } else {
        reply.refusal = DebugRefusal::NoRoomForEnemy; // CreateEnemy logged why
    }
    return reply;
}

// The kill (debug menu): the fall death's own line, `KillTimer = max(1, KillTimer)` (game.bb:1238), so the whole death
// follows: the camera falls, the red fade, YOU DIED, the restart.
DebugReply Run::DebugKill() {
    Impl &d = *impl_;
    const DebugReply reply = d.Allowed(DebugAction::Kill, "kill");
    if (!reply.Ok()) {
        return reply;
    }
    d.DropHeldPause();
    d.state.KillTimer = core::blitz::ToInt(core::blitz::Max(1.0f, static_cast<float>(d.state.KillTimer)));
    d.log.Write("GAME: debug kill (KillTimer = max(1, KillTimer), game.bb:1238)");
    return reply;
}

// --- the debug tools of step 5.4 (simulation thread)

int Run::DebugEventPreset() const {
    return impl_->eventPreset;
}

void Run::DebugSetEventPreset(int index) {
    Impl &d = *impl_;
    d.eventPreset = ((index % kEventPresetCount) + kEventPresetCount) % kEventPresetCount;
    d.log.Write("GAME: debug event preset: %s", EventPresetAt(d.eventPreset).name);
}

namespace {
// ForceSetPiece and JumpToEnding: preset `preset` in `state`, with the retry of another section when the place is
// wrong.
DebugReply ForcePreset(GameContext &g, int preset) {
    DebugRefusal why = DebugRefusal::Failed;
    if (game::DebugForceEvent(g, preset, &why) >= 0) {
        return DebugReply{};
    }
    return WithRetry(why, SetPieceRetrySection(preset, g.s.section), g.s.section);
}
} // namespace

DebugReply Run::DebugForceSetPiece() {
    Impl &d = *impl_;
    DebugReply reply = d.Allowed(DebugAction::ForceSetPiece, "force set piece");
    if (!reply.Ok()) {
        return reply;
    }
    GameContext g = d.Context();
    reply = ForcePreset(g, d.eventPreset);
    if (reply.Ok()) {
        d.DropHeldPause();
        d.advance = AdvanceState{};
        d.debugNoKill = false;
    }
    return reply;
}

DebugReply Run::DebugJumpToEnding(int which) {
    Impl &d = *impl_;
    const DebugReply reply = d.Allowed(DebugAction::JumpToEnding, "ending jump");
    if (!reply.Ok()) {
        return reply;
    }
    d.eventPreset = which == 2 ? 9 : 8; // ENDING, ENDING_2 of the presets
    return DebugForceSetPiece();
}

DebugReply Run::DebugAdvanceEvent() {
    Impl &d = *impl_;
    DebugReply reply = d.Allowed(DebugAction::Advance, "milestone");
    if (!reply.Ok()) {
        return reply;
    }
    GameContext g = d.Context();
    DebugRefusal why = DebugRefusal::Failed;
    if (game::DebugAdvanceEvent(g, d.advance, d.debugNoKill, &why) == 0) {
        reply.refusal = why;
        return reply;
    }
    d.DropHeldPause();
    return reply;
}

DebugReply Run::DebugPlayIntro() {
    Impl &d = *impl_;
    const DebugReply reply = d.Allowed(DebugAction::PlayIntro, "intro");
    if (!reply.Ok()) {
        return reply;
    }
    d.DropHeldPause();
    d.BeginIntro(true);
    return reply;
}

// Skip what blocks (debug menu). The intro ends at once (its last state), the white-out has one pass left,
// the credits end in two passes (FloorTimer 9259 -> QUIT = False at 9260).
DebugReply Run::DebugSkipSequence() {
    Impl &d = *impl_;
    DebugReply reply = d.Allowed(DebugAction::Skip, "skip");
    if (!reply.Ok()) {
        return reply;
    }
    if (d.introActive) {
        d.intro.pc = 99;
        d.log.Write("GAME: debug: the intro is skipped");
    } else if (d.seqActive && d.state.events.ending.whiteout) {
        d.state.events.ending.pass = 30;
        d.log.Write("GAME: debug: the white-out has one pass left");
    } else if (d.seqActive && d.state.events.ending_2.credits) {
        d.state.FloorTimer(d.state.events.ending_2.floor) = 9259;
        d.log.Write("GAME: debug: the credits end in two passes");
    } else {
        reply.refusal = DebugRefusal::NothingToSkip;
        d.log.Write("GAME: debug skip refused: no intro and no ending is running");
    }
    return reply;
}

Section Run::CurrentSection() const {
    return impl_->state.section;
}

std::int32_t Run::CurrentSeed() const {
    return impl_->seed;
}

int Run::PlayerFloor() const {
    return impl_->state.PlayerFloor;
}

const FloorStats &Run::Floors() const {
    return impl_->floors.Stats();
}

// --- the debug tools of step 5.3 (simulation thread): force one of the small floor events on the floor below the
// player. The same things CreateMap does for an event (game/events/event_debug.h): FloorActions / FloorTimer of the
// event's floor and the room of the floor above it; the player is put one flight above, as the original has him arrive.
// A new room means rebuilding the floors (the restart's FreeFloors / CreateMap path, without a new plan).
int Run::DebugEventIndex() const {
    return impl_->forcedEvent;
}

void Run::DebugSetEvent(int index) {
    Impl &d = *impl_;
    d.forcedEvent = ((index % kDebugEventCount) + kDebugEventCount) % kDebugEventCount;
    d.log.Write("GAME: debug event to force: %s (%d of %d)", DebugEventAt(d.forcedEvent).name, d.forcedEvent + 1,
                kDebugEventCount);
}

DebugReply Run::DebugForceEvent() {
    Impl &d = *impl_;
    DebugReply reply = d.Allowed(DebugAction::ForceEvent, "force event");
    if (!reply.Ok()) {
        return reply;
    }
    const DebugEvent &ev = DebugEventAt(d.forcedEvent);
    const ForcedEvent f = ForceEventOnPlan(d.state.plan, d.state.PlayerFloor, d.forcedEvent);
    if (!f.ok) {
        d.log.Write("GAME: debug force %s refused: %s (player floor %d)", ev.name, f.why, d.state.PlayerFloor);
        const DebugRefusal why =
            !f.wrongArea ? DebugRefusal::NoFloorBelow
                         : (RuleOf(ev.act).secondArea ? DebugRefusal::NeedsSecondArea : DebugRefusal::NeedsFirstArea);
        return WithRetry(why, SmallEventRetrySection(d.forcedEvent, d.state.section), d.state.section);
    }
    d.DropHeldPause();
    const std::uint64_t t0 = platform::MonotonicMicros();
    if (f.roomChanged) {
        d.FreeFloorsOnly();
        d.FreeDoorAndLabel();
        d.BuildFloors();
    }
    GameContext g = d.Context();
    TeleportToFloor(g, f.landingFloor);
    d.log.Write("GAME: debug force %s: %s(%d) FloorTimer(%d) = %d, room of floor %d %s -> %s%s, teleport to floor %d "
                "(%.1f ms)",
                ev.name, ActName(ev.act), ev.act, f.eventFloor, ev.timer, f.landingFloor, RoomName(f.oldRoom),
                RoomName(f.newRoom), f.roomChanged ? " (floors rebuilt)" : " (same room)", f.landingFloor,
                static_cast<double>(platform::MonotonicMicros() - t0) / 1000.0);
    return reply;
}

// --- M6 step 6.3 (D-153): noclip, a debug tool. NOT original logic: the original has no free flight in the solo game
// (`isFlying` of server.bb:29 only stops gravity; its keys are the multiplayer's). A free-flying camera in the real run.
namespace {
constexpr float kNoclipSlow = 0.05f; // units per tick: 3 per second (the walk is 0.02 per tick)
constexpr float kNoclipFast = 0.25f; // with L held: 15 per second
constexpr float kEyeAboveCollider = 0.58f; // game.bb:1859
} // namespace

// The collider goes where the view points: forward / back along the look direction (pitch included), left / right sideways,
// at the speed of the stick or the D-pad (they are on or off, D-105). The camera carries the view's pitch and yaw (the mouse
// look of the last tick), so it is moved along its own axes from the eye and the collider is put under it.
void Run::Impl::NoclipStep(const GameInput &in) {
    state.DropSpeed = 0.0f;
    const float forward = (in.forward ? 1.0f : 0.0f) - (in.back ? 1.0f : 0.0f);
    const float side = (in.right ? 1.0f : 0.0f) - (in.left ? 1.0f : 0.0f);
    if (forward == 0.0f && side == 0.0f) {
        return;
    }
    const float speed = in.sprint ? kNoclipFast : kNoclipSlow;
    scene->PositionEntity(state.camera, scene->EntityX(state.collider), scene->EntityY(state.collider) + kEyeAboveCollider,
                          scene->EntityZ(state.collider));
    scene->MoveEntity(state.camera, side * speed, 0.0f, forward * speed);
    scene->PositionEntity(state.collider, scene->EntityX(state.camera), scene->EntityY(state.camera) - kEyeAboveCollider,
                          scene->EntityZ(state.camera));
}

void Run::Impl::SetNoclip(bool on) {
    if (on == noclip || !ready || idle) {
        return;
    }
    if (on) {
        if (introActive || seqActive || state.DeathScreen || state.IsPaused) {
            log.Write("GAME: debug noclip refused: the run is in the intro, an ending, the death screen or the pause");
            return;
        }
        noclipHomeX = scene->EntityX(state.collider);
        noclipHomeY = scene->EntityY(state.collider);
        noclipHomeZ = scene->EntityZ(state.collider);
        noclipHomeYaw = scene->EntityYaw(state.collider);
        scene->EntityType(state.collider, 0); // nothing sweeps the collider any more, nothing is blocked by it
        noclip = true;
        log.Write("GAME: debug noclip on at %.2f %.2f %.2f (floor %d), home yaw %.1f", static_cast<double>(noclipHomeX),
                  static_cast<double>(noclipHomeY), static_cast<double>(noclipHomeZ), state.PlayerFloor,
                  static_cast<double>(noclipHomeYaw));
        return;
    }
    // Back where it began, at rest: the place was valid, wherever the flight went. The type goes through hit_map around the move
    // and back, as TeleportToFloor does (game.bb:5537-5562), so that nothing sweeps from the place of the flight.
    noclip = false;
    scene->EntityType(state.collider, hit_map);
    scene->PositionEntity(state.collider, noclipHomeX, noclipHomeY, noclipHomeZ);
    scene->RotateEntity(state.collider, 0.0f, noclipHomeYaw, 0.0f);
    scene->EntityType(state.collider, hit_player);
    scene->ResetEntity(state.collider);
    state.DropSpeed = 0.0f;
    state.PlayerFloor = PlayerFloorAtY(noclipHomeY);
    log.Write("GAME: debug noclip off: the player is back at %.2f %.2f %.2f (floor %d)", static_cast<double>(noclipHomeX),
              static_cast<double>(noclipHomeY), static_cast<double>(noclipHomeZ), state.PlayerFloor);
}

DebugReply Run::DebugSetNoclip(bool on) {
    Impl &d = *impl_;
    DebugReply reply;
    if (on && !d.noclip) {
        reply = d.Allowed(DebugAction::Noclip, "noclip");
        if (!reply.Ok()) {
            return reply;
        }
    }
    d.SetNoclip(on);
    if (d.noclip != on) {
        reply.refusal = d.ready && !d.idle ? DebugRefusal::Failed : DebugRefusal::NotReady;
    }
    return reply;
}

bool Run::DebugNoclip() const {
    return impl_->noclip;
}

void Run::FillDebugCounters(RunCounters &out) {
    Impl &d = *impl_;
    out = RunCounters{};
    if (d.world != nullptr) {
        const collision::Stats &c = d.world->PeekStats();
        out.picks = c.picks;
        out.visibilityTests = c.visibilityTests;
        out.pickMicros = c.pickMicros;
        out.collisionUpdates = c.updates;
        out.collisions = c.collisions;
    }
    if (d.audio.Active()) {
        const audio::EngineStats a = d.audio.Engine()->Stats();
        out.audioActive = true;
        out.plays = a.plays;
        out.refused = a.refused;
        out.noSlot = a.noSlot;
        out.activeVoices = a.activeVoices;
        out.voices = a.voices;
        out.liveChannels = a.liveChannels;
        out.queueHighWater = a.queue.highWater;
    }
}

void Run::FillHud(RunHud &out) const {
    const Impl &d = *impl_;
    const GameState &s = d.state;
    out.valid = d.ready;
    out.paused = s.IsPaused;
    out.pauseTitle = d.pauseTitleShown;
    // M6 step 6.5: the intro skip's prompt (plan 15.5): shown once a press counts, only while the intro proper runs
    out.introSkipPrompt = d.introActive && d.introSkip.PromptShown();
    out.introSkipPressesLeft = d.introSkip.PressesLeft();
    out.introSkipHold = d.introSkip.HoldTicks();
    out.pauseTimer = s.PauseTimer;
    out.sensTimer = s.SensTimer;
    out.sensitivity = s.Sensitivity;
    out.cantPause = d.cantPauseShown;
    out.cantPauseGrey = d.cantPauseGrey;
    out.killTimer = s.KillTimer;
    out.noclip = d.noclip;
    out.seed = d.seed;
    out.seedForced = d.seedForced;
    out.section = d.state.section;
    out.playerFloor = s.PlayerFloor;
    const bool inRange = s.PlayerFloor >= 0 && s.PlayerFloor <= kFloorAmount;
    out.floorAction = inRange ? s.plan.floorActions[s.PlayerFloor] : 0;
    out.floorTimer = inRange ? s.plan.floorTimer[s.PlayerFloor] : 0;
    out.introtimer = s.introtimer;
    if (d.scene != nullptr && s.collider != scene::kNoEntity) {
        out.colliderX = d.scene->EntityX(s.collider);
        out.colliderY = d.scene->EntityY(s.collider);
        out.colliderZ = d.scene->EntityZ(s.collider);
    }
    out.stamina = s.Stamina;
    out.staminaTimer = s.StaminaTimer;
    out.gameStarted = s.GameStarted;
    out.quitRequested = d.quitRequested;
    out.tick = d.ticks;
    out.floorsBuilt = d.floorsBuilt;
    out.glimpses = s.glimpses.Size();
    // step 5.2: the death screen and the enemies
    out.deathScreen = s.DeathScreen;
    out.deathGrey = s.PauseTimer;
    out.restarts = d.restarts;
    out.enemyCount = s.enemies.Size();
    out.enemyCapacity = HandlePool<Enemy, kMaxEnemies>::Capacity();
    out.enemyPreset = kEnemyPresets[d.enemyPreset].name;
    // step 5.4
    out.screen = d.screen;
    out.russian = d.russian;
    out.sequence = d.introActive ? 3 : (d.seqActive ? (s.events.ending.whiteout ? 1 : 2) : 0);
    out.sequencePasses = d.seqPasses;
    out.eventPreset = EventPresetAt(d.eventPreset).name;
    // step 5.3
    out.debugEvent = DebugEventAt(d.forcedEvent).name;
    out.enemyShown = 0;
    if (d.scene != nullptr && s.collider != scene::kNoEntity) {
        const float cx = out.colliderX, cy = out.colliderY, cz = out.colliderZ;
        int index = 0;
        for (int h = s.enemies.First(); h >= 0 && out.enemyShown < kHudEnemies; h = s.enemies.Next(h), ++index) {
            const Enemy &e = *s.enemies.Get(h);
            EnemyHud &line = out.enemies[out.enemyShown++];
            line.handle = h;
            line.x = d.scene->EntityX(e.collider);
            line.y = d.scene->EntityY(e.collider);
            line.z = d.scene->EntityZ(e.collider);
            line.distance = core::blitz::Distance2(line.x, line.y, line.z, cx, cy, cz);
            line.speed = e.speed;
            line.anim = d.scene->AnimTime(e.obj);
            line.dorotation = e.dorotation != 0;
            line.seen = e.playerlastseen != 0;
            line.current = h == s.CurrEnemy;
        }
    }
}

} // namespace game
