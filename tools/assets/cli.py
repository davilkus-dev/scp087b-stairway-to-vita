"""Command line: ``python3 tools/assets build|verify|sounds``."""
import argparse
import os
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from . import audio, cache, fonts, manifest as mf, mesh, music_streams, normal_maps, pack, paths, plan, port_images, port_sounds, port_streams, textures

ROOT = plan.ROOT
DEFAULT_OUT = ROOT / 'build/assets'


def _texture_job(item, report):
    """Picklable job for ``textures.convert_file``: every distinct use of one source image."""
    if item.path in normal_maps.NORMAL_MAPS:   # OB-002: the original never loads it
        return str(item.source), item.path, [('normalmap', 0, None)]
    if item.path in port_images.PORT_IMAGES:   # M6 step 6.6: made for the port, not loaded by game.bb
        return str(item.source), item.path, [('port', 0, None)]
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


def _sound_job(item, report):
    """Picklable job for ``audio.convert_file``: every distinct use of one sound file."""
    found = report['sound_uses'].get(item.original)
    if not found:
        raise ValueError(f'{item.original}: shipped sound, but game.bb never loads it with '
                         'LoadSound or Load3DSound')
    return str(item.source), item.path, sorted({u.mode for u in found}), item.pack


def _convert_sounds(items, report, jobs):
    """Convert all Ogg items. Returns {(pack, path): [entry dict]}; output does not depend on
    ``jobs``. Needs ffmpeg: no fallback (D-015)."""
    todo = [it for it in items if plan.pack_type(it.path) == 'ogg']
    if not todo:
        return {}
    audio.ffmpeg_info()                    # stop early, with a clear message, if it is missing
    work = [_sound_job(it, report) for it in todo]
    if jobs > 1 and len(work) > 1:
        with ProcessPoolExecutor(max_workers=min(jobs, len(work))) as pool:
            results = list(pool.map(audio.convert_file, work, chunksize=1))
    else:
        results = [audio.convert_file(w) for w in work]
    return {(it.pack, it.path): r for it, r in zip(todo, results)}


def _mesh_jobs(item, report, texture_entries, disk_files):
    """Picklable jobs for ``mesh.convert_file``: one per load command the code uses on the file."""
    found = report['mesh_uses'].get(item.original)
    if not found:
        raise ValueError(f'{item.original}: shipped model, but game.bb never loads it with '
                         'LoadMesh or LoadAnimMesh')
    return [(str(item.source), item.original, mode, texture_entries, disk_files)
            for mode in sorted({u.mode for u in found})]


def _font_job(item, report):
    """Picklable job for ``fonts.convert_file``: every LoadFont height the game uses on one font
    file, with the characters to bake (derived from game.bb)."""
    found = report['font_uses'].get(item.path) or report['port_font_uses'].get(item.path)
    if not found:
        raise ValueError(f'{item.original}: shipped font, but game.bb never loads it with '
                         'LoadFont (at a size that is baked)')
    chars = ''.join(fonts.char_set(item.path, report['font_chars']))
    return str(item.source), item.path, [(s, chars) for s in sorted({u.size for u in found})]


def _convert_fonts(items, report, jobs):
    """Convert all fonts. Returns {(pack, path): [result dict per size]}; output does not
    depend on ``jobs``."""
    todo = [it for it in items if plan.pack_type(it.path) == 'font']
    work = [_font_job(it, report) for it in todo]
    if jobs > 1 and len(work) > 1:
        with ProcessPoolExecutor(max_workers=min(jobs, len(work))) as pool:
            results = list(pool.map(fonts.convert_file, work, chunksize=1))
    else:
        results = [fonts.convert_file(w) for w in work]
    return {(it.pack, it.path): r for it, r in zip(todo, results)}


def _media_files(game_dir):
    """Normalised paths of every media file in the game folder: what a model's texture lookup can
    find (a texture file that is not here has no frames in Blitz, cachedtexture.cpp:30-41)."""
    game_dir = Path(game_dir)
    return sorted(paths.normalise(p.relative_to(game_dir).as_posix())
                  for p in game_dir.rglob('*') if p.is_file() and
                  p.relative_to(game_dir).parts[0].upper() in ('GFX', 'SFX'))


def _convert_meshes(items, report, texture_entries, jobs, disk_files):
    """Convert all static models. Returns {(pack, path): [result dict]}; output does not depend
    on ``jobs``. ``texture_entries``: every packed texture entry name (a model naming a texture
    that has no entry stops the build)."""
    todo = [it for it in items if plan.pack_type(it.path) == 'mesh']
    names = sorted(texture_entries)
    work = [_mesh_jobs(it, report, names, disk_files) for it in todo]
    flat = [j for w in work for j in w]
    if jobs > 1 and len(flat) > 1:
        with ProcessPoolExecutor(max_workers=min(jobs, len(flat))) as pool:
            results = list(pool.map(mesh.convert_file, flat, chunksize=1))
    else:
        results = [mesh.convert_file(j) for j in flat]
    out, pos = {}, 0
    for it, w in zip(todo, work):
        out[(it.pack, it.path)] = results[pos:pos + len(w)]
        pos += len(w)
    return out


def build(game_dir, overlay_dir, out_dir, jobs=1, versions=None, cache_key=None):
    """Write the four packs and manifest.json into out_dir. Returns the manifest dict.

    ``jobs`` is the number of converter processes; it never changes the output bytes.
    ``versions`` and ``cache_key`` (``cache.compute_key``'s (key, input file count)): the tool
    versions and cache key of the inputs, if the caller has already made them for
    ``cache.stale_reason``; otherwise they are made here. The cache record
    in the manifest is written last: a build that stops half way leaves no manifest, so it can
    never be mistaken for a finished one.
    """
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / 'manifest.json').unlink(missing_ok=True)
    if versions is None:
        versions = mf.tool_versions()
    if cache_key is None:
        cache_key = cache.compute_key(game_dir, overlay_dir, versions)
    items, report = plan.build_plan(game_dir, overlay_dir)
    converted = _convert_textures(items, report, jobs)
    sounds = _convert_sounds(items, report, jobs)
    fonts_done = _convert_fonts(items, report, jobs)
    texture_entries = {e['path'] for entries in converted.values() for e in entries}
    meshes = _convert_meshes(items, report, texture_entries, jobs, _media_files(game_dir))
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
                    if it.path in normal_maps.NORMAL_MAPS:
                        wheres = [normal_maps.NORMAL_MAPS[it.path]]
                    elif it.path in port_images.PORT_IMAGES:
                        wheres = [port_images.PORT_IMAGES[it.path].what]
                    else:
                        wheres = sorted({u.where for u in report['uses'][it.original]
                                         if u.kind == e['kind'] and
                                         (e['kind'] == 'image' or u.flags == e['flags'])})
                    meta[e['path']] = (it, digest, {
                        'kind': e['kind'], 'width': e['width'], 'height': e['height'],
                        'format': textures.FORMAT_NAMES[e['format']], 'mips': e['mips'],
                        'flags': e['flags'], 'source_width': e['source_width'],
                        'source_height': e['source_height'], 'uses': wheres})
                continue
            if (name, it.path) in sounds:
                for e in sounds[(name, it.path)]:
                    typ = {'pcm': pack.TYPE_PCM, 'ogg': pack.TYPE_OGG,
                           'ogg_stream': pack.TYPE_OGG_STREAM}[e['type']]
                    if typ == pack.TYPE_OGG_STREAM:   # D-176: meta0 / meta1 = sample rate / channels, as the menu stream's
                        packed.append((e['path'], typ, e['data'], len(data), e['sample_rate'], e['channels']))
                    else:
                        packed.append((e['path'], typ, e['data'], len(data), e['frames'],
                                       e['sample_rate']))
                    wheres = sorted(u.where for u in report['sound_uses'][it.original]
                                    if u.mode == e['use'])
                    meta[e['path']] = (it, digest, {
                        'kind': 'sound', 'use': e['use'], 'group': e['group'],
                        'channels': e['channels'], 'sample_rate': e['sample_rate'],
                        'frames': e['frames'], 'duration': round(e['frames'] / e['sample_rate'], 6),
                        'source_channels': e['source_channels'],
                        'source_rate': e['source_rate'], 'source_frames': e['source_frames'],
                        'clipped': e['clipped'], 'uses': wheres,
                        **({'replacement': port_sounds.PORT_SOUNDS[it.path].what} if it.path in port_sounds.PORT_SOUNDS else {})})
                continue
            if (name, it.path) in fonts_done:
                for e in fonts_done[(name, it.path)]:
                    packed.append((e['path'], pack.TYPE_FONT, e['data'], len(data),
                                   e['width'], e['height']))
                    meta[e['path']] = (it, digest, {
                        'kind': 'font', **e['stats'],
                        'uses': sorted(u.where for u in (report['font_uses'].get(it.path) or
                                                         report['port_font_uses'][it.path])
                                       if u.size == e['size']),
                        **({'substitute': report['substituted'][paths.blitz_path(it.original)]}
                           if paths.blitz_path(it.original) in report['substituted'] else {}),
                        **({'code_spellings': report['code_spellings'][it.path]}
                           if it.path in report['code_spellings'] else {}),
                        **({'replacement': fonts.PORT_REPLACED[it.path][1]} if it.path in fonts.PORT_REPLACED else {})})
                continue
            if (name, it.path) in meshes:
                modes = sorted({u.mode for u in report['mesh_uses'][it.original]})
                for e, mode in zip(meshes[(name, it.path)], modes):
                    s = e['stats']
                    packed.append((e['path'], pack.TYPE_MESH, e['data'], len(data),
                                   e['meta0'], e['meta1']))
                    meta[e['path']] = (it, digest, {
                        'kind': 'mesh', 'load': mode, 'nodes': s['nodes'],
                        'surfaces': s['surfaces'], 'vertices': s['vertices'],
                        'triangles': s['triangles'],
                        'max_surface_vertices': s['max_surface_vertices'],
                        'vertex_attrs': s['vertex_attrs'], 'textures': s['textures'],
                        'notes': e['notes'],
                        **({'skin': s['skin']} if 'skin' in s else {}),
                        'uses': sorted(u.where for u in report['mesh_uses'][it.original]
                                       if u.mode == mode)})
                continue
            if it.path in port_streams.PORT_STREAMS:   # M7 (D-159): an Ogg file to stream; meta0/meta1 = sample rate / channels
                stream, rate, channels, frames = port_streams.build(it.path)
                packed.append((it.path, pack.TYPE_RAW, stream, len(data), rate, channels))
                meta[it.path] = (it, digest, {'kind': 'stream', 'sample_rate': rate, 'channels': channels, 'frames': frames,
                                              'duration': round(frames / rate, 6),
                                              'uses': [port_streams.PORT_STREAMS[it.path].what]})
                continue
            typ = pack.TYPE_RAW
            packed.append((it.path, typ, data, len(data)))
            meta[it.path] = (it, digest, {})
        placed = pack.write_pack(out_dir / f'{name}.pak', name, packed)
        for e in placed:
            it, digest, extra = meta[e['path']]
            records.append({'pack': name, 'path': e['path'], 'original': it.original,
                            'overlay': it.overlay, 'type': e['type'], 'size': e['size'],
                            'source_size': e['source_size'], 'source_sha256': digest,
                            'crc32': e['crc32'], 'offset': e['offset'], 'extra': extra})
    manifest = mf.build_manifest(records, report, versions, {
        'key': cache_key[0], 'input_files': cache_key[1], 'packs': cache.pack_records(out_dir)})
    tmp = out_dir / 'manifest.json.tmp'
    tmp.write_text(mf.dumps(manifest), encoding='ascii')
    os.replace(tmp, out_dir / 'manifest.json')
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
        ext = (e['format'] if e['type'] == 'texture' else
               e['type'] if e['type'] in ('pcm', 'ogg', 'ogg_stream', 'mesh', 'font') else e['path'].rsplit('.', 1)[-1])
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


def sound_table(manifest):
    """Text table of every sound entry of a manifest, plus the sizes per group and pack."""
    rows = [e for e in manifest['entries'] if e.get('kind') == 'sound']
    lines = [f"{'pack':4} {'entry':46} {'use':3} {'sec':>7} {'ch':>2} {'rate':>6} {'kind':10} "
             f"{'MiB':>6}  source"]
    for e in rows:
        lines.append(f"{e['pack']:4} {e['path']:46} {e['use']:3} {e['duration']:7.3f} "
                     f"{e['channels']:2d} {e['sample_rate']:6d} {e['type']:10} "
                     f"{e['size'] / 2**20:6.3f}  {e['source_channels']}ch {e['source_rate']}")
    groups = {}
    for e in rows:
        g = groups.setdefault((e['pack'], e['group']), [0, 0, 0.0])
        g[0] += 1
        g[1] += e['size']
        g[2] += e['duration']
    lines.append('')
    lines.append(f"{'pack':4} {'group':6} {'entries':>7} {'MiB':>8} {'minutes':>8}")
    for (pk, grp), (n, size, dur) in sorted(groups.items(), key=lambda kv: (
            paths.PACK_ORDER[kv[0][0]], kv[0][1])):
        lines.append(f'{pk:4} {grp:6} {n:7d} {size / 2**20:8.3f} {dur / 60:8.2f}')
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
    s = sub.add_parser('sounds', help='print every sound entry of manifest.json')
    s.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = ap.parse_args(argv)
    if args.cmd == 'sounds':
        import json
        print(sound_table(json.loads((args.out / 'manifest.json').read_text(encoding='ascii'))))
        return 0
    if args.cmd == 'build':
        if not (args.game / 'source').is_dir():
            print(f'[ERROR] {args.game}/source not found', file=sys.stderr)
            return 1
        t0 = time.time()
        try:
            # tool_versions() needs ffmpeg: a missing one stops here with a clear message.
            versions = mf.tool_versions()
            cache_key = cache.compute_key(args.game, args.overlay, versions)
            reason = cache.stale_reason(args.out, cache_key[0])
            if reason is None:
                print('[OK] assets up to date')
                return 0
            print(f'[INFO] rebuilding all assets: {reason}')
            m = build(args.game, args.overlay, args.out, args.jobs, versions, cache_key)
        except audio.AudioError as exc:      # ffmpeg missing or failing: stop, no fallback (D-015)
            print(f'[ERROR] audio: {exc}', file=sys.stderr)
            return 1
        print(summary(m, args.out))
        print(f"missing (stay absent): {', '.join(m['missing']) or '-'}")
        print('substituted: ' + (', '.join(f'{k} -> {v}' for k, v in m['substituted'].items()) or '-'))
        print(f'[OK] {len(m["entries"])} entries -> {args.out} in {time.time() - t0:.1f} s')
        return 0
    problems = verify(args.out)
    for p in problems:
        print('[ERROR]', p, file=sys.stderr)
    if not problems:
        print('[OK] packs match manifest')
    return 1 if problems else 0
