#!/usr/bin/env python3
"""Check and tabulate every mesh entry of a finished build (test tool, never part of the build).

    python3 tools/assets build                # writes build/assets
    python3 tests/mesh_report.py [--out build/assets]

Re-reads the packs, runs the independent reader (tests/mesh_reader.py) on each ``mesh`` entry
with the real texture entries of all packs as the link targets, cross-checks the pack TOC and
``manifest.json``, and prints one row per mesh plus totals. Exit code 1 on any problem.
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


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, default=ROOT / 'build/assets')
    args = ap.parse_args(argv)
    manifest = json.loads((args.out / 'manifest.json').read_text(encoding='ascii'))
    by_manifest = {(e['pack'], e['path']): e for e in manifest['entries']}
    texture_entries, meshes = set(), []
    for name in pack.PACK_NAMES:
        _, entries = pack.read_pack(args.out / f'{name}.pak')
        for e in entries:
            if e['type'] == pack.TYPE_TEXTURE:
                texture_entries.add(e['path'])
            elif e['type'] == pack.TYPE_MESH:
                meshes.append((name, e))
    problems, rows = [], []
    for name, e in meshes:
        rec = by_manifest[(name, e['path'])]
        try:
            m = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), texture_entries)
        except mesh_reader.MeshFormatError as exc:
            problems.append(f"{e['path']}: {exc}")
            continue
        got = (m['vertices'], m['triangles'], len(m['surfaces']), len(m['nodes']), e['size'])
        want = (rec['vertices'], rec['triangles'], rec['surfaces'], rec['nodes'], rec['size'])
        if got != want:
            problems.append(f"{e['path']}: manifest {want} != entry {got}")
        names = sorted({t[1] for s in m['surfaces'] for t in s['textures']})
        if names != rec['textures']:
            problems.append(f"{e['path']}: manifest textures {rec['textures']} != entry {names}")
        rows.append((e['path'], rec['load'], len(m['nodes']), len(m['surfaces']), m['vertices'],
                     m['triangles'], '+'.join(rec['vertex_attrs']), len(names), e['size'],
                     max((len(s['positions']) for s in m['surfaces']), default=0)))
    print(f"{'entry':32} {'load':12} {'nodes':>5} {'surf':>4} {'verts':>6} {'tris':>6} "
          f"{'attrs':14} {'tex':>3} {'bytes':>8} {'max surf verts':>14}")
    for r in rows:
        print(f'{r[0]:32} {r[1]:12} {r[2]:5d} {r[3]:4d} {r[4]:6d} {r[5]:6d} {r[6]:14} {r[7]:3d} '
              f'{r[8]:8d} {r[9]:14d}')
    tv, tt, ts = sum(r[4] for r in rows), sum(r[5] for r in rows), sum(r[8] for r in rows)
    print(f'\n{len(rows)} meshes: {tv} vertices, {tt} triangles, {ts} bytes ({ts / 2**20:.3f} MiB '
          f'stored); largest surface {max(r[9] for r in rows)} vertices; '
          f'largest mesh {max(r[4] for r in rows)} vertices ({max(rows, key=lambda r: r[4])[0]})')
    print(f'{len(texture_entries)} texture entries in the packs')
    for p in problems:
        print('[ERROR]', p, file=sys.stderr)
    if not rows:
        print('[ERROR] no mesh entries found', file=sys.stderr)
        return 1
    if not problems:
        print('[OK] every mesh entry passes the independent reader')
    return 1 if problems or not rows else 0


if __name__ == '__main__':
    sys.exit(main())
