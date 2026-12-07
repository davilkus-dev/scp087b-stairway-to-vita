#pragma once

// BENCH(D-155): TEMPORARY. The automatic clock / MSAA benchmark of M7 steps 7.1 and 7.2, started from the debug menu ("Benchmark"). The owner wants REAL
// compute numbers to choose the clocks and the MSAA mode. The whole benchmark is one commit (new files under src/debug/bench/, src/platform/bench_power.*,
// src/app/screens/debug_bench_screen.cpp, tools/bench_report.py, tests/test_bench.py, and the hooks marked `BENCH(D-155)`); reverting that commit removes it.
//
// What a run is. The benchmark drives the REAL game, not a test scene: a new run of a fixed section and seed (the upper sector, seed 87087), the player
// invulnerable and walking a scripted circle (the pad is not read, so every run sees the same frames), the setup script (a warm-up that is not measured:
// the heaviest set pieces, the costliest small events on successive floors under the camera, enemies spawned up to the engine's pool, so glimpses, blur, fog,
// signs and sounds are all going), then the measured part. During the measured part the frame rate is UNLOCKED (vsync interval 0 through the scene renderer): the
// numbers are compute times, not 60 Hz-capped. The 60 Hz simulation tick is the game's own (D-010) and is timed separately.
//
// What a sweep is. The clocks (ARM, BUS, GPU, GPU XBAR) take every step the system accepts (found by setting each candidate and reading it back), the MSAA modes
// 4x, 2x and none are three passes, and the runs are the cross product (bench.ini cuts it). One CSV line per run goes to ux0:data/DAVG00087/bench.csv, flushed at
// once; bench.log holds the story. Abort: hold L + R + Select + Cross for half a second; what has been written stays. The saved Mode profile is put back at the end.
//
// Threads (D-116). The simulation thread (core 1) runs the state machine from the run's tick (BeforeTick / AfterTick, called by debug/render_test.cpp's TickRun)
// and owns the clocks, the files and the run. The render thread (core 0) calls OnFrame once per frame while a run is measured and Draw for the progress
// text; it never waits for the simulation thread. They meet through atomics (the state, the render request, the progress text under a sequence number).

#include "debug/bench/bench_config.h"
#include "debug/bench/bench_stats.h"
#include "debug/test_input.h"
#include "engine/render/font.h"
#include "engine/render/scene_renderer.h"
#include "game/game_input.h"
#include "game/run.h"
#include "platform/bench_power.h"
#include "platform/clock_profile.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

namespace platform {
class Log;
}

namespace debug {
namespace bench {

// What the benchmark needs from the host (debug/render_test.cpp implements it).
class Host {
  public:
    virtual ~Host() = default;
    virtual game::Run *BenchRun() = 0; // the game's run (null: none)
    virtual void BenchStartRun() = 0;  // simulation thread: a new run of the fixed section and seed, no intro
    // Any thread: the scene renderer is to change to this MSAA mode (1, 2, 4) and vsync interval (0 = unlocked). BenchRenderIs: it has, and no
    // reconfiguration is under way.
    virtual void BenchRequestRender(int msaa, int vsyncInterval) = 0;
    virtual bool BenchRenderIs(int msaa, int vsyncInterval) = 0;
    virtual bool BenchRenderBusy() = 0; // a request is waiting or a reconfiguration is under way (do not ask again)
    virtual void BenchLog(const char *line) = 0;             // one line into boot.log
    virtual platform::ClockProfile BenchSavedProfile() = 0;  // the Mode setting
    virtual bool BenchAudioStats(unsigned &activeVoices, unsigned &lateGaps, unsigned &maxGapUs) = 0; // false: no audio
};

constexpr int kProgressLines = 8;
constexpr int kProgressLineBytes = 112;

class Benchmark {
  public:
    static Benchmark &Instance();
    void SetHost(Host *host); // the host registers itself once, when the game part is built

    enum class State : std::uint8_t {
        Idle, Prepared, SetupRender, SetupRun, Warmup, Measure, Finishing, Cooldown, Restoring, Done
    };

    // --- the menu (simulation thread)
    // Reads bench.ini, finds the clock steps the system accepts (the first time: every candidate is set and read back, about 4 s), builds the matrix and the plan
    // text of the confirmation page. Puts the saved profile's clocks back. False if a clock has no step or the matrix is empty.
    bool Prepare();
    int PlanLineCount() const;
    const char *PlanLine(int i) const;
    bool CanStart() const;     // prepared, and a run is going
    void Start();              // the first run begins at the next tick
    bool Active() const;       // a benchmark is under way (Prepared and Done are not "active")
    // Ends a benchmark that is under way at once (the saved profile's clocks and render mode go back): debug mode turned off, the run left.
    void Abort(const char *why);

    // --- the host's hooks
    // Simulation thread, once per tick of the run, before Run::Tick. `gin` is replaced by the script while a benchmark is active; returns true if it was.
    bool BeforeTick(const TestInput &in, game::GameInput &gin);
    // Simulation thread, after Run::Tick: its duration.
    void AfterTick(std::uint32_t tickUs);
    // Render thread, once per drawn frame (not for the black frames of a reconfigure).
    void OnFrame(std::uint64_t frameUs, const render::FrameStats &stats);
    // Render thread, in the 2D layer: the progress text. Draws nothing unless a benchmark is active or has just finished.
    void Draw(const render::Font &font);

  private:
    Benchmark();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace bench
} // namespace debug
