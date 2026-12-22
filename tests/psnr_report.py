#!/usr/bin/env python3
"""PSNR of every converted texture against its source pixels (test tool, not part of the build).

    python3 tests/psnr_report.py [--jobs N] [--json out.json]

Each JPG/PNG the pipeline ships is converted exactly like ``build.sh`` will, level 0 is decoded
again with the independent test decoder (``dxt_decode.py``) and compared with the pixels that
went into the compressor. That reference is the source file after the alpha rules and the
resize (power-of-two stretch, D-118 shrink, screen-size shrink), so the figure isolates the
loss of the DXT step. For entries that are not resized the reference equals the decoded source
file (checked by test_textures.py). RGB is compared on the visible pixels (see
``dxt_decode.psnr_rgba``); DXT5 and DXT1A entries also get an alpha PSNR.
"""
import argparse
import json
import os
import statistics
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, dxt, normal_maps, plan, port_images, textures, uses  # noqa: E402
import dxt_decode  # noqa: E402


def measure(job):
    """Convert one source file and measure each resulting entry (worker function)."""
    source, base, wanted = job
    decoded = textures.decode(source)
    rows = []
    for res in textures.convert_file(job):
        head, body = textures.parse_entry(res['data'])
        fmt = dxt.FORMAT_NAMES[head['format']]
        w, h = res['width'], res['height']
        if res['kind'] == 'texture':
            ref, rw, rh = textures.prepare_texture(decoded, head['flags'])
        else:
            ref, rw, rh = textures.prepare_image(textures.cover_prompt(decoded, base), (w, h),
                                                 bool(head['flags'] & uses.TEX_MASK))
        assert (rw, rh) == (w, h)
        level0 = dxt_decode.decode_level(body[:dxt.level_size(w, h, head['format'])], w, h, fmt)
        rgb, alpha = dxt_decode.psnr_rgba(ref, level0, fmt)
        rows.append({'path': res['path'], 'kind': res['kind'], 'format': fmt,
                     'width': w, 'height': h, 'rgb_psnr': rgb, 'alpha_psnr': alpha})
    return rows


def measure_all(jobs=None, game_dir=plan.GAME_DIR, overlay_dir=plan.OVERLAY_DIR):
    items, report = plan.build_plan(game_dir, overlay_dir)
    # M6 step 6.6: pictures made for the port (port_images.py) are not conversions of a file: tests/test_port_images.py checks them
    # ... and the normal maps of OB-002 are not stored as the picture (x in alpha, y in green): tests/test_bump.py checks them
    todo = [it for it in items if plan.pack_type(it.path) == 'texture' and it.path not in port_images.PORT_IMAGES
            and it.path not in normal_maps.NORMAL_MAPS]
    work = [cli._texture_job(it, report) for it in todo]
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
    """(worst five, median, mean, minimum) of the RGB PSNR; infinite values (lossless) count as
    100 dB for the statistics."""
    vals = sorted(((min(r['rgb_psnr'], 100.0), r) for r in rows), key=lambda t: t[0])
    nums = [v for v, _ in vals]
    return [(v, r) for v, r in vals[:5]], statistics.median(nums), statistics.mean(nums), nums[0]


def format_report(rows):
    lines = [f"{'pack':4} {'entry':42} {'format':6} {'size':>9} {'RGB dB':>8} {'alpha dB':>9}"]
    for r in sorted(rows, key=lambda r: (r['rgb_psnr'], r['path'])):
        a = r['alpha_psnr']
        lines.append(f"{r['pack']:4} {r['path']:42} {r['format']:6} "
                     f"{str(r['width']) + 'x' + str(r['height']):>9} {r['rgb_psnr']:8.2f} "
                     f"{'-' if a is None else format(a, '9.2f'):>9}")
    worst, median, mean, low = summarize(rows)
    lines.append('')
    lines.append(f'{len(rows)} entries; median RGB PSNR {median:.2f} dB, mean {mean:.2f} dB')
    lines.append('worst 5: ' + ', '.join(f"{r['pack']}:{r['path']} {v:.2f}" for v, r in worst))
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
