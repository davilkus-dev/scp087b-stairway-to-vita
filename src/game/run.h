#pragma once

// The solo game: a run from the start position to the end, as the original's main program runs it (game.bb:395-1865).
// M5 step 5.1. One Run owns the scene of the game (the camera, the player's collider, the 168 floors and their signs,
// the glimpses), the collision world, the audio hook-up and the Globals, builds a map from a seed (generation.h), and
// advances it one 60 Hz tick at a time in the ORIGINAL's order (Tick). The render thread never touches it: Tick
// publishes snapshots into the host's exchange at the place where the original calls RenderWorld (D-116).
//
// The host (debug/render_test.cpp today, the main menu of M6 later) decides when a run starts and which seed it uses,
// and feeds one GameInput per tick.

#include "engine/scene/snapshot_exchange.h"
#include "game/credits_music.h"
#include "game/debug_rules.h"
#include "game/floor_stack.h"
#include "game/game_input.h"
#include "game/game_log.h"
#include "game/run_hud.h"
#include "game/section.h"
#include "platform/log.h"

#include <cstdint>
#include <memory>

namespace audio {
class Engine;
}
namespace render {
class ResourceSet;
}

namespace game {

struct RunSetup {
    const render::ResourceSet *resources = nullptr;
    audio::Engine *audio = nullptr;              // null: SoLoud did not start, every sound command is a no-op
    scene::SnapshotExchange *exchange = nullptr; // where Tick publishes the frames
    platform::Log *log = nullptr;                // boot.log, main thread, for Init only
    GameLog::Sink sink = nullptr;                // simulation-thread lines (GameLog)
    void *sinkUser = nullptr;
    int updateWorldEveryNthTick = 1; // game.bb:986-995 as the D-108 profile: 1 (60 fps) or 2 (30 fps)
};

class Run {
  public:
    Run();
    ~Run();
    Run(const Run &) = delete;
    Run &operator=(const Run &) = delete;

    // Main thread, after the resources and the sounds are loaded and before the simulation thread calls Tick: builds
    // the camera, the fog, the ambient light, the player's collider, the vignette, the listener, the collision table
    // and the sounds (game.bb:395-678). False (logged) if something is missing. Does not start a run.
    bool Init(const RunSetup &setup);
    bool Ready() const;

    // game.bb:707-849 for one section: SeedRnd, the map (CreateMap, CreateGlimpses) and the start position. Replaces
    // the run in progress. `seed` is what `SeedRnd MilliSecs()` would have been (MilliSecs() below), or a forced value;
    // `forced` is only for the debug display. Main thread before the first Tick, simulation thread afterwards.
    void StartRun(Section section, std::int32_t seed, bool forced);
    static std::int32_t MilliSecs(); // game.bb:402: the system clock, milliseconds
    // D-197 (game/run_snapshot.h): continues the run of core::RunSave() at the place where it was saved: the same map,
    // the same random numbers. Replaces the run in progress, as StartRun; no intro. False if the payload does not hold
    // together (then no run is going and the saved run has been removed). The thread rules are StartRun's.
    bool ContinueSavedRun();

    // M5 step 5.4: the "SCP done" screen and the intro sequence of game.bb:742-801, which the original runs after the
    // map is made and before the first tick: call it right after StartRun (the host's start flow; M6's menu owns it
    // later). `playIntro` is the condition of line 761 (the player did not ask to skip it, and the start is the first
    // area's upper sector); the done screen is always shown, and waits for the enter button (D-105). While it runs,
    // Tick only advances it (the original's Delays pass on the clock of the ticks) and the run's first tick follows.
    // The prompts follow SetRussian; the pictures and the voices are those of the loaded language pack (M6 step 6.6, D-154).
    void BeginIntro(bool playIntro);
    bool IntroActive() const;
    void SetRussian(bool russian);
    bool Russian() const;

    // Simulation thread, once per 60 Hz tick: one pass of `While QUIT` (game.bb:852-1865), solo.
    void Tick(const GameInput &input);

    // The host switched the game away (the debug render test) or back: the voices pause and resume.
    void SetSuspended(bool suspended);
    // The pause screen's quit (game.bb:957-959, QUIT = False). The host decides what that means (M6: the main menu).
    bool QuitRequested() const;
    void ClearQuitRequest();

    // M6 step 6.1 (src/app/app_flow.h): the way out of a run, and what the run is doing, for the app flow. EndRun frees the
    // entities of the run and stops its channels (what a new run does first) and leaves the run idle: Tick does nothing until
    // the next StartRun. The simulation thread, between ticks. CurrentPhase reads the run's own flags in the order Tick tests
    // them and changes nothing; Idle is true before the first StartRun and after EndRun.
    enum class Phase : std::uint8_t { Idle, Intro, Playing, Paused, Dead, WhiteOut, Credits };
    void EndRun();
    bool Idle() const;
    Phase CurrentPhase() const;
    // C10 (D-178, game/credits_music.h): what the app's music should do during the ending-2 credits, for the latest tick.
    // {false, 0} before the music starts and outside the credits.
    credits_music::Cue CreditsMusicCue() const;

    // M6 step 6.5 (docs/DECISIONS.md D-152): what the app's pause menu and Settings ask of the run. The simulation
    // thread, between ticks.
    //   RequestResume   the pause menu's Resume: the `KeyHit(1)` that ends the pause loop (game.bb:952), read by its
    //   next pass RequestQuit     the pause menu's confirmed "Quit to main menu": the `KeyDown(57)` of game.bb:957-960,
    //   read by its
    //                   next pass (QUIT = False; QuitRequested then answers true, as it always did)
    //   OpenPauseIfAllowed  the app came back from a suspend: opens the pause screen if the rule of game.bb:963-984
    //   allows
    //                   pausing on this floor, without the "Can't pause" message (no key was pressed); false if it did
    //                   not
    //   SetPauseTitleShown  false while the app's Settings / Controls pages cover the pause screen: "PAUSED" is not
    //   drawn SetPlayerSettings   the options.ini values the loop reads: `brightness` (10..150, game.bb:46),
    //   `sensitivity`
    //                   (0.1..10, game.bb:948-949) and `invert mouse y` (game.bb:45). The values are read where the
    //                   original reads them, so a new Brightness shows where the game next sets the light
    //                   (docs/DECISIONS.md D-152)
    void RequestResume();
    void RequestQuit();
    bool OpenPauseIfAllowed();
    void SetPauseTitleShown(bool shown);
    void SetPlayerSettings(int brightness, float sensitivity, bool invertLookY);

    // The debug tools (simulation thread). Since M6 step 6.3 (D-153) the debug menu calls them (debug/render_test.cpp
    // implements debug::Tools over them); the Select chords of steps 5.1 to 5.4 are gone. Nothing here runs unless
    // debug mode is on. None refuses without an answer (D-186, game/debug_rules.h): the DebugReply says why, and in
    // which section a new run would carry the action out.
    DebugReply DebugJumpToFloor(int floor); // `floor` before the clamp to 0..200
    // Step 5.2: the spawner makes the enemy of the current preset in front of the player (or removes every enemy); the kill is
    // the fall death's `KillTimer = max(1, KillTimer)`.
    static int DebugEnemyPresetCount();
    static const char *DebugEnemyPresetNameAt(int index);
    int DebugEnemyPreset() const;
    void DebugSetEnemyPreset(int index);
    DebugReply DebugSpawnEnemy();
    DebugReply DebugKill();
    // Step 5.4 (docs/ARCHITECTURE.md "Sequences"): the preset of the set pieces; force it on the floor below the player with its
    // room and teleport there, jump straight to either ending, go on to the next milestone of the running event, play the
    // "SCP done" screen and the intro, and skip the loop or intro that is running.
    int DebugEventPreset() const;
    void DebugSetEventPreset(int index);
    DebugReply DebugForceSetPiece();
    DebugReply DebugJumpToEnding(int which); // 1: the first area's (floor 127), 2: the second area's (floor 163)
    DebugReply DebugAdvanceEvent();
    DebugReply DebugPlayIntro();
    DebugReply DebugSkipSequence();
    // Step 5.3: one of the 38 small floor events (game/events/event_debug.h): choose it, then force it on the floor below the
    // player and go there.
    int DebugEventIndex() const;
    void DebugSetEvent(int index);
    DebugReply DebugForceEvent();
    // M6 step 6.3 (D-153): noclip. A free-flying camera in the real run: the player's collider follows the stick, the D-pad and the
    // look direction with no collision and no gravity, and the player cannot die. Leaving puts the collider back where it was when
    // noclip began (a place that was valid), at rest.
    DebugReply DebugSetNoclip(bool on);
    bool DebugNoclip() const;
    // A16 (D-186): the debug menu over the pause screen. Hold leaves the run's pause without a tick (the voices are not
    // touched: the caller has suspended the run) and says whether there was one; Return opens the same pause again,
    // unless a tool above has moved the player or changed the world meanwhile (then the pause has ended as a resume
    // ends it).
    bool DebugHoldPause();
    bool DebugReturnPause();
    // Totals since the run began, for the debug overlay's counters (the host turns them into per-second values).
    void FillDebugCounters(RunCounters &out);
    Section CurrentSection() const;
    std::int32_t CurrentSeed() const;
    int PlayerFloor() const;
    // The floor stack's counters of the last frame published (the render thread's statistics line shows them).
    const FloorStats &Floors() const;

    // Simulation thread, after Tick: the state the render thread draws.
    void FillHud(RunHud &out) const;

    void SetUpdateWorldEveryNthTick(int n);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace game
