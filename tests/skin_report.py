#!/usr/bin/env python3
"""Check and tabulate the skinned mesh of a finished build (test tool, never part of the build).

    python3 tools/assets build                      # writes build/assets
    python3 tests/skin_report.py [--out build/assets] [--frames 0 7.5 40 250]

Re-reads ``game.pak``, runs the independent reader (tests/mesh_reader.py) on every ``.h`` mesh
entry that has a skin section, cross-checks the numbers with ``manifest.json``, and prints the
counts, the key frames that exist in the ranges ``game.bb`` animates, and the bounding box of
the skinned vertices at the given frames, posed with tests/skin_pose.py (the documented Blitz
sampling and skinning rules, doubles, model units, entity scale 1). Exit code 1 on any problem.
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import pack  # noqa: E402
import mesh_reader  # noqa: E402
import skin_pose  # noqa: E402

RANGES = ((0, 14), (32, 44), (88, 94), (205, 299), (206, 250))     # game.bb:1968-1971, 3397, 3607


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, default=ROOT / 'build/assets')
    ap.add_argument('--frames', type=float, nargs='+', default=[0.0, 7.5, 40.0, 250.0])
    args = ap.parse_args(argv)
    manifest = json.loads((args.out / 'manifest.json').read_text(encoding='ascii'))
    by_manifest = {(e['pack'], e['path']): e for e in manifest['entries']}
    _, entries = pack.read_pack(args.out / 'game.pak')
    problems, found = [], 0
    for e in entries:
        if e['type'] != pack.TYPE_MESH:
            continue
        m = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), None)
        if not m['skin']:
            continue
        found += 1
        rec = by_manifest[('game', e['path'])]
        sk, ms = m['skin'], rec['skin']
        counts = {k: sum(len(o[k]) for o in sk['objects']) for k in ('pos', 'scl', 'rot')}
        if counts != ms['key_counts'] or sk['frames'] != ms['frames']:
            problems.append(f"{e['path']}: manifest {ms['key_counts']} / {ms['frames']} frames "
                            f'!= entry {counts} / {sk["frames"]}')
        if (len(m['nodes']), m['vertices'], m['triangles'], e['size']) != (
                rec['nodes'], rec['vertices'], rec['triangles'], rec['size']):
            problems.append(f"{e['path']}: manifest counts differ from the entry")
        s = m['surfaces']
        hist = {}
        for surf in s:
            for b4 in surf['bones']:
                n = sum(1 for b in b4 if b != 255)
                hist[n] = hist.get(n, 0) + 1
        print(f"{e['path']}: {len(m['nodes'])} nodes, {sk['count'] - 1} bones "
              f"(+ the mesh object), {len(s)} surfaces, {m['vertices']} vertices, "
              f"{m['triangles']} triangles, {e['size']} bytes stored")
        print(f"  vertices by number of bones kept: {dict(sorted(hist.items()))}; "
              f"in the file more than 4: {ms['vertices_over_4_influences']}, "
              f"losing influences: {ms['vertices_losing_influences']}")
        print(f"  key counts {counts}, ANIM flags {sk['anim_flags']} frames {sk['frames']} "
              f"fps {sk['fps']}, keys replaced by a later KEYS chunk: {ms['keys_overwritten']}")
        frames = sorted({f for o in sk['objects'] for k in ('pos', 'scl', 'rot')
                         for f, _ in o[k]})
        print(f'  key frames: {frames[0]}..{frames[-1]} ({len(frames)} distinct)')
        for lo, hi in RANGES:
            inside = [f for f in frames if lo <= f <= hi]
            print(f'  range {lo:3d}-{hi:3d}: {len(inside):3d} key frames'
                  + (f' ({inside[0]}..{inside[-1]})' if inside else ' (none)'))
        print('  bounding box of the skinned vertices:')
        for t in args.frames:
            lo, hi = skin_pose.bbox(skin_pose.skin_vertices(m, t))
            print(f'    frame {t:6.1f}  min ({lo[0]:9.4f} {lo[1]:9.4f} {lo[2]:9.4f})  '
                  f'max ({hi[0]:9.4f} {hi[1]:9.4f} {hi[2]:9.4f})')
    if not found:
        problems.append('no skinned mesh entry found')
    for p in problems:
        print('[ERROR]', p, file=sys.stderr)
    if not problems:
        print('[OK] skinned entries pass the independent reader and match the manifest')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
