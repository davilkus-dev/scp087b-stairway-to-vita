"""D-187: the way back from the system waits for nothing on the card or the clocks, and says what happened.

platform/log.cpp, platform/io_watch.cpp, platform/clock_profile.cpp and app/return_report.cpp built for the host over
fake psp2 calls (tests/fake_psp2/); the wiring in main.cpp pinned by text. Nothing here ran on a Vita.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "app/return_report.h"
#include "engine/audio/audio.h"
#include "platform/clock_profile.h"
#include "platform/io_watch.h"
#include "platform/log.h"
#include "platform/runtime.h"
#include "platform/thread.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::fflush(stdout); std::_Exit(1); } } while (0)

static std::atomic<std::uint64_t> nowUs{1000000};
static bool writerStarted = false; // the fake never runs the writer: the test calls Drain
static int delays = 0;
static int wrongReadbacks = 0;
static int arm = 0, bus = 0, gpu = 0, xbar = 0;

namespace platform {
std::uint64_t MonotonicMicros() { return nowUs.load(); }
bool Thread::Start(const char *, int, ThreadEntry, void *) {
    writerStarted = true;
    id_ = 1;
    return true;
}
void Thread::Join() { id_ = -1; }
void SleepMicros(std::uint32_t us) { nowUs += us; }
} // namespace platform

namespace audio { // the report is run without an engine: these are only linked
void Engine::NoteResume() {}
AudioHealth Engine::TakeHealth() { return AudioHealth{}; }
} // namespace audio

int sceKernelGetThreadId() { return 3; }
int sceKernelGetThreadInfo(int, SceKernelThreadInfo *info) {
    std::snprintf(info->name, sizeof(info->name), "%s", "game_simulation");
    return 0;
}
int sceKernelDelayThread(unsigned us) {
    ++delays;
    nowUs += us;
    return 0;
}
int scePowerSetArmClockFrequency(int v) { arm = v; return 0; }
int scePowerSetBusClockFrequency(int v) { bus = v; return 0; }
int scePowerSetGpuClockFrequency(int v) { gpu = v; return 0; }
int scePowerSetGpuXbarClockFrequency(int v) { xbar = v; return 0; }
int scePowerGetArmClockFrequency() {
    if (wrongReadbacks > 0) {
        --wrongReadbacks;
        return 333;
    }
    return arm;
}
int scePowerGetBusClockFrequency() { return bus; }
int scePowerGetGpuClockFrequency() { return gpu; }
int scePowerGetGpuXbarClockFrequency() { return xbar; }

static std::string Read(const char *name) {
    std::ifstream in(std::string("ux0:data/DAVG00087/") + name, std::ios::binary);
    std::ostringstream o;
    o << in.rdbuf();
    return o.str();
}
static int Count(const std::string &text, const std::string &needle) {
    int n = 0;
    for (std::size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) {
        ++n;
    }
    return n;
}

static void deferred_log() {
    {
        platform::Log log("a.log", platform::Log::Mode::AppendRotating);
        log.Write("before %d\n", 1);
        log.Flush();
        CHECK(Read("a.log") == "before 1\n");
        log.Defer();
        CHECK(writerStarted);
        log.Write("after %d\n", 2);
        log.Flush();
        CHECK(Read("a.log") == "before 1\n"); // neither call touched the file
        log.Drain();                           // the writer's pass
        CHECK(Read("a.log") == "before 1\nafter 2\n");
        const std::string line(900, 'x');
        for (int i = 0; i < 40; ++i) { // more than the buffer holds: dropped and said so, never waited for
            log.Write("%s\n", line.c_str());
        }
        CHECK(Read("a.log") == "before 1\nafter 2\n");
        log.Drain();
        CHECK(Count(Read("a.log"), line) == static_cast<int>(platform::Log::kDeferredBytes / 901));
        CHECK(Count(Read("a.log"), "LOG: 22 lines dropped") == 1);
        const std::string longer(3000, 'y');
        log.Write("%s\n", longer.c_str()); // cut, and still a line
        log.Drain();
        CHECK(Read("a.log").back() == '\n');
        CHECK(Count(Read("a.log"), longer) == 0);
        log.Write("last\n");
        log.Drain();
        log.Sync(); // nothing waiting: returns at once
        CHECK(Count(Read("a.log"), "last\n") == 1);
    }
}

static void clock_apply() {
    platform::Log log("c.log");
    platform::ClockApply clocks;
    clocks.Begin(platform::ClockProfile::Performance, "resume", nowUs.load());
    CHECK(arm == 444 && gpu == 222);
    CHECK(clocks.Step(nowUs.load() + 99999, log) == platform::ClockApply::State::Settling); // never waits
    CHECK(delays == 0);
    CHECK(clocks.Step(nowUs.load() + 100000, log) == platform::ClockApply::State::Verified);
    CHECK(clocks.Attempts() == 1);
    CHECK(clocks.Step(nowUs.load() + 200000, log) == platform::ClockApply::State::Idle);
    wrongReadbacks = 2; // two bad readbacks: the setters again, the third verifies
    std::uint64_t at = nowUs.load();
    clocks.Begin(platform::ClockProfile::Performance, "resume", at);
    CHECK(clocks.Step(at += 100000, log) == platform::ClockApply::State::Settling);
    CHECK(clocks.Step(at += 100000, log) == platform::ClockApply::State::Settling);
    CHECK(clocks.Step(at += 100000, log) == platform::ClockApply::State::Verified);
    CHECK(clocks.Attempts() == 3);
    wrongReadbacks = 100;
    CHECK(!platform::ApplyClockProfileWithRetry(platform::ClockProfile::Performance, "startup", log));
    CHECK(delays == 4);
    log.Flush();
    CHECK(Count(Read("c.log"), "clock verification exhausted event=startup attempts=4") == 1);
    clocks.Begin(platform::ClockProfile::Performance, "resume", at);
    clocks.Cancel();
    CHECK(clocks.Step(at + 500000, log) == platform::ClockApply::State::Idle);
}

static void report() {
    platform::Log log("r.log");
    app::ReturnReport r;
    r.Init(log, nullptr);
    std::uint64_t at = 10000000;
    r.Loop(at, true);
    r.Frame(at);
    r.Paused(at, "app-deactivated");
    r.NotDrawing();
    r.Loop(at + 7000000, false); // back from a sleep, before the resume is handled: no gap of anything
    at += 7000000; // seven seconds away: no gap of anything
    r.Resumed(at);
    r.ClocksSet(at + 1000);
    r.AppTold(at + 2000);
    r.Loop(at + 16000, true);
    r.Ticked(at + 16000);
    r.Frame(at + 30000);
    r.ClocksDone(at + 103000, 1, true);
    // a read that took 3 s during the window, and the render thread standing still with it
    nowUs = at + 3200000;
    platform::NoteFileAccess("read", "app0:assets/menu.pak", 32768, at + 200000);
    r.Frame(at + 3200000);
    for (std::uint64_t t = at + 16000; t <= at + 5100000; t += 16000) {
        r.Loop(t, true);
    }
    log.Flush();
    const std::string text = Read("r.log");
    CHECK(Count(text, "RETURN 1:") == 2);
    CHECK(Count(text, "away_ms=7000 reason=app-deactivated; ms after the resume was seen: clocks set 1, app told 2, "
                      "first tick 16, first frame 30, clocks read back 103 (attempt 1 verified=yes), voices on 103") == 1);
    CHECK(Count(text, "longest gaps ms simulation 16, render 3170, audio control 0, mixer 0; longest file access "
                      "3000 ms, slow ones 1") == 1);
    CHECK(Count(text, "SLOW: ") == 1);
    CHECK(Count(text, "file read took 3000 ms (32768 bytes) on thread game_simulation: app0:assets/menu.pak") == 1);
    CHECK(Count(text, "STALL:") == 0);
    // outside a return: one line when something stood still, none otherwise
    std::uint64_t t = at + 5100000;
    for (int i = 0; i < 800; ++i) {
        r.Loop(t += 16000, true);
    }
    r.Loop(t += 2000000, true);
    for (int i = 0; i < 800; ++i) {
        r.Loop(t += 16000, true);
    }
    log.Flush();
    CHECK(Count(Read("r.log"), "STALL:") == 1);
    CHECK(Count(Read("r.log"), "longest gaps ms simulation 2000") == 1);
    // a second trip before the window of the first is over cuts it short
    r.Paused(t, "system-ui");
    r.Resumed(t += 100000);
    r.Paused(t += 1000000, "system-ui");
    log.Flush();
    CHECK(Count(Read("r.log"), "cut short by the next pause") == 1);
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    ::mkdir("ux0:data", 0777);
    ::mkdir("ux0:data/DAVG00087", 0777);
    const std::string name = argv[1];
    if (name == "deferred_log") {
        deferred_log();
    } else if (name == "clock_apply") {
        clock_apply();
    } else {
        CHECK(name == "report");
        report();
    }
    std::printf("OK\n");
    return 0;
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class TestHost(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        folder = Path(cls.tmp.name)
        (folder / 'harness.cpp').write_text(HARNESS)
        cls.exe = folder / 'harness'
        sources = ['platform/log.cpp', 'platform/io_watch.cpp', 'platform/clock_profile.cpp', 'app/return_report.cpp',
                   'core/save_data.cpp']
        build = subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-pthread',
                                f'-I{ROOT / "tests/fake_psp2"}', f'-I{SRC}', str(folder / 'harness.cpp'),
                                *(str(SRC / s) for s in sources), '-o', str(cls.exe)], capture_output=True, text=True)
        if build.returncode != 0:
            raise AssertionError('the host build failed:\n' + build.stderr)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def scenario(self, name):
        with tempfile.TemporaryDirectory() as cwd:
            result = subprocess.run([str(self.exe), name], cwd=cwd, capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_a_deferred_log_never_touches_the_card_on_the_calling_thread(self):
        self.scenario('deferred_log')

    def test_the_clocks_are_read_back_without_waiting(self):
        self.scenario('clock_apply')

    def test_the_lines_of_a_return(self):
        self.scenario('report')


def function_body(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 0
    for i in range(brace, len(source)):
        depth += source[i] == '{'
        depth -= source[i] == '}'
        if depth == 0:
            return source[brace:i + 1]
    raise AssertionError(signature)


class TestWiring(unittest.TestCase):
    main = (SRC / 'main.cpp').read_text()

    def test_logs_are_deferred_before_the_threads_that_must_not_wait_use_them(self):
        self.assertLess(self.main.index('platformLog.Defer();'), self.main.index('sceKernelCreateThread("game_simulation"'))
        self.assertLess(self.main.index('bootLog.Defer();'),
                        self.main.index('simulation.sceneReady.store(true, std::memory_order_release);'))

    def test_the_resume_does_not_wait_for_the_clocks(self):
        loop = function_body(self.main, 'int RunSimulation(')
        resume = loop[loop.index('if (paused || app.resumed)'):loop.index('if (voicesHeld) {')]
        self.assertIn('clocks.Begin(simulation.profile.load(), "resume"', resume)
        self.assertNotIn('ApplyClockProfileWithRetry', resume)
        self.assertNotIn('Activity::Paused', resume)          # the render thread goes on drawing
        self.assertIn('clocks.Step(', loop)

    def test_the_voices_stay_held_until_the_readback(self):
        loop = function_body(self.main, 'int RunSimulation(')
        self.assertIn('simulation.audio != nullptr && !voicesHeld', loop)
        step = function_body(loop, 'if (voicesHeld) {\n            const platform::ClockApply::State state')
        self.assertIn('SetSystemPaused(false)', step)


if __name__ == '__main__':
    unittest.main()
