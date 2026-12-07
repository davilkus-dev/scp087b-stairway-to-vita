"""BENCH(D-155): TEMPORARY, removed with the benchmark. M7 steps 7.1 and 7.2: the plain-C++ parts of the clock / MSAA benchmark compiled for the host
(src/debug/bench/bench_config.cpp and bench_stats.cpp; the clock-name function of src/platform/bench_power.cpp is replaced by a stub, the rest of that
file is the Vita's), the report script on a synthetic bench.csv, and the rule that keeps the benchmark one removable commit."""
import csv
import io
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")

HARNESS = r'''
#include "debug/bench/bench_config.h"
#include "debug/bench/bench_stats.h"
#include <cstdio>
#include <string>
namespace platform { namespace bench {
const char *ClockName(int c) { static const char *n[] = {"ARM", "BUS", "GPU", "XBAR"}; return n[c]; }
int StockMax(int c) { static const int m[] = {444, 222, 222, 166}; return m[c]; }
}}
using namespace debug::bench;
static platform::bench::Steps MakeSteps() {
    platform::bench::Steps s;
    const int arm[] = {444, 333, 222, 166, 111}, bus[] = {222, 166, 111}, gpu[] = {222, 166, 111, 83}, xbar[] = {166, 111};
    auto fill = [&](int c, const int *v, int n) { s.count[c] = n; for (int i = 0; i < n; ++i) s.mhz[c][i] = v[i]; };
    fill(0, arm, 5); fill(1, bus, 3); fill(2, gpu, 4); fill(3, xbar, 2);
    return s;
}
int main(int argc, char **argv) {
    std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "matrix") {
        Config cfg; std::string notes;
        std::string text;
        for (int i = 2; i < argc; ++i) { text += argv[i]; text += "\n"; }
        bool good = ParseConfig(text.c_str(), cfg, notes);
        Matrix m = BuildMatrix(cfg, MakeSteps(), notes);
        std::printf("good=%d\nnotes=%zu\nmsaa=%d:", good ? 1 : 0, std::count(notes.begin(), notes.end(), '\n'), m.msaaCount);
        for (int i = 0; i < m.msaaCount; ++i) std::printf(" %d", m.msaa[i]);
        std::printf("\ncounts=%d,%d,%d,%d\ncombos=%llu\nruns=%llu\nseconds=%d,%d,%d\nper_run=%.1f\ntotal=%.1f\ntext=%s\n",
                    m.count[0], m.count[1], m.count[2], m.count[3], (unsigned long long)m.CombosPerPass(), (unsigned long long)m.RunCount(),
                    m.runSeconds, m.warmupSeconds, m.cooldownSeconds, SecondsPerRun(m), EstimatedSeconds(m), DurationText(EstimatedSeconds(m)).c_str());
        for (std::uint64_t i = 0; i < m.RunCount(); ++i) {
            RunSpec r; if (!RunAt(m, i, r)) { std::printf("RunAt %llu failed\n", (unsigned long long)i); continue; }
            std::printf("run %llu %d %d %d %d %d\n", (unsigned long long)i, r.msaa, r.clocks[0], r.clocks[1], r.clocks[2], r.clocks[3]);
        }
        RunSpec r; std::printf("past_end=%d\n", RunAt(m, m.RunCount(), r) ? 1 : 0);
    } else if (mode == "ini") {
        std::printf("%s", DefaultIniText());
    } else if (mode == "duration") {
        for (int i = 2; i < argc; ++i) std::printf("%s\n", DurationText(std::atof(argv[i])).c_str());
    } else if (mode == "frames") {
        FrameRecorder f;
        // 1000 frames of 5.0 ms (swap 1 ms), 9 of 8.0 ms, one of 250 ms (the overflow bucket)
        for (int i = 0; i < 1000; ++i) f.Add(5000, 1000, 20, 3000, 4);
        for (int i = 0; i < 9; ++i) f.Add(8000, 1000, 20, 3000, 4);
        f.Add(250000, 2000, 20, 3000, 4);
        FrameSummary s = f.Summary();
        std::printf("frames=%llu avg=%.4f min=%.3f max=%.3f p50=%.3f p95=%.3f p99=%.3f p999=%.3f swap_avg=%.4f share=%.4f draws=%.1f tris=%.1f skinned=%.1f\n",
                    (unsigned long long)s.frames, s.msAvg, s.msMin, s.msMax, s.msP50, s.msP95, s.msP99, 0.0, s.swapMsAvg, s.swapShare, s.drawsAvg, s.trianglesAvg, s.skinnedAvg);
        FrameRecorder e; FrameSummary z = e.Summary();
        std::printf("empty frames=%llu avg=%.1f p99=%.1f\n", (unsigned long long)z.frames, z.msAvg, z.msP99);
        e.Reset();
    } else if (mode == "ticks") {
        TickRecorder t; t.Reset(1000000);
        for (int i = 0; i < 100; ++i) t.Add(i == 50 ? 20000 : 4000);
        TickSummary s = t.Summary(1000000 + 2000000);
        std::printf("ticks=%llu avg=%.1f max=%u over=%llu rate=%.2f\n", (unsigned long long)s.ticks, s.usAvg, s.usMax, (unsigned long long)s.overBudget, s.ratePerSecond);
    }
    return 0;
}
'''


def run_harness(*args):
    if CXX is None:
        raise unittest.SkipTest('no host C++ compiler')
    global _binary
    if _binary is None:
        directory = Path(tempfile.mkdtemp(prefix='bench_harness_'))
        source = directory / 'harness.cpp'
        source.write_text('#include <algorithm>\n#include <cstdlib>\n' + HARNESS, encoding='utf-8')
        binary = directory / 'harness'
        subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Werror', '-I', str(ROOT / 'src'), str(source),
                        str(ROOT / 'src/debug/bench/bench_config.cpp'), str(ROOT / 'src/debug/bench/bench_stats.cpp'), '-o', str(binary)],
                       check=True, capture_output=True, text=True)
        _binary = binary
    out = subprocess.run([str(_binary), *args], check=True, capture_output=True, text=True).stdout
    return out


_binary = None


def kv(text):
    result = {}
    for line in text.splitlines():
        if '=' in line:
            key, value = line.split('=', 1)
            result[key] = value
    return result


class MatrixTests(unittest.TestCase):
    def test_full_product_and_order(self):
        out = run_harness('matrix', 'full = 1')
        v = kv(out)
        self.assertEqual(v['good'], '1')
        self.assertEqual(v['counts'], '5,3,4,2')
        self.assertEqual(v['combos'], str(5 * 3 * 4 * 2))
        self.assertEqual(v['runs'], str(5 * 3 * 4 * 2 * 3))
        runs = [line.split()[1:] for line in out.splitlines() if line.startswith('run ')]
        self.assertEqual(len(runs), 360)
        self.assertEqual(runs[0], ['0', '4', '444', '222', '222', '166'], 'the first run is the stock maximum with 4x MSAA')
        self.assertEqual(runs[119], ['119', '4', '111', '111', '83', '111'])
        self.assertEqual(runs[120][1:3], ['2', '444'], 'the second MSAA pass begins with the stock maximum again')
        self.assertEqual(runs[240][1], '1')
        self.assertEqual(len({tuple(r[1:]) for r in runs}), 360, 'no run twice')
        self.assertEqual(v['past_end'], '0')

    def test_defaults_and_time(self):
        # no bench.ini: the SHORT default, 2 x 2 x 3 x 2 clock sets x 3 MSAA passes = 72 runs, about 40 minutes
        out = run_harness('matrix')
        v = kv(out)
        self.assertEqual(v['counts'], '2,2,3,2')
        self.assertEqual(v['runs'], '72')
        self.assertEqual(v['seconds'], '20,8,0')
        self.assertEqual(v['per_run'], '32.0')  # 20 + 8 + 0 + the 4 s estimate
        self.assertEqual(float(v['total']), 72 * 32.0)
        self.assertEqual(v['text'], '38m 24s')
        self.assertTrue(30 * 60 <= float(v['total']) <= 45 * 60, 'the first run is 30 to 45 minutes')
        self.assertEqual(v['msaa'].split(':')[1].split(), ['4', '2', '1'])
        runs = [line.split()[1:] for line in out.splitlines() if line.startswith('run ')]
        self.assertEqual(runs[0], ['0', '4', '444', '222', '222', '166'])
        self.assertEqual(runs[71], ['71', '1', '333', '166', '111', '111'])

    def test_written_default_file_is_the_default(self):
        # the text the game writes parses to the same matrix as no file at all, and 'full = 1' (commented out in it) is the whole product
        text = [line for line in run_harness('ini').split('\n') if line != '']
        self.assertTrue(text[0].startswith('# bench.ini'))
        again = kv(run_harness('matrix', *text))
        base = kv(run_harness('matrix'))
        for key in ('counts', 'runs', 'seconds', 'msaa', 'good'):
            self.assertEqual(again[key], base[key], key)
        full = kv(run_harness('matrix', *text, 'full = 1'))
        self.assertEqual(full['runs'], '360')
        allone = kv(run_harness('matrix', 'arm = all'))
        self.assertEqual(allone['counts'], '5,2,3,2')

    def test_ini_cuts_the_matrix(self):
        out = run_harness('matrix', 'arm = 444, 222 # two', 'bus = 222', 'gpu = 222, 111', 'xbar = 166', 'msaa = 4, 1',
                          'run_seconds = 10', 'warmup_seconds = 6', 'cooldown_seconds = 3')
        v = kv(out)
        self.assertEqual(v['good'], '1')
        self.assertEqual(v['counts'], '2,1,2,1')
        self.assertEqual(v['runs'], '8')
        self.assertEqual(v['msaa'].split(':')[1].split(), ['4', '1'])
        self.assertEqual(v['seconds'], '10,6,3')
        runs = [line.split()[1:] for line in out.splitlines() if line.startswith('run ')]
        self.assertEqual(runs[1], ['1', '4', '444', '222', '111', '166'])
        self.assertEqual(runs[2], ['2', '4', '222', '222', '222', '166'])

    def test_values_that_are_no_step_are_dropped_and_said(self):
        out = run_harness('matrix', 'arm = 444, 400, 333', 'gpu = 222, 222, 41', 'xbar = 100')
        v = kv(out)
        self.assertEqual(v['counts'], '2,2,1,0')
        self.assertEqual(v['notes'], '3')  # 400 (ARM), 41 (GPU) and 100 (XBAR); the duplicate 222 is merged silently
        self.assertEqual(v['runs'], '0')

    def test_bad_lines(self):
        out = run_harness('matrix', 'arm 444', 'bus = x', 'msaa = 3, 4', 'foo = 1', 'run_seconds = 9999')
        v = kv(out)
        self.assertEqual(v['good'], '0')
        self.assertEqual(v['msaa'].split(':')[1].split(), ['4'])
        self.assertEqual(v['counts'], '2,2,3,2', 'a bad line leaves the default')
        self.assertEqual(v['seconds'].split(',')[0], '600', 'run_seconds is clamped')

    def test_duration_text(self):
        self.assertEqual(run_harness('duration', '0', '45', '59.6', '60', '2230', '3599.4', '3600', '7500').split('\n')[:-1],
                         ['0s', '45s', '1m 00s', '1m 00s', '37m 10s', '59m 59s', '1h 00m', '2h 05m'])


class StatsTests(unittest.TestCase):
    def test_frame_summary(self):
        v = {}
        for line in run_harness('frames').splitlines():
            if line.startswith('frames='):
                v = dict(part.split('=') for part in line.split())
        self.assertEqual(v['frames'], '1010')
        self.assertAlmostEqual(float(v['avg']), (1000 * 5.0 + 9 * 8.0 + 250.0) / 1010, places=3)
        self.assertEqual(float(v['min']), 5.0)
        self.assertEqual(float(v['max']), 250.0)
        self.assertAlmostEqual(float(v['p50']), 5.05, places=2, msg='the middle of the 5.0-5.1 ms bucket')
        self.assertAlmostEqual(float(v['p95']), 5.05, places=2)
        self.assertAlmostEqual(float(v['p99']), 5.05, places=2)  # the 9 slow ones and the overflow are less than 1 %
        self.assertAlmostEqual(float(v['share']), (1000 * 1.0 + 9 * 1.0 + 2.0) / (1000 * 5.0 + 9 * 8.0 + 250.0), places=3)
        self.assertEqual(float(v['draws']), 20.0)
        self.assertEqual(float(v['skinned']), 4.0)
        self.assertIn('empty frames=0 avg=0.0 p99=0.0', run_harness('frames'))

    def test_tick_summary(self):
        v = dict(part.split('=') for part in run_harness('ticks').split())
        self.assertEqual(v['ticks'], '100')
        self.assertEqual(v['max'], '20000')
        self.assertEqual(v['over'], '1')
        self.assertAlmostEqual(float(v['avg']), (99 * 4000 + 20000) / 100, places=1)
        self.assertAlmostEqual(float(v['rate']), 50.0, places=2)  # 100 ticks in 2 s


def synthetic_csv(path):
    header = ('run,total,msaa,vsync,req_arm,req_bus,req_gpu,req_xbar,rb_arm,rb_bus,rb_gpu,rb_xbar,status,frames,seconds,fps_avg,ms_avg,ms_min,ms_max,ms_p50,'
              'ms_p95,ms_p99,swap_ms_avg,swap_share,bound,draws_avg,tris_avg,skinned_avg,ticks,tick_rate,tick_us_avg,tick_us_max,ticks_over_16ms,'
              'audio_voices,audio_late_gaps,audio_max_gap_us,cdram_free_kb_min,user_free_kb_min,phycont_free_kb_min,vgl_vram_free_kb_min,batt_pct,'
              'batt_temp_raw,batt_mv,charging,floor').split(',')
    runs = [
        # run, msaa, clocks, status, ms_avg, p99, tick_rate, over
        (1, 4, (444, 222, 222, 166), 'ok', 6.0, 8.0, 60.0, 0),
        (2, 4, (444, 222, 222, 111), 'ok', 6.2, 8.5, 60.0, 0),
        (3, 4, (333, 222, 166, 111), 'ok', 9.0, 12.0, 60.0, 0),
        (4, 4, (222, 166, 111, 111), 'ok', 18.0, 25.0, 55.0, 12),
        (5, 4, (111, 111, 111, 111), 'clock_fail', 0, 0, 0, 0),
        (6, 1, (444, 222, 222, 166), 'ok', 4.0, 5.0, 60.0, 0),
        (7, 1, (222, 111, 111, 111), 'ok', 11.0, 14.5, 60.0, 0),
    ]
    with open(path, 'w', newline='', encoding='utf-8') as handle:
        writer = csv.writer(handle)
        writer.writerow(header)
        for run, msaa, clk, status, ms, p99, rate, over in runs:
            ok = status == 'ok'
            writer.writerow([run, len(runs), msaa, 0, *clk, *(clk if ok else (0, 0, 0, 0)), status, 2000 if ok else 0, 20.0, 1000.0 / ms if ok else 0, ms,
                             ms * 0.8, ms * 3, ms * 0.95, ms * 1.1, p99, 2.0, 0.3, 'mixed', 30.0, 5000, 6.0, 1200, rate, 3000, 9000, over, 12, 0, 4000,
                             60000, 80000, 4000, 20000, 90 - run, 300 + run, 4100, 1, 40])


class ReportTests(unittest.TestCase):
    def run_report(self, *extra):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'bench.csv'
            synthetic_csv(path)
            return subprocess.run([sys.executable, '-I', str(ROOT / 'tools/bench_report.py'), str(path), *extra], check=True, capture_output=True, text=True).stdout

    def test_report_sections(self):
        out = self.run_report()
        self.assertIn('7 runs, 6 measured, 1 not (clock_fail)', out)
        self.assertIn('4x MSAA: 4 measured runs', out)
        self.assertIn('no MSAA: 2 measured runs', out)
        self.assertNotIn('2x MSAA', out)
        # 4x: p99 limit 13.33 ms: runs 1, 2, 3 hold it; run 4 does not (p99 25 ms and the simulation late); the cheapest is run 3 (sum 832 vs 1054 / 1000)
        section = out.split('4x MSAA: 4 measured runs')[1].split('no MSAA')[0]
        cheap = section.split('Cheapest clock sets that hold 60 fps')[1].split('\n\n')[0]
        self.assertIn('3 of 4 runs hold it', cheap)
        rows = [line.split() for line in cheap.splitlines() if re.match(r'\s+\d+\s+\d+/', line)]
        self.assertEqual([r[0] for r in rows], ['3', '2', '1'], 'cheapest clock sum first')
        self.assertIn('Sensitivity', section)
        self.assertIn('lowest CDRAM free 60000 KiB', out)

    def test_targets(self):
        out = self.run_report('--target', '30', '--battery', '0')
        self.assertIn('hold 30 fps with 20% headroom', out)
        self.assertNotIn('battery saver question', out)
        quiet = self.run_report('--top', '1')
        self.assertEqual(quiet.count('Fastest run'), 2)


class IsolationTests(unittest.TestCase):
    """The benchmark is one commit: every file that is the benchmark's own, and every hook line of another file, says BENCH(D-155)."""
    OWN = ['src/debug/bench/bench_config.cpp', 'src/debug/bench/bench_config.h', 'src/debug/bench/bench_stats.cpp', 'src/debug/bench/bench_stats.h',
           'src/debug/bench/benchmark.cpp', 'src/debug/bench/benchmark.h', 'src/platform/bench_power.cpp', 'src/platform/bench_power.h',
           'src/app/screens/debug_bench_screen.cpp', 'tools/bench_report.py', 'tests/test_bench.py']
    HOOKS = ['CMakeLists.txt', 'src/app/screens/debug_menu_screen.cpp', 'src/debug/render_test.cpp', 'src/engine/render/scene_renderer.cpp',
             'src/engine/render/scene_renderer.h', 'src/game/run.cpp', 'src/game/run.h', 'src/app/app_flow.cpp']

    def test_own_files_are_marked(self):
        for name in self.OWN:
            self.assertIn('BENCH(D-155)', (ROOT / name).read_text(encoding='utf-8'), name)

    def test_hooks_exist(self):
        for name in self.HOOKS:
            self.assertIn('BENCH(D-155)', (ROOT / name).read_text(encoding='utf-8'), name)

    def test_nothing_else_names_the_benchmark(self):
        found = set()
        for path in list((ROOT / 'src').rglob('*')) + list((ROOT / 'tools').glob('*.py')) + [ROOT / 'CMakeLists.txt']:
            if path.is_file() and path.suffix in ('.cpp', '.h', '.py', '.txt'):
                if 'BENCH(D-155)' in path.read_text(encoding='utf-8', errors='ignore'):
                    found.add(path.relative_to(ROOT).as_posix())
        self.assertEqual(found, set(self.OWN + self.HOOKS) - {'tests/test_bench.py'})

    def test_vita_headers_only_in_platform(self):
        for path in (ROOT / 'src/debug/bench').glob('*'):
            self.assertNotIn('<psp2/', path.read_text(encoding='utf-8'), path.name)
        self.assertIn('<psp2/power.h>', (ROOT / 'src/platform/bench_power.cpp').read_text(encoding='utf-8'))

    def test_never_above_stock_and_no_kernel_api(self):
        text = (ROOT / 'src/platform/bench_power.cpp').read_text(encoding='utf-8')
        self.assertIn('{"ARM", 444', text)
        self.assertIn('{"BUS", 222', text)
        self.assertIn('{"GPU", 222', text)
        self.assertIn('{"XBAR", 166', text)
        self.assertNotIn('kernel/modulemgr', text)
        self.assertNotRegex(text, r'sceKernelPower|kscePower|taiHen')


if __name__ == '__main__':
    unittest.main()
