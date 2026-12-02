#!/usr/bin/env python3
"""SNR of every ``pcm`` entry against ffmpeg's own conversion (test tool, not part of the build).

    python3 tests/audio_report.py [--jobs N] [--json out.json]

For each short sound the pipeline converts, ffmpeg decodes the same Ogg file and does the same job
itself (``-af pan=mono|c0=0.5*c0+0.5*c1`` for a 3D use, ``-ar 44100`` through swresample's default
resampler), to 32-bit float. The entry, scaled back by 1/32768, is compared with that:

    SNR = 10 log10( sum(ref^2) / sum((ref - entry)^2) )          over all samples and channels

The reference is clipped to the int16 range first (Vorbis decoders overshoot full scale, and int16
cannot hold that: ffmpeg's own float output exceeds +-1 in a few sounds). ``limit`` is the SNR of
the same reference merely rounded to int16: the best any int16 entry can reach, so an entry close
to its limit is as good as storage allows.

This measures *our* resampler, downmix and int16 quantiser against an independent implementation;
it is not a second implementation in the pipeline (D-015). The two filters differ on purpose
(ffmpeg: cut-off 0.97 of Nyquist, 32 taps; ours: stopband begins at Nyquist, 128 taps), so a
resampled entry cannot reach the int16 limit; an entry that is only quantised (44.1 kHz source)
shows the int16 noise floor of that sound, which is lower for quiet sounds.
"""
import argparse
import array
import json
import math
import os
import statistics
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from assets import audio, cli, plan  # noqa: E402

BASE = ['ffmpeg', '-nostdin', '-hide_banner', '-loglevel', 'error', '-fflags', '+bitexact',
        '-flags:a', '+bitexact']


def ffmpeg_reference(source, use, channels):
    """The sound as ffmpeg alone converts it: float samples at 44.1 kHz, interleaved."""
    cmd = BASE + ['-i', str(source), '-map', '0:a:0']
    if use == '3d' and channels == 2:
        cmd += ['-af', 'pan=mono|c0=0.5*c0+0.5*c1']
    cmd += ['-ar', str(audio.OUT_RATE), '-f', 'f32le', '-acodec', 'pcm_f32le', '-']
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if res.returncode or res.stderr:
        raise RuntimeError(f'{source}: {res.stderr.decode(errors="replace")}')
    out = array.array('f')
    out.frombytes(res.stdout)
    if sys.byteorder == 'big':
        out.byteswap()
    return [min(max(v, -1.0), 32767.0 / 32768.0) for v in out]


def snr_db(ref, ours):
    """SNR in dB of ``ours`` against ``ref`` (equal-length float lists)."""
    sig = math.fsum(r * r for r in ref)
    err = math.fsum((r - o) * (r - o) for r, o in zip(ref, ours))
    if err == 0:
        return math.inf
    if sig == 0:
        return -math.inf
    return 10.0 * math.log10(sig / err)


def measure(job):
    """Convert one source file like the pipeline and measure each pcm entry (worker)."""
    rows = []
    for e in audio.convert_file(job):
        if e['type'] != 'pcm':
            continue
        head, ints = audio.parse_pcm(e['data'])
        ref = ffmpeg_reference(job[0], e['use'], head['source_channels'])
        ours = [v / 32768.0 for v in ints]
        floor = [round(v * 32768.0) / 32768.0 for v in ref]
        n = min(len(ref), len(ours))
        rows.append({'path': e['path'], 'use': e['use'], 'source_rate': head['source_rate'],
                     'source_channels': head['source_channels'], 'channels': head['channels'],
                     'frames': head['frames'], 'ffmpeg_frames': len(ref) // head['channels'],
                     'snr_db': snr_db(ref[:n], ours[:n]), 'limit_db': snr_db(ref, floor),
                     'clipped': e['clipped']})
    return rows


def measure_all(jobs=None, game_dir=plan.GAME_DIR, overlay_dir=plan.OVERLAY_DIR):
    items, report = plan.build_plan(game_dir, overlay_dir)
    todo = [it for it in items if plan.pack_type(it.path) == 'ogg']
    work = [cli._sound_job(it, report) for it in todo]
    jobs = jobs or os.cpu_count() or 1
    if jobs > 1:
        with ProcessPoolExecutor(max_workers=min(jobs, len(work))) as pool:
            results = list(pool.map(measure, work, chunksize=1))
    else:
        results = [measure(w) for w in work]
    rows = []
    for it, rs in zip(todo, results):
        for r in rs:
            rows.append(dict(r, pack=it.pack))
    return rows


def summarize(rows):
    """(worst five, median, mean) of the SNR; lossless (infinite) counts as 200 dB."""
    vals = sorted(((min(r['snr_db'], 200.0), r) for r in rows), key=lambda t: t[0])
    nums = [v for v, _ in vals]
    return vals[:5], statistics.median(nums), statistics.mean(nums)


def format_report(rows):
    lines = [f"{'pack':4} {'entry':44} {'src':>9} {'out':>3} {'frames':>8} {'ffmpeg':>8} "
             f"{'SNR dB':>8} {'limit':>7} {'clip':>5}"]
    for r in sorted(rows, key=lambda r: (r['snr_db'], r['path'])):
        lines.append(f"{r['pack']:4} {r['path']:44} "
                     f"{str(r['source_channels']) + 'x' + format(r['source_rate'] / 1000, 'g') + 'k':>9} "
                     f"{r['channels']:3d} {r['frames']:8d} {r['ffmpeg_frames']:8d} "
                     f"{r['snr_db']:8.2f} {min(r['limit_db'], 999):7.2f} {r['clipped']:5d}")
    worst, median, mean = summarize(rows)
    lines += ['', f'{len(rows)} pcm entries; median SNR {median:.2f} dB, mean {mean:.2f} dB',
              'worst 5: ' + ', '.join(f"{r['pack']}:{r['path']} {v:.2f}" for v, r in worst)]
    resampled = [r for r in rows if r['source_rate'] != audio.OUT_RATE]
    if resampled:
        w, m, a = summarize(resampled)
        lines.append(f'resampled only ({len(resampled)} entries): median {m:.2f} dB, '
                     f'mean {a:.2f} dB, worst {w[0][0]:.2f} dB')
    return '\n'.join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1)
    ap.add_argument('--json', type=Path)
    args = ap.parse_args()
    rows = measure_all(args.jobs)
    print(format_report(rows))
    if args.json:
        args.json.write_text(json.dumps(rows, indent=1) + '\n')


if __name__ == '__main__':
    main()
