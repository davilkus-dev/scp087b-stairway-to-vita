"""Command line: ``python3 tools/assets build|verify|list``."""
import argparse
import os
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from . import manifest as mf, pack, paths, plan, textures

ROOT = plan.ROOT
DEFAULT_OUT = ROOT / 'build/assets'


def _texture_job(item, report):
    """Picklable job for ``textures.convert_file``: every distinct use of one source image."""
    found = report['uses'].get(item.original)
    if not found:
        raise ValueError(f'{item.original}: shipped image, but game.bb and the loaded models '
                         'never load it as a texture or image')
    wanted = set()
    for u in found:
        size = report['screen_images'].get(item.original) if u.kind == 'image' else None
        wanted.add((u.kind, u.flags, size))
    wanted = sorted(wanted, key=lambda w: (w[0], w[1], w[2] or (0, 0)))
    return str(item.source), item.path, wanted


def _convert_textures(items, report, jobs):
    """Convert all JPG/PNG items. Returns {(pack, source path): [entry dict]}; output does
    not depend on ``jobs``."""
    todo = [it for it in items if plan.pack_type(it.path) == 'texture']
    work = [_texture_job(it, report) for it in todo]
    if jobs > 1 and len(work) > 1:
        with ProcessPoolExecutor(max_workers=min(jobs, len(work))) as pool:
            results = list(pool.map(textures.convert_file, work, chunksize=1))
    else:
        results = [textures.convert_file(w) for w in work]
    return {(it.pack, it.path): r for it, r in zip(todo, results)}


def build(game_dir, overlay_dir, out_dir, jobs=1):
    """Write the four packs and manifest.json into out_dir. Returns the manifest dict.

    ``jobs`` is the number of converter processes; it never changes the output bytes.
    """
    items, report = plan.build_plan(game_dir, overlay_dir)
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    converted = _convert_textures(items, report, jobs)
    records = []
    for name in pack.PACK_NAMES:
        packed = []
        meta = {}
        for it in (i for i in items if i.pack == name):
            data = it.source.read_bytes()
            digest = mf.sha256(data)
            if (name, it.path) in converted:
                for e in converted[(name, it.path)]:
                    packed.append((e['path'], pack.TYPE_TEXTURE, e['data'], len(data),
                                   e['width'], e['height']))
                    wheres = sorted({u.where for u in report['uses'][it.original]
                                     if u.kind == e['kind'] and
                                     (e['kind'] == 'image' or u.flags == e['flags'])})
                    meta[e['path']] = (it, digest, {
                        'kind': e['kind'], 'width': e['width'], 'height': e['height'],
                        'format': textures.FORMAT_NAMES[e['format']], 'mips': e['mips'],
                        'flags': e['flags'], 'source_width': e['source_width'],
                        'source_height': e['source_height'], 'uses': wheres})
                continue
            typ = pack.TYPE_OGG if plan.pack_type(it.path) == 'ogg' else pack.TYPE_RAW
            packed.append((it.path, typ, data, len(data)))
            meta[it.path] = (it, digest, {})
        placed = pack.write_pack(out_dir / f'{name}.pak', name, packed)
        for e in placed:
            it, digest, extra = meta[e['path']]
            records.append({'pack': name, 'path': e['path'], 'original': it.original,
                            'overlay': it.overlay, 'type': e['type'], 'size': e['size'],
                            'source_size': e['source_size'], 'source_sha256': digest,
                            'crc32': e['crc32'], 'offset': e['offset'], 'extra': extra})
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
        ext = e['format'] if e['type'] == 'texture' else e['path'].rsplit('.', 1)[-1]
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
    b.add_argument('--jobs', type=int, default=os.cpu_count() or 1,
                   help='converter processes (default: CPU count; output does not depend on it)')
    v = sub.add_parser('verify', help='re-read the packs and check them against manifest.json')
    v.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = ap.parse_args(argv)
    if args.cmd == 'build':
        if not (args.game / 'source').is_dir():
            print(f'[ERROR] {args.game}/source not found', file=sys.stderr)
            return 1
        t0 = time.time()
        m = build(args.game, args.overlay, args.out, args.jobs)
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
