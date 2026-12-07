#!/usr/bin/env python3
"""BENCH(D-155): TEMPORARY. Turns the benchmark's bench.csv into a readable report (M7 steps 7.1 and 7.2).

    python3 tools/bench_report.py bench.csv [--target 60] [--headroom 0.20] [--top 10] [--battery 30]

The CSV is written by the game (src/debug/bench/benchmark.cpp) to ux0:data/DAVG00087/bench.csv, one line per run.
Frame times are with the frame rate UNLOCKED (vsync interval 0), so they are compute times; "holds 60 fps with 20 % headroom" means the 99th
percentile frame took at most 80 % of 16.67 ms. The simulation (60 ticks per second, D-010) must also keep up: tick_rate at least 59.5 per second and
no tick over 16.67 ms. Cost of a clock set is the plain sum of the four MHz values (a stand-in for power: the Vita offers no power meter); ties go to
the lower ARM, then GPU. Standard library only. Removed together with the benchmark (D-155).
"""
import argparse
import csv
import sys
from collections import defaultdict

FRAME_60_MS = 1000.0 / 60.0
CLOCKS = ('arm', 'bus', 'gpu', 'xbar')
MSAA_NAMES = {1: 'no MSAA', 2: '2x MSAA', 4: '4x MSAA'}


def load(path):
    rows = []
    with open(path, newline='', encoding='utf-8') as handle:
        for raw in csv.DictReader(handle):
            row = {'status': raw['status'], 'bound': raw.get('bound', '')}
            try:
                for key in ('run', 'msaa', 'frames', 'ticks', 'ticks_over_16ms', 'batt_pct', 'batt_temp_raw', 'floor', 'audio_late_gaps'):
                    row[key] = int(raw[key])
                for key in ('fps_avg', 'ms_avg', 'ms_min', 'ms_max', 'ms_p50', 'ms_p95', 'ms_p99', 'swap_share', 'tick_rate', 'tick_us_avg',
                            'tick_us_max', 'draws_avg', 'tris_avg', 'seconds'):
                    row[key] = float(raw[key])
                for c in CLOCKS:
                    row['req_' + c] = int(raw['req_' + c])
                    row['rb_' + c] = int(raw['rb_' + c])
                for key in ('cdram_free_kb_min', 'user_free_kb_min', 'phycont_free_kb_min', 'vgl_vram_free_kb_min'):
                    row[key] = int(raw[key])
            except (KeyError, ValueError) as error:
                print('skipped a line that cannot be read (%s): %r' % (error, raw.get('run')), file=sys.stderr)
                continue
            rows.append(row)
    return rows


def clocks_text(row):
    return '%3d/%3d/%3d/%3d' % tuple(row['req_' + c] for c in CLOCKS)


def cost(row):
    return sum(row['req_' + c] for c in CLOCKS)


def sim_ok(row):
    return row['tick_rate'] >= 59.5 and row['ticks_over_16ms'] == 0


def holds(row, frame_ms, headroom):
    return row['status'] == 'ok' and row['ms_p99'] <= frame_ms * (1.0 - headroom) and sim_ok(row)


def table(rows, title, fields):
    print(title)
    if not rows:
        print('  (none)\n')
        return
    header = '  ' + '  '.join('%*s' % (w, name) for name, w, _ in fields)
    print(header)
    for row in rows:
        print('  ' + '  '.join('%*s' % (w, fmt(row)) for _, w, fmt in fields))
    print()


FIELDS = [
    ('run', 4, lambda r: str(r['run'])),
    ('ARM/BUS/GPU/XBAR', 17, clocks_text),
    ('fps', 7, lambda r: '%.1f' % r['fps_avg']),
    ('ms avg', 7, lambda r: '%.2f' % r['ms_avg']),
    ('p95', 6, lambda r: '%.2f' % r['ms_p95']),
    ('p99', 6, lambda r: '%.2f' % r['ms_p99']),
    ('max', 6, lambda r: '%.1f' % r['ms_max']),
    ('bound', 6, lambda r: r['bound']),
    ('tick us', 8, lambda r: '%.0f' % r['tick_us_avg']),
    ('tick/s', 7, lambda r: '%.1f' % r['tick_rate']),
]


def report(rows, target, headroom, top, battery):
    frame_ms = 1000.0 / target
    ok = [r for r in rows if r['status'] == 'ok']
    bad = [r for r in rows if r['status'] != 'ok']
    print('bench.csv: %d runs, %d measured, %d not (%s)\n' % (
        len(rows), len(ok), len(bad), ', '.join(sorted({r['status'] for r in bad})) or 'none'))
    msaas = sorted({r['msaa'] for r in rows}, reverse=True)
    for msaa in msaas:
        mine = [r for r in ok if r['msaa'] == msaa]
        print('=' * 78)
        print('%s: %d measured runs' % (MSAA_NAMES.get(msaa, '%dx' % msaa), len(mine)))
        print('=' * 78)
        if not mine:
            print('  no measured run\n')
            continue
        best = max(mine, key=lambda r: r['fps_avg'])
        table([best], 'Fastest run (highest average fps):', FIELDS)
        passing = sorted((r for r in mine if holds(r, frame_ms, headroom)), key=lambda r: (cost(r), r['req_arm'], r['req_gpu']))
        table(passing[:top], 'Cheapest clock sets that hold %d fps with %d%% headroom (p99 <= %.2f ms, simulation on time; %d of %d runs hold it):' % (
            target, round(headroom * 100), frame_ms * (1.0 - headroom), len(passing), len(mine)), FIELDS)
        if not passing:
            nearest = sorted(mine, key=lambda r: r['ms_p99'])[:3]
            table(nearest, 'No run holds it. The three with the lowest p99:', FIELDS)
        # how much each clock matters: the others at their highest value that was swept
        tops = {c: max(r['req_' + c] for r in mine) for c in CLOCKS}
        print('Sensitivity (the other three clocks at their highest swept value; fps average, p99 ms):')
        for c in CLOCKS:
            others = [o for o in CLOCKS if o != c]
            line = defaultdict(list)
            for r in mine:
                if all(r['req_' + o] == tops[o] for o in others):
                    line[r['req_' + c]].append(r)
            if not line:
                continue
            cells = []
            for value in sorted(line, reverse=True):
                r = line[value][0]
                cells.append('%d: %.0f fps, %.1f ms' % (value, r['fps_avg'], r['ms_p99']))
            print('  %-4s %s' % (c.upper(), ' | '.join(cells)))
        print()
        if battery:
            low = sorted((r for r in mine if holds(r, 1000.0 / battery, headroom)), key=lambda r: (cost(r), r['req_arm'], r['req_gpu']))
            table(low[:top], 'Cheapest clock sets that hold %d fps with %d%% headroom (the battery saver question):' % (battery, round(headroom * 100)), FIELDS)
    # memory and heat over the whole sweep
    if ok:
        print('Over all measured runs: lowest CDRAM free %d KiB, lowest user RAM free %d KiB, lowest phycont free %d KiB;'
              ' battery temperature raw %d..%d, battery %d%% -> %d%%; audio late gaps in a run: up to %d.' % (
                  min(r['cdram_free_kb_min'] for r in ok), min(r['user_free_kb_min'] for r in ok), min(r['phycont_free_kb_min'] for r in ok),
                  min(r['batt_temp_raw'] for r in ok), max(r['batt_temp_raw'] for r in ok), ok[0]['batt_pct'], ok[-1]['batt_pct'],
                  max(r['audio_late_gaps'] for r in ok)))
    mismatches = [r for r in rows if any(r['req_' + c] != r['rb_' + c] for c in CLOCKS) and r['status'] == 'ok']
    if mismatches:
        print('WARNING: %d measured runs whose read-back clocks differ from the request: runs %s' % (
            len(mismatches), ', '.join(str(r['run']) for r in mismatches[:20])))


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[1])
    parser.add_argument('csv', help='bench.csv from ux0:data/DAVG00087/')
    parser.add_argument('--target', type=float, default=60.0, help='frame rate to hold (default 60)')
    parser.add_argument('--headroom', type=float, default=0.20, help='margin to keep, 0.20 = 20%% (plan section 3)')
    parser.add_argument('--top', type=int, default=10, help='rows per table')
    parser.add_argument('--battery', type=float, default=30.0, help='also list what holds this fps (the Battery saver question); 0 = skip')
    args = parser.parse_args(argv)
    rows = load(args.csv)
    if not rows:
        print('no runs in %s' % args.csv, file=sys.stderr)
        return 1
    report(rows, args.target, args.headroom, args.top, args.battery)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
