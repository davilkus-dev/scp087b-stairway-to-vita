"""Command line: ``python3 tools/assets build|verify|list``."""
import argparse
import sys
import time
from pathlib import Path

from . import manifest as mf, pack, paths, plan

ROOT = plan.ROOT
DEFAULT_OUT = ROOT / 'build/assets'


def build(game_dir, overlay_dir, out_dir):
    """Write the four packs and manifest.json into out_dir. Returns the manifest dict."""
    items, report = plan.build_plan(game_dir, overlay_dir)
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    records = []
    for name in pack.PACK_NAMES:
        packed = []
        meta = {}
        for it in (i for i in items if i.pack == name):
            data = it.source.read_bytes()
            typ = pack.TYPE_OGG if plan.pack_type(it.path) == 'ogg' else pack.TYPE_RAW
            packed.append((it.path, typ, data, len(data)))
            meta[it.path] = (it, mf.sha256(data))
        placed = pack.write_pack(out_dir / f'{name}.pak', name, packed)
        for e in placed:
            it, digest = meta[e['path']]
            records.append({'pack': name, 'path': e['path'], 'original': it.original,
                            'overlay': it.overlay, 'type': e['type'], 'size': e['size'],
                            'source_size': e['source_size'], 'source_sha256': digest,
                            'crc32': e['crc32'], 'offset': e['offset']})
    manifest = mf.build_manifest(records, report)
    (out_dir / 'manifest.json').write_text(mf.dumps(manifest), encoding='ascii')
    return manifest


def verify(out_dir):
    """Re-read every pack and check it against manifest.json. Returns a list of problems."""
    import json
    out_dir = Path(out_dir)
    manifest = json.loads((out_dir / 'manifest.json').read_text(encoding='ascii'))
    problems, seen = [], set()
    for name in pack.PACK_NAMES:
        try:
            pname, entries = pack.read_pack(out_dir / f'{name}.pak')
        except (OSError, pack.PackError) as exc:
            problems.append(f'{name}.pak: {exc}')
            continue
        if pname != name:
            problems.append(f'{name}.pak: wrong pack id {pname}')
        for e in entries:
            seen.add((name, e['path']))
    want = {(e['pack'], e['path']) for e in manifest['entries']}
    problems += [f'in manifest, not in pack: {p}' for p in sorted(want - seen)]
    problems += [f'in pack, not in manifest: {p}' for p in sorted(seen - want)]
    return problems


def summary(manifest, out_dir):
    rows = {}
    for e in manifest['entries']:
        r = rows.setdefault(e['pack'], {})
        ext = e['path'].rsplit('.', 1)[-1]
        c = r.setdefault(ext, [0, 0])
        c[0] += 1
        c[1] += e['size']
    lines = []
    for name in pack.PACK_NAMES:
        r = rows.get(name, {})
        n = sum(c[0] for c in r.values())
        total = (Path(out_dir) / f'{name}.pak').stat().st_size
        lines.append(f'{name}.pak  {n:4d} entries  {total / 2**20:8.2f} MiB   ' +
                     ', '.join(f'{k}={v[0]}' for k, v in sorted(r.items())))
    return '\n'.join(lines)


def main(argv=None):
    ap = argparse.ArgumentParser(prog='assets', description=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    b = sub.add_parser('build', help='convert and pack into --out')
    b.add_argument('--game', type=Path, default=plan.GAME_DIR)
    b.add_argument('--overlay', type=Path, default=plan.OVERLAY_DIR)
    b.add_argument('--out', type=Path, default=DEFAULT_OUT)
    v = sub.add_parser('verify', help='re-read the packs and check them against manifest.json')
    v.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = ap.parse_args(argv)
    if args.cmd == 'build':
        if not (args.game / 'source').is_dir():
            print(f'[ERROR] {args.game}/source not found', file=sys.stderr)
            return 1
        t0 = time.time()
        m = build(args.game, args.overlay, args.out)
        print(summary(m, args.out))
        print(f"missing (stay absent): {', '.join(m['missing']) or '-'}")
        print(f'[OK] {len(m["entries"])} entries -> {args.out} in {time.time() - t0:.1f} s')
        return 0
    problems = verify(args.out)
    for p in problems:
        print('[ERROR]', p, file=sys.stderr)
    if not problems:
        print('[OK] packs match manifest')
    return 1 if problems else 0
