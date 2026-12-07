#include "debug/bench/benchmark.h"

#include "debug/debug_combo.h"
#include "engine/render/gpu_memory.h"
#include "engine/render/painter.h"
#include "engine/render/render_profile.h"
#include "engine/scene/snapshot_exchange.h"
#include "game/debug_events.h"
#include "game/events/event_debug.h"
#include "platform/log.h"
#include "platform/runtime.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

// BENCH(D-155): TEMPORARY (see benchmark.h).

namespace debug {
namespace bench {
namespace {

constexpr const char *kIniPath = "ux0:data/DAVG00087/bench.ini";
constexpr float kLookStick = 0.5f; // the circle: the right stick's x with the walking speed; an estimate of a turn in about 7 s, not measured
constexpr double kHeadroomMs = 1000.0 / 60.0 * 0.8; // p99 under 80 % of a 60 fps frame = the plan's 20 % margin
constexpr int kAbortHoldTicks = 30;
constexpr int kRenderWaitTicks = 60 * 20; // a reconfigure takes about ten frames; 20 s is a failure
constexpr std::uint64_t kFinishWaitUs = 3000000;
// The run's tick stopped for longer than this: the system suspended the app (or the debug menu held the run). The clocks and the render target are the
// system's again after a resume (main.cpp applies the saved profile) and the measured frames include the gap: the run is marked and done again.
constexpr std::uint64_t kInterruptGapUs = 1000000;
constexpr int kMaxRepeats = 3;

const int kCandidates[] = {444, 333, 222, 166, 111, 83, 55, 41};

// The scenario (what is "the heaviest"): the player is invulnerable and WALKS (real collisions, gravity and head bob: the game's own movement) in a circle;
// in the order the warm-up runs it, as ticks since the run began. A forced event teleports the player to its floor, a
// set piece cancels the other set pieces, so the set piece goes first (it keeps running on its floor) and the small events follow on successive floors under
// the camera, which ends where the last of them is. The enemies are spawned up to the pool (16, shared with what the events make) 2.5 units ahead of the circling
// player: mental.b3d instances with GPU skinning (the skinned shader), 173, eyekiller, clothwander and unknown; the SPIDER event adds the spider.
enum class Kind : std::uint8_t { Invulnerable, Jump, EnemyPreset, Spawn, EventPick, EventForce, PiecePick, PieceForce };
struct Action {
    int tick;
    Kind kind;
    int arg;
};

const char *const kEventNames[] = {"BLUR",  "SPIDER",  "MENTAL_TRAP", "UNKNOWN",  "173",       "CHARGE173",
                                   "MAZE",  "BROKENROOM", "LIGHTS",   "ATTENTION", "SUDDEN_ATTACK", "BEHIND"};
const int kEnemyPresets[] = {1, 0, 2, 1, 0, 2, 6, 7, 8, 3, 5, 4, 1, 0};

int FindEvent(const char *name) {
    for (int i = 0; i < game::kDebugEventCount; ++i) {
        if (std::strcmp(game::DebugEventAt(i).name, name) == 0) {
            return i;
        }
    }
    return 0;
}

int FindPiece(const char *name) {
    for (int i = 0; i < game::kEventPresetCount; ++i) {
        if (std::strcmp(game::EventPresetAt(i).name, name) == 0) {
            return i;
        }
    }
    return 0;
}

std::vector<Action> BuildScript() {
    std::vector<Action> a;
    a.push_back({1, Kind::Invulnerable, 1});
    a.push_back({6, Kind::Jump, 56});
    a.push_back({10, Kind::PiecePick, FindPiece("BIGSTAIRSROOM")});
    a.push_back({12, Kind::PieceForce, 0});
    a.push_back({60, Kind::Jump, 30});
    int t = 70;
    for (const char *name : kEventNames) {
        a.push_back({t, Kind::EventPick, FindEvent(name)});
        a.push_back({t + 1, Kind::EventForce, 0});
        t += 24;
    }
    int spawnTick = 100;
    for (int preset : kEnemyPresets) {
        a.push_back({spawnTick, Kind::EnemyPreset, preset});
        a.push_back({spawnTick + 1, Kind::Spawn, 0});
        spawnTick += 22;
    }
    std::sort(a.begin(), a.end(), [](const Action &x, const Action &y) { return x.tick < y.tick; });
    return a;
}

struct Progress {
    int lines = 0;
    char text[kProgressLines][kProgressLineBytes] = {};
};

const char *BoundText(double share) {
    return share > 0.35 ? "gpu" : (share < 0.10 ? "cpu" : "mixed");
}

} // namespace

struct Benchmark::Impl {
    Host *host = nullptr;
    std::atomic<State> state{State::Idle};
    std::unique_ptr<platform::Log> log, csv;

    Config config;
    platform::bench::Steps steps;
    bool stepsFound = false;
    Matrix matrix;
    std::string notes;

    // the sweep (simulation thread)
    std::uint64_t runIndex = 0, runCount = 0;
    RunSpec spec;
    platform::bench::SetResult applied;
    int currentMsaa = 0, currentVsync = -1;
    int renderWaitTicks = 0;
    std::uint64_t sweepStartUs = 0, runStartUs = 0;
    int okRuns = 0, failedRuns = 0;
    double lastRunSeconds = 0;
    std::string lastResult;
    std::vector<Action> script;
    std::size_t nextAction = 0;
    int scriptTick = 0, measureTick = 0, cooldownTicks = 0, abortHeld = 0, batteryCheckTicks = 0, renderRetryTicks = 0, repeats = 0;
    std::uint64_t lastSeenUs = 0; // the end of the previous tick (simulation thread)
    std::string abortWhy;
    bool aborted = false;
    platform::ClockProfile savedProfile = platform::ClockProfile::Performance;
    platform::bench::ClockSet savedClocks;
    unsigned audioLateBase = 0;
    int progressDivider = 0;
    std::uint64_t doneAtUs = 0, finishWaitStartUs = 0;
    // best per pass, for the summary block
    struct Best {
        bool any = false;
        double fps = 0, headroomSum = 1e9;
        RunSpec fpsSpec, headroomSpec;
        double headroomP99 = 0;
        int ok = 0, fail = 0;
    } best[kMaxMsaaPasses];

    // the measured part (render thread writes while renderPhase == 1; the simulation thread reads after it is 3)
    std::atomic<int> renderPhase{0}; // 0 idle, 1 measuring, 2 finish requested, 3 finished
    FrameRecorder frames;
    TickRecorder ticks;
    std::uint64_t lastMemUs = 0;
    std::uint32_t minCdramKb = 0xFFFFFFFFu, minUserKb = 0xFFFFFFFFu, minPhycontKb = 0xFFFFFFFFu, minVglVramKb = 0xFFFFFFFFu;
    FrameSummary frameSummary;
    TickSummary tickSummary;
    std::uint64_t measureStartUs = 0;
    unsigned audioVoices = 0, audioLateGaps = 0, audioMaxGapUs = 0;

    scene::TripleBuffer<Progress> progress;
    std::atomic<std::uint64_t> showUntilUs{0};
    std::atomic<std::uint64_t> framesSeen{0}; // render thread: the frames of the measured part so far (the progress text reads it)
    char plan[10][kProgressLineBytes] = {};
    int planCount = 0;
    Progress shown; // render thread's copy

    void Say(const char *line) {
        if (log != nullptr) {
            log->Write("%s\n", line);
            log->Flush();
        }
        if (host != nullptr) {
            host->BenchLog(line);
        }
    }
    void SayF(const char *format, ...) __attribute__((format(printf, 2, 3)));

    // --- steps
    void StepAbortCheck(const TestInput &in);
    bool RunStillThere();
    void BeginRun();
    void StepSetupRender();
    void StepSetupRun();
    void StepScript(game::GameInput &gin);
    void BeginMeasure();
    void StepMeasure(game::GameInput &gin);
    void StepFinishing();
    void StepCooldown();
    void BeginRestore(const char *why);
    void StepRestoring();
    void WriteRow(const char *status);
    void NextRun();
    void Interrupted(std::uint64_t gapUs);
    void PublishProgress(const char *phaseText, bool force);
    void WriteSummary();
    void ExecAction(const Action &a);
};

void Benchmark::Impl::SayF(const char *format, ...) {
    char line[256];
    std::va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Say(line);
}

Benchmark &Benchmark::Instance() {
    static Benchmark instance;
    return instance;
}

Benchmark::Benchmark() : impl_(new Impl) {}

bool Benchmark::Active() const {
    const State s = impl_->state.load(std::memory_order_acquire);
    return s != State::Idle && s != State::Prepared && s != State::Done;
}

// ---------------------------------------------------------------------------------------------------------------- the menu

void Benchmark::SetHost(Host *host) {
    impl_->host = host;
}

bool Benchmark::Prepare() {
    Impl &d = *impl_;
    if (Active()) {
        return true;
    }
    if (d.host == nullptr) {
        return false;
    }
    Host &host = *d.host;
    d.log = std::make_unique<platform::Log>("bench.log");
    d.log->Write("BENCHMARK (D-155, temporary) prepare\n");
    // bench.ini
    d.config = Config{};
    d.notes.clear();
    bool iniFound = false;
    {
        std::FILE *f = std::fopen(kIniPath, "rb");
        if (f != nullptr) {
            iniFound = true;
            char text[4096] = {};
            const std::size_t n = std::fread(text, 1, sizeof text - 1, f);
            std::fclose(f);
            text[n] = '\0';
            ParseConfig(text, d.config, d.notes);
            d.log->Write("bench.ini read (%u bytes)\n", static_cast<unsigned>(n));
        } else {
            // none yet: the short default is used and written, so that the owner can edit it over USB (the data folder, rule 10)
            if (std::FILE *out = std::fopen(kIniPath, "wb")) {
                std::fputs(DefaultIniText(), out);
                std::fclose(out);
                d.log->Write("no bench.ini: the short default is used and was written to %s\n", kIniPath);
            } else {
                d.log->Write("no bench.ini and it could not be written: the short default is used\n");
            }
        }
    }
    d.savedProfile = host.BenchSavedProfile();
    if (!d.stepsFound) {
        d.savedClocks = platform::bench::ReadClocks();
        platform::bench::DiscoverSteps(kCandidates, static_cast<int>(sizeof kCandidates / sizeof kCandidates[0]), d.steps, *d.log);
        platform::ApplyClockProfileWithRetry(d.savedProfile, "bench prepare restore", *d.log);
        d.stepsFound = true;
        for (int c = 0; c < kClockCount; ++c) {
            if (d.steps.count[c] == 0) {
                d.log->Write("FAIL no verified step for %s: the benchmark cannot run\n", platform::bench::ClockName(c));
                d.log->Flush();
                d.stepsFound = false;
                return false;
            }
        }
    }
    d.matrix = BuildMatrix(d.config, d.steps, d.notes);
    d.runCount = d.matrix.RunCount();
    if (!d.notes.empty()) {
        d.log->Write("notes:\n%s", d.notes.c_str());
    }
    // the plan text of the confirmation page
    d.planCount = 0;
    auto line = [&d](const char *format, auto... args) {
        if (d.planCount < 10) {
            std::snprintf(d.plan[d.planCount++], kProgressLineBytes, format, args...);
        }
    };
    line("%llu runs = %d MSAA passes (%s) x %llu clock combinations", static_cast<unsigned long long>(d.runCount), d.matrix.msaaCount,
         d.matrix.msaaCount == 3 ? "4x, 2x, none" : "see bench.ini", static_cast<unsigned long long>(d.matrix.CombosPerPass()));
    for (int c = 0; c < kClockCount; ++c) {
        char list[80] = {};
        for (int i = 0; i < d.matrix.count[c]; ++i) {
            std::snprintf(list + std::strlen(list), sizeof list - std::strlen(list), "%s%d", i > 0 ? " " : "", d.matrix.mhz[c][i]);
        }
        line("%s MHz: %s", platform::bench::ClockName(c), list);
    }
    line("per run: %d s warm-up + %d s measured + about %d s", d.matrix.warmupSeconds, d.matrix.runSeconds,
         d.matrix.cooldownSeconds + static_cast<int>(kRunOverheadSeconds));
    line("estimated total: %s", DurationText(EstimatedSeconds(d.matrix)).c_str());
    line("%s", d.notes.empty() ? (iniFound ? "bench.ini: read" : "no bench.ini: the short default, written for you to edit")
                                : "bench.ini: some lines were not used (see bench.log)");
    line("every step in every combination: full = 1 in bench.ini");
    d.log->Write("PLAN:\n");
    for (int i = 0; i < d.planCount; ++i) {
        d.log->Write("  %s\n", d.plan[i]);
    }
    d.log->Flush();
    d.state.store(State::Prepared, std::memory_order_release);
    return d.runCount > 0;
}

int Benchmark::PlanLineCount() const {
    return impl_->planCount;
}

const char *Benchmark::PlanLine(int i) const {
    return impl_->plan[i];
}

bool Benchmark::CanStart() const {
    const Impl &d = *impl_;
    if (d.state.load(std::memory_order_acquire) != State::Prepared || d.host == nullptr || d.runCount == 0) {
        return false;
    }
    game::Run *run = d.host->BenchRun();
    return run != nullptr && run->Ready() && !run->Idle() && run->CurrentPhase() == game::Run::Phase::Playing;
}

void Benchmark::Abort(const char *why) {
    Impl &d = *impl_;
    if (!Active()) {
        return;
    }
    d.aborted = true;
    d.abortWhy = why;
    d.BeginRestore(why);
    d.renderWaitTicks = kRenderWaitTicks; // at once: nothing waits for the render thread
    d.StepRestoring();
}

void Benchmark::Start() {
    Impl &d = *impl_;
    if (!CanStart()) {
        return;
    }
    d.runIndex = 0;
    d.okRuns = d.failedRuns = 0;
    d.aborted = false;
    d.abortWhy.clear();
    d.lastResult.clear();
    for (auto &b : d.best) {
        b = Impl::Best{};
    }
    d.savedProfile = d.host->BenchSavedProfile();
    d.savedClocks = platform::bench::ReadClocks();
    d.sweepStartUs = platform::MonotonicMicros();
    d.currentMsaa = 0;
    d.currentVsync = -1;
    d.lastSeenUs = 0;
    d.repeats = 0;
    d.csv = std::make_unique<platform::Log>("bench.csv");
    d.csv->Write("run,total,msaa,vsync,req_arm,req_bus,req_gpu,req_xbar,rb_arm,rb_bus,rb_gpu,rb_xbar,status,frames,seconds,fps_avg,ms_avg,ms_min,"
                 "ms_max,ms_p50,ms_p95,ms_p99,swap_ms_avg,swap_share,bound,draws_avg,tris_avg,skinned_avg,ticks,tick_rate,tick_us_avg,tick_us_max,"
                 "ticks_over_16ms,audio_voices,audio_late_gaps,audio_max_gap_us,cdram_free_kb_min,user_free_kb_min,phycont_free_kb_min,"
                 "vgl_vram_free_kb_min,batt_pct,batt_temp_raw,batt_mv,charging,floor\n");
    d.csv->Flush();
    d.log->Write("START %llu runs (%d MSAA passes x %llu clock combinations), run %d s + warm-up %d s, estimated %s; saved profile %s clocks %d/%d/%d/%d\n",
                 static_cast<unsigned long long>(d.runCount), d.matrix.msaaCount, static_cast<unsigned long long>(d.matrix.CombosPerPass()),
                 d.matrix.runSeconds, d.matrix.warmupSeconds, DurationText(EstimatedSeconds(d.matrix)).c_str(),
                 platform::ClockProfileName(d.savedProfile), d.savedClocks.mhz[0], d.savedClocks.mhz[1], d.savedClocks.mhz[2], d.savedClocks.mhz[3]);
    d.log->Flush();
    d.Say("BENCH: started");
    d.script = BuildScript();
    RunAt(d.matrix, 0, d.spec);
    d.renderWaitTicks = 0;
    d.state.store(State::SetupRender, std::memory_order_release);
    d.PublishProgress("starting", true);
}

// ---------------------------------------------------------------------------------------------------------------- the tick

bool Benchmark::BeforeTick(const TestInput &in, game::GameInput &gin) {
    Impl &d = *impl_;
    State s = d.state.load(std::memory_order_acquire);
    if (s == State::Idle || s == State::Prepared || s == State::Done) {
        return false;
    }
    gin = game::GameInput{}; // the pad is not read: the script is
    if (s != State::Restoring && s != State::SetupRender && d.lastSeenUs != 0) {
        const std::uint64_t gap = platform::MonotonicMicros() - d.lastSeenUs;
        if (gap > kInterruptGapUs) {
            d.Interrupted(gap);
            s = d.state.load(std::memory_order_acquire);
        }
    }
    if (s != State::Restoring) {
        d.StepAbortCheck(in);
        if (!d.RunStillThere()) {
            d.aborted = true;
            d.abortWhy = "the run ended or was paused";
            d.BeginRestore("the run ended or was paused");
        }
        s = d.state.load(std::memory_order_acquire);
    }
    switch (s) {
    case State::SetupRender:
        d.StepSetupRender();
        break;
    case State::SetupRun:
        d.StepSetupRun();
        break;
    case State::Warmup:
        d.StepScript(gin);
        break;
    case State::Measure:
        d.StepMeasure(gin);
        break;
    case State::Finishing:
        d.StepFinishing();
        break;
    case State::Cooldown:
        d.StepCooldown();
        break;
    case State::Restoring:
        d.StepRestoring();
        break;
    default:
        break;
    }
    return d.state.load(std::memory_order_acquire) != State::Done;
}

void Benchmark::AfterTick(std::uint32_t tickUs) {
    Impl &d = *impl_;
    d.lastSeenUs = platform::MonotonicMicros();
    if (d.state.load(std::memory_order_acquire) == State::Measure) {
        d.ticks.Add(tickUs);
    }
}

bool Benchmark::Impl::RunStillThere() {
    game::Run *run = host->BenchRun();
    if (run == nullptr || run->Idle()) {
        return false;
    }
    const game::Run::Phase phase = run->CurrentPhase();
    return phase == game::Run::Phase::Playing;
}

void Benchmark::Impl::StepAbortCheck(const TestInput &in) {
    const bool combo = in.lHeld && in.rHeld && (in.held & kButtonSelect) != 0 && (in.held & kButtonCross) != 0;
    abortHeld = combo ? abortHeld + 1 : 0;
    if (abortHeld >= kAbortHoldTicks) {
        aborted = true;
        abortWhy = "aborted with the button combination";
        BeginRestore("aborted with L + R + Select + Cross");
        return;
    }
    // a flat battery is no place to stop: the system would switch off in the middle of a write
    if (++batteryCheckTicks >= 600) {
        batteryCheckTicks = 0;
        const platform::bench::PowerReading p = platform::bench::ReadPower();
        if (p.batteryPercent >= 0 && p.batteryPercent < 6 && p.charging != 1 && p.online != 1) {
            aborted = true;
            abortWhy = "battery under 6 % and not charging";
            BeginRestore("battery under 6 % and not charging");
        }
    }
}

void Benchmark::Impl::StepSetupRender() {
    // the MSAA mode of this run's pass and the unlocked frame rate
    if (currentMsaa == spec.msaa && currentVsync == 0 && host->BenchRenderIs(spec.msaa, 0)) {
        state.store(State::SetupRun, std::memory_order_release);
        return;
    }
    if ((currentMsaa != spec.msaa || currentVsync != 0) && !host->BenchRenderBusy()) { // not while another reconfigure (a resume's) is under way
        host->BenchRequestRender(spec.msaa, 0);
        currentMsaa = spec.msaa;
        currentVsync = 0;
        renderWaitTicks = 0;
        SayF("BENCH: render target %dx MSAA, vsync interval 0 (unlocked) requested", spec.msaa);
    }
    if (host->BenchRenderIs(spec.msaa, 0)) {
        state.store(State::SetupRun, std::memory_order_release);
        return;
    }
    // a resume applies the saved profile's render target behind our back: when it has settled on the wrong one, ask again
    if ((++renderRetryTicks % 90) == 0 && !host->BenchRenderBusy()) {
        host->BenchRequestRender(spec.msaa, 0);
        SayF("BENCH: the render target was not the asked one: asked again");
    }
    if (++renderWaitTicks > kRenderWaitTicks) {
        aborted = true;
        abortWhy = "the renderer did not reconfigure";
        BeginRestore("the renderer did not reconfigure");
    }
    PublishProgress("switching the render target", false);
}

void Benchmark::Impl::StepSetupRun() {
    if (spec.msaa != currentMsaa) {
        state.store(State::SetupRender, std::memory_order_release);
        return;
    }
    runStartUs = platform::MonotonicMicros();
    platform::bench::ClockSet request;
    for (int c = 0; c < kClockCount; ++c) {
        request.mhz[c] = spec.clocks[c];
    }
    applied = platform::bench::SetClocks(request, 3);
    if (!applied.verified) {
        SayF("BENCH: run %llu: the system did not accept clocks %d/%d/%d/%d (readback %d/%d/%d/%d)", static_cast<unsigned long long>(runIndex + 1),
             spec.clocks[0], spec.clocks[1], spec.clocks[2], spec.clocks[3], applied.readback.mhz[0], applied.readback.mhz[1], applied.readback.mhz[2],
             applied.readback.mhz[3]);
        frames.Reset();
        frameSummary = FrameSummary{};
        tickSummary = TickSummary{};
        minCdramKb = minUserKb = minPhycontKb = minVglVramKb = 0xFFFFFFFFu;
        audioVoices = audioLateGaps = audioMaxGapUs = 0;
        WriteRow("clock_fail");
        ++failedRuns;
        ++best[std::min(static_cast<int>(runIndex / std::max<std::uint64_t>(1, matrix.CombosPerPass())), kMaxMsaaPasses - 1)].fail;
        NextRun();
        return;
    }
    host->BenchStartRun();
    scriptTick = 0;
    nextAction = 0;
    state.store(State::Warmup, std::memory_order_release);
    PublishProgress("warm-up", true);
}

void Benchmark::Impl::ExecAction(const Action &a) {
    game::Run *run = host->BenchRun();
    if (run == nullptr) {
        return;
    }
    switch (a.kind) {
    case Kind::Invulnerable:
        run->BenchSetInvulnerable(a.arg != 0);
        break;
    case Kind::Jump:
        run->DebugJumpToFloor(a.arg);
        break;
    case Kind::EnemyPreset:
        run->DebugSetEnemyPreset(a.arg);
        break;
    case Kind::Spawn:
        run->DebugSpawnEnemy();
        break;
    case Kind::EventPick:
        run->DebugSetEvent(a.arg);
        break;
    case Kind::EventForce:
        run->DebugForceEvent();
        break;
    case Kind::PiecePick:
        run->DebugSetEventPreset(a.arg);
        break;
    case Kind::PieceForce:
        run->DebugForceSetPiece();
        break;
    }
}

// The scripted camera and the setup actions of the warm-up. The pad is replaced: forward and the right stick, so that the player walks a circle.
void Benchmark::Impl::StepScript(game::GameInput &gin) {
    ++scriptTick;
    while (nextAction < script.size() && script[nextAction].tick <= scriptTick) {
        ExecAction(script[nextAction++]);
    }
    gin.forward = true;
    gin.stickDirs = game::kDirForward;
    gin.lookX = kLookStick;
    if (state.load(std::memory_order_acquire) == State::Warmup) {
        const int warmupTicks = matrix.warmupSeconds * 60;
        if (scriptTick >= warmupTicks) {
            BeginMeasure();
        } else if ((scriptTick % 30) == 0) {
            PublishProgress("warm-up", false);
        }
    }
}

void Benchmark::Impl::BeginMeasure() {
    frames.Reset();
    framesSeen.store(0, std::memory_order_relaxed);
    lastMemUs = 0;
    minCdramKb = minUserKb = minPhycontKb = minVglVramKb = 0xFFFFFFFFu;
    measureStartUs = platform::MonotonicMicros();
    ticks.Reset(measureStartUs);
    measureTick = 0;
    unsigned voices = 0, late = 0, gap = 0;
    audioLateBase = host->BenchAudioStats(voices, late, gap) ? late : 0;
    renderPhase.store(1, std::memory_order_release);
    state.store(State::Measure, std::memory_order_release);
    PublishProgress("measuring", true);
}

void Benchmark::Impl::StepMeasure(game::GameInput &gin) {
    StepScript(gin); // the circle goes on; the actions of the script that are left still run
    ++measureTick;
    if ((measureTick % 20) == 0) {
        PublishProgress("measuring", false);
    }
    if (measureTick >= matrix.runSeconds * 60) {
        tickSummary = ticks.Summary(platform::MonotonicMicros());
        renderPhase.store(2, std::memory_order_release);
        state.store(State::Finishing, std::memory_order_release);
        finishWaitStartUs = platform::MonotonicMicros();
    }
}

void Benchmark::Impl::StepFinishing() {
    const bool finished = renderPhase.load(std::memory_order_acquire) == 3;
    if (!finished && platform::MonotonicMicros() - finishWaitStartUs < kFinishWaitUs) {
        return;
    }
    renderPhase.store(0, std::memory_order_release);
    frameSummary = frames.Summary();
    unsigned voices = 0, late = 0, gap = 0;
    if (host->BenchAudioStats(voices, late, gap)) {
        audioVoices = voices;
        audioLateGaps = late >= audioLateBase ? late - audioLateBase : 0;
        audioMaxGapUs = gap;
    } else {
        audioVoices = audioLateGaps = audioMaxGapUs = 0;
    }
    WriteRow(frameSummary.frames > 0 ? "ok" : "no_frames");
    const int pass = static_cast<int>(runIndex / std::max<std::uint64_t>(1, matrix.CombosPerPass()));
    Best &b = best[std::min(pass, kMaxMsaaPasses - 1)];
    if (frameSummary.frames > 0) {
        ++okRuns;
        ++b.ok;
        const double fps = 1000.0 / frameSummary.msAvg;
        if (!b.any || fps > b.fps) {
            b.fps = fps;
            b.fpsSpec = spec;
        }
        const double sum = spec.clocks[0] + spec.clocks[1] + spec.clocks[2] + spec.clocks[3];
        if (frameSummary.msP99 <= kHeadroomMs && sum < b.headroomSum) {
            b.headroomSum = sum;
            b.headroomSpec = spec;
            b.headroomP99 = frameSummary.msP99;
        }
        b.any = true;
        char line[160];
        std::snprintf(line, sizeof line, "%dx %d/%d/%d/%d: %.1f fps avg, p99 %.2f ms", spec.msaa, spec.clocks[0], spec.clocks[1], spec.clocks[2],
                      spec.clocks[3], fps, frameSummary.msP99);
        lastResult = line;
    } else {
        ++failedRuns;
        ++b.fail;
        lastResult = "no frames were drawn";
    }
    lastRunSeconds = static_cast<double>(platform::MonotonicMicros() - runStartUs) / 1e6;
    if (matrix.cooldownSeconds > 0) {
        cooldownTicks = matrix.cooldownSeconds * 60;
        state.store(State::Cooldown, std::memory_order_release);
        return;
    }
    NextRun();
}

void Benchmark::Impl::StepCooldown() {
    if (--cooldownTicks <= 0) {
        NextRun();
    }
    PublishProgress("cooling down", false);
}

// The tick stopped for a long time (a suspend, or the debug menu): what was measured is not comparable, and after a resume the clocks and the render target are
// the saved profile's. The run is written as `suspended` (no statistics) and done again, at most kMaxRepeats times.
void Benchmark::Impl::Interrupted(std::uint64_t gapUs) {
    const State s = state.load(std::memory_order_acquire);
    SayF("BENCH: run %llu: the ticks stopped for %.1f s (suspend or menu) in state %d: the run is marked and done again (repeat %d of %d)",
         static_cast<unsigned long long>(runIndex + 1), static_cast<double>(gapUs) / 1e6, static_cast<int>(s), repeats + 1, kMaxRepeats);
    renderPhase.store(0, std::memory_order_release);
    if (s == State::Warmup || s == State::Measure || s == State::Finishing) {
        frames.Reset();
        frameSummary = FrameSummary{};
        tickSummary = TickSummary{};
        minCdramKb = minUserKb = minPhycontKb = minVglVramKb = 0xFFFFFFFFu;
        audioVoices = audioLateGaps = audioMaxGapUs = 0;
        WriteRow("suspended");
    }
    lastSeenUs = 0;
    if (s == State::Cooldown) { // this run's row is written: only the pause was interrupted
        NextRun();
        return;
    }
    if (++repeats > kMaxRepeats) {
        SayF("BENCH: run %llu was interrupted %d times: it is skipped", static_cast<unsigned long long>(runIndex + 1), kMaxRepeats);
        ++failedRuns;
        NextRun();
        return;
    }
    currentMsaa = 0; // the render target is asked for again
    currentVsync = -1;
    renderWaitTicks = 0;
    state.store(State::SetupRender, std::memory_order_release);
}

void Benchmark::Impl::NextRun() {
    repeats = 0;
    ++runIndex;
    if (runIndex >= runCount) {
        BeginRestore("the matrix is finished");
        return;
    }
    RunAt(matrix, runIndex, spec);
    state.store(spec.msaa != currentMsaa ? State::SetupRender : State::SetupRun, std::memory_order_release);
}

void Benchmark::Impl::BeginRestore(const char *why) {
    if (state.load(std::memory_order_acquire) == State::Restoring) {
        return;
    }
    renderPhase.store(0, std::memory_order_release);
    SayF("BENCH: ending: %s", why);
    if (game::Run *run = host->BenchRun()) {
        run->BenchSetInvulnerable(false); // the player is the game's again
    }
    // the saved Mode: its clocks, its MSAA mode and its vsync interval
    platform::ApplyClockProfileWithRetry(savedProfile, "bench restore", *log);
    const render::ProfileSettings s = render::SettingsFor(savedProfile);
    host->BenchRequestRender(s.msaaSamples, s.vsyncInterval);
    currentMsaa = s.msaaSamples;
    currentVsync = s.vsyncInterval;
    renderWaitTicks = 0;
    state.store(State::Restoring, std::memory_order_release);
}

void Benchmark::Impl::StepRestoring() {
    if (!host->BenchRenderIs(currentMsaa, currentVsync) && ++renderWaitTicks < kRenderWaitTicks) {
        return;
    }
    WriteSummary();
    doneAtUs = platform::MonotonicMicros();
    showUntilUs.store(doneAtUs + 60u * 1000000u, std::memory_order_release);
    state.store(State::Done, std::memory_order_release);
    PublishProgress(aborted ? "aborted" : "finished", true);
    Say(aborted ? "BENCH: aborted; the results so far are in bench.csv and bench.log" : "BENCH: finished; results in bench.csv and bench.log");
}

void Benchmark::Impl::WriteRow(const char *status) {
    const platform::bench::PowerReading p = platform::bench::ReadPower();
    game::Run *run = host->BenchRun();
    const int floor = run != nullptr ? run->PlayerFloor() : -1;
    const double seconds = frameSummary.frames > 0 ? static_cast<double>(frameSummary.frames) * frameSummary.msAvg / 1000.0 : 0.0;
    const double fps = frameSummary.msAvg > 0 ? 1000.0 / frameSummary.msAvg : 0.0;
    auto kb = [](std::uint32_t v) { return v == 0xFFFFFFFFu ? 0u : v; };
    char row[1024];
    std::snprintf(row, sizeof row,
                  "%llu,%llu,%d,0,%d,%d,%d,%d,%d,%d,%d,%d,%s,%llu,%.2f,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%s,%.1f,%.0f,%.1f,%llu,%.2f,%.0f,%u,%llu,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d\n",
                  static_cast<unsigned long long>(runIndex + 1), static_cast<unsigned long long>(runCount), spec.msaa, spec.clocks[0], spec.clocks[1],
                  spec.clocks[2], spec.clocks[3], applied.readback.mhz[0], applied.readback.mhz[1], applied.readback.mhz[2], applied.readback.mhz[3],
                  status, static_cast<unsigned long long>(frameSummary.frames), seconds, fps, frameSummary.msAvg, frameSummary.msMin, frameSummary.msMax,
                  frameSummary.msP50, frameSummary.msP95, frameSummary.msP99, frameSummary.swapMsAvg, frameSummary.swapShare,
                  BoundText(frameSummary.swapShare), frameSummary.drawsAvg, frameSummary.trianglesAvg, frameSummary.skinnedAvg,
                  static_cast<unsigned long long>(tickSummary.ticks), tickSummary.ratePerSecond, tickSummary.usAvg, tickSummary.usMax,
                  static_cast<unsigned long long>(tickSummary.overBudget), audioVoices, audioLateGaps, audioMaxGapUs, kb(minCdramKb), kb(minUserKb),
                  kb(minPhycontKb), kb(minVglVramKb), p.batteryPercent, p.batteryTempRaw, p.batteryMilliVolt, p.charging, floor);
    csv->Write("%s", row);
    csv->Flush();
    SayF("BENCH: run %llu/%llu %s: %dx %d/%d/%d/%d MHz (readback %d/%d/%d/%d): %llu frames, %.2f ms avg, p99 %.2f ms, %s-bound, tick %.0f us avg (%.1f/s)",
         static_cast<unsigned long long>(runIndex + 1), static_cast<unsigned long long>(runCount), status, spec.msaa, spec.clocks[0], spec.clocks[1],
         spec.clocks[2], spec.clocks[3], applied.readback.mhz[0], applied.readback.mhz[1], applied.readback.mhz[2], applied.readback.mhz[3],
         static_cast<unsigned long long>(frameSummary.frames), frameSummary.msAvg, frameSummary.msP99, BoundText(frameSummary.swapShare),
         tickSummary.usAvg, tickSummary.ratePerSecond);
}

void Benchmark::Impl::WriteSummary() {
    const double elapsed = static_cast<double>(platform::MonotonicMicros() - sweepStartUs) / 1e6;
    log->Write("\n==== SUMMARY ====\n%s after %s: %d runs ok, %d failed of %llu planned\n", aborted ? "ABORTED" : "FINISHED",
               DurationText(elapsed).c_str(), okRuns, failedRuns, static_cast<unsigned long long>(runCount));
    if (aborted) {
        log->Write("reason: %s\n", abortWhy.c_str());
    }
    for (int pass = 0; pass < matrix.msaaCount; ++pass) {
        const Best &b = best[pass];
        if (!b.any) {
            log->Write("MSAA %dx: no completed run\n", matrix.msaa[pass]);
            continue;
        }
        log->Write("MSAA %dx: %d ok, %d failed; highest fps %.1f at ARM/BUS/GPU/XBAR %d/%d/%d/%d", matrix.msaa[pass], b.ok, b.fail, b.fps,
                   b.fpsSpec.clocks[0], b.fpsSpec.clocks[1], b.fpsSpec.clocks[2], b.fpsSpec.clocks[3]);
        if (b.headroomSum < 1e8) {
            log->Write("; lowest clock sum with p99 <= %.1f ms (20%% headroom to 60 fps): %d/%d/%d/%d (p99 %.2f ms)\n", kHeadroomMs, b.headroomSpec.clocks[0],
                       b.headroomSpec.clocks[1], b.headroomSpec.clocks[2], b.headroomSpec.clocks[3], b.headroomP99);
        } else {
            log->Write("; no run held 60 fps with 20%% headroom\n");
        }
    }
    log->Write("tools/bench_report.py bench.csv prints the table.\n");
    log->Flush();
}

void Benchmark::Impl::PublishProgress(const char *phaseText, bool force) {
    (void)force;
    Progress &p = progress.Back();
    int n = 0;
    auto put = [&](const char *format, auto... args) {
        if (n < kProgressLines) {
            std::snprintf(p.text[n++], kProgressLineBytes, format, args...);
        }
    };
    const State s = state.load(std::memory_order_acquire);
    const double elapsed = static_cast<double>(platform::MonotonicMicros() - sweepStartUs) / 1e6;
    if (s == State::Done) {
        put("BENCHMARK %s", aborted ? "ABORTED" : "FINISHED");
        put("%d runs ok, %d failed, %s. The saved Mode is back.", okRuns, failedRuns, DurationText(elapsed).c_str());
        put("Results: ux0:data/DAVG00087/bench.csv and bench.log");
        if (aborted) {
            put("Reason: %s", abortWhy.c_str());
        }
        put("The run goes on: open the pause menu to quit.");
    } else {
        const int pass = static_cast<int>(runIndex / std::max<std::uint64_t>(1, matrix.CombosPerPass()));
        put("BENCHMARK run %llu of %llu   MSAA %dx (pass %d of %d)   %s", static_cast<unsigned long long>(runIndex + 1),
            static_cast<unsigned long long>(runCount), spec.msaa, pass + 1, matrix.msaaCount, phaseText);
        put("clocks ARM/BUS/GPU/XBAR: asked %d/%d/%d/%d, read back %d/%d/%d/%d MHz", spec.clocks[0], spec.clocks[1], spec.clocks[2], spec.clocks[3],
            applied.readback.mhz[0], applied.readback.mhz[1], applied.readback.mhz[2], applied.readback.mhz[3]);
        if (s == State::Measure) {
            put("measuring %.1f of %d s   frames %llu", static_cast<double>(measureTick) / 60.0, matrix.runSeconds,
                static_cast<unsigned long long>(framesSeen.load(std::memory_order_relaxed)));
        } else {
            put("%s", lastResult.empty() ? "" : "");
        }
        put("last: %s", lastResult.empty() ? "-" : lastResult.c_str());
        const std::uint64_t done = runIndex;
        double eta = 0;
        if (done > 0) {
            eta = elapsed / static_cast<double>(done) * static_cast<double>(runCount - done);
        } else {
            eta = EstimatedSeconds(matrix);
        }
        put("elapsed %s   ETA %s   (%d ok, %d failed)", DurationText(elapsed).c_str(), DurationText(eta).c_str(), okRuns, failedRuns);
        put("ABORT: hold L + R + Select + Cross (half a second). Results so far stay in bench.csv.");
    }
    p.lines = n;
    progress.Publish();
}

// ---------------------------------------------------------------------------------------------------------------- the render thread

void Benchmark::OnFrame(std::uint64_t frameUs, const render::FrameStats &stats) {
    Impl &d = *impl_;
    const int phase = d.renderPhase.load(std::memory_order_acquire);
    if (phase == 0 || phase == 3) {
        return;
    }
    const std::uint64_t now = platform::MonotonicMicros();
    auto sample = [&d]() {
        const render::MemorySnapshot m = render::TakeMemorySnapshot();
        auto kb = [](std::size_t bytes) { return static_cast<std::uint32_t>(bytes / 1024); };
        d.minCdramKb = std::min(d.minCdramKb, kb(m.kernel.cdram));
        d.minUserKb = std::min(d.minUserKb, kb(m.kernel.user));
        d.minPhycontKb = std::min(d.minPhycontKb, kb(m.kernel.phycont));
        d.minVglVramKb = std::min(d.minVglVramKb, kb(m.vglVram));
    };
    if (phase == 1) {
        d.frames.Add(static_cast<std::uint32_t>(std::min<std::uint64_t>(frameUs, 0xFFFFFFFFu)), stats.swapMicros, stats.drawCalls, stats.triangles,
                     stats.skinnedDraws);
        d.framesSeen.store(d.frames.Frames(), std::memory_order_relaxed);
        if (now - d.lastMemUs >= 1000000u) {
            d.lastMemUs = now;
            sample();
        }
    } else {
        sample();
        d.renderPhase.store(3, std::memory_order_release);
    }
}

void Benchmark::Draw(const render::Font &font) {
    Impl &d = *impl_;
    const State s = d.state.load(std::memory_order_acquire);
    if (s == State::Idle || s == State::Prepared) {
        return;
    }
    if (s == State::Done && platform::MonotonicMicros() > d.showUntilUs.load(std::memory_order_acquire)) {
        return;
    }
    if (d.progress.Acquire()) {
        d.shown = d.progress.Front();
    }
    painter::Begin2d();
    const painter::Color white{1.0f, 1.0f, 1.0f, 1.0f};
    const painter::Color yellow{1.0f, 0.9f, 0.3f, 1.0f};
    int y = 6;
    const int step = font.Height() + 2;
    for (int i = 0; i < d.shown.lines; ++i) {
        painter::DrawText(font, d.shown.text[i], 8, y, i == 0 ? yellow : white);
        y += step;
    }
}

} // namespace bench
} // namespace debug
