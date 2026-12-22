"""Build cache (D-121, M2 step 7): skip the whole pipeline when nothing changed.

The key is the SHA-256 over

* every input file, by path and SHA-256: all files under the game folder and under the Russian
  overlay folder (media and the ``.bb`` sources the use tables are derived from), and the
  substitute font file (``fonts.SUBSTITUTES``);
* the tool versions of ``manifest.tool_versions()``: pipeline, pack format, one version per
  converter, Pillow (and its libjpeg-turbo, zlib and FreeType) and ffmpeg (program and libraries);
* the pipeline code itself (``tools/assets/*.py`` and ``tools/asset_inventory.py``). The version
  numbers are bumped by hand; hashing the code too means an edit that forgot the bump still
  rebuilds. This goes beyond the list in D-121 and only adds cache misses, never hits.

``manifest.json`` records the key and the size and SHA-256 of each pack. An existing output is
up to date only if its manifest has the same key *and* the four packs on disk still match
those records (a truncated or replaced pack is a miss). Anything else rebuilds everything: no
partial rebuilds, no per-file reuse.
"""
import hashlib
import json
from pathlib import Path

from . import fonts, manifest, pack, port_images, port_sounds, port_streams

KEY_VERSION = 1                       # bump if the way the key is built changes
TOOLS_DIR = Path(__file__).resolve().parents[1]


def file_sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def input_files(game_dir, overlay_dir):
    """Sorted (label, path) of every file that can change the output. Labels are stable text
    (``game/GFX/x.jpg``) so the key does not depend on where the checkout lives."""
    found = []
    for tag, root in (('game', game_dir), ('overlay', overlay_dir)):
        if root is not None and Path(root).is_dir():
            root = Path(root)
            found += [(f'{tag}/{p.relative_to(root).as_posix()}', p)
                      for p in root.rglob('*') if p.is_file()]
    sources = {Path(source) for _, (source, _what) in [*fonts.SUBSTITUTES.items(), *fonts.PORT_FONTS.items(), *fonts.PORT_REPLACED.items()]}
    for source in sources:
        found.append((f'font/{source.name}', source))
    for spec in port_images.PORT_IMAGES.values():   # M6 step 6.6: the sources of the pictures made for the port
        found.append((f'port/{Path(spec.source).name}', port_images.ROOT / spec.source))
    for source in sorted({spec.source for spec in port_streams.PORT_STREAMS.values()}):   # M7 (D-159): the streamed menu music
        found.append((f'port/{Path(source).name}', port_streams.ROOT / source))
    for spec in port_sounds.PORT_SOUNDS.values():   # D-190: the port's sounds that replace an original
        found.append((f'port/{Path(spec.source).name}', port_sounds.ROOT / spec.source))
    return sorted(found, key=lambda lp: lp[0])


def code_files():
    """The pipeline's own source files (hashed into the key, see the module docstring)."""
    files = sorted((TOOLS_DIR / 'assets').glob('*.py')) + [TOOLS_DIR / 'asset_inventory.py']
    return [(f'code/{p.relative_to(TOOLS_DIR).as_posix()}', p) for p in files]


def compute_key(game_dir, overlay_dir, versions):
    """Hex SHA-256 cache key; ``versions`` is ``manifest.tool_versions()``. Returns
    (key, number of hashed input files)."""
    h = hashlib.sha256()
    h.update(f'asset cache key {KEY_VERSION}\n'.encode('ascii'))
    h.update(json.dumps(versions, sort_keys=True, separators=(',', ':')).encode('ascii') + b'\n')
    files = input_files(game_dir, overlay_dir) + code_files()
    for label, path in files:
        h.update(label.encode('utf-8') + b'\0' + file_sha256(path).encode('ascii') + b'\n')
    return h.hexdigest(), len(files)


def pack_records(out_dir):
    """{pack name: {size, sha256}} of the four packs in ``out_dir``."""
    out = {}
    for name in pack.PACK_NAMES:
        p = Path(out_dir) / f'{name}.pak'
        out[name] = {'size': p.stat().st_size, 'sha256': file_sha256(p)}
    return out


def stale_reason(out_dir, key):
    """None if ``out_dir`` holds a finished build for ``key``, else why it must be rebuilt."""
    out_dir = Path(out_dir)
    path = out_dir / 'manifest.json'
    if not path.is_file():
        return 'no manifest.json'
    try:
        recorded = json.loads(path.read_text(encoding='ascii'))
        cache = recorded['cache']
        want_packs = cache['packs']
        recorded_key = cache['key']
        version = recorded['manifest_version']
    except (OSError, ValueError, KeyError, TypeError):
        return 'manifest.json has no usable cache record'
    if version != manifest.MANIFEST_VERSION:
        return 'manifest.json is from another pipeline version'
    if recorded_key != key:
        return 'inputs or tool versions changed'
    for name in pack.PACK_NAMES:
        p = out_dir / f'{name}.pak'
        want = want_packs.get(name) if isinstance(want_packs, dict) else None
        if not p.is_file() or not isinstance(want, dict):
            return f'{name}.pak is missing'
        if p.stat().st_size != want.get('size') or file_sha256(p) != want.get('sha256'):
            return f'{name}.pak does not match the manifest'
    return None
