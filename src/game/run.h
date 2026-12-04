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

    // Simulation thread, once per 60 Hz tick: one pass of `While QUIT` (game.bb:852-1865), solo.
    void Tick(const GameInput &input);

    // The host switched the game away (the debug render test) or back: the voices pause and resume.
    void SetSuspended(bool suspended);
    // The pause screen's quit (game.bb:933-934, QUIT = False). The host decides what that means (M6: the main menu).
    bool QuitRequested() const;
    void ClearQuitRequest();

    // The debug tools of step 5.1 (simulation thread).
    void DebugJumpToFloor(int floor);
    // Step 5.2: Select + L / R / Start of the host. The spawner makes the enemy of the current preset in front of the
    // player (or removes every enemy); the kill is the fall death's `KillTimer = max(1, KillTimer)`.
    void DebugNextEnemyPreset();
    void DebugSpawnEnemy();
    void DebugKill();
    const char *DebugEnemyPresetName() const;
    // Step 5.3: Select + R + Left / Right choose one of the 38 small floor events, Select + R + Up forces it on the
    // floor below the player and goes there (game/events/event_debug.h).
    void DebugNextEvent(int step);
    void DebugForceEvent();
    const char *DebugEventName() const;
    void DebugSetHudShown(bool shown);
    bool DebugHudShown() const;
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
