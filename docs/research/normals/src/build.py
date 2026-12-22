#!/usr/bin/env python3
"""Builds the wall-relief preview (research for TODO A19; nothing of this goes into the game).

    python3 tools/assets build --out WORK/assets          # the game's own converted packs
    python3 docs/research/normals/src/build.py WORK       # data, test pages, preview.html (next to this folder)

Reads the packs (meshes, DXT textures), makes the tangents with the game's own core/tangent_basis.h, adds the
candidates' normal maps (same level 0, mips whose x and y stay centred on zero) and writes the pages. Needs g++ and
Pillow (through tools/assets). WORK is any scratch folder outside the repository.
"""
import base64
import json
import subprocess
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
sys.dont_write_bytecode = True

import dxt_decode  # noqa: E402  tests/: an independent DXT decoder
import mesh_reader  # noqa: E402  tests/: an independent mesh entry reader
from assets import dxt, normal_maps, pack, plan, textures  # noqa: E402

TEXTURES = ['gfx/brickwall.jpg.t9', 'gfx/brickwall_a2.jpg.t9', 'gfx/concretefloor.jpg.t9', 'gfx/concretefloor_a2.jpg.t9',
            'gfx/fog.jpg.t9', 'gfx/bump.jpg.nm', 'gfx/brickwallbump.jpg.nm']
MAPS = ('gfx/bump.jpg', 'gfx/brickwallbump.jpg')


def tangents(exe, surface):
    positions, uv, triangles = surface['positions'], surface['uv0'], surface['indices']
    text = f'{len(positions)} {len(triangles)} ' + ' '.join(
        repr(float(v)) for rows in (positions, uv) for row in rows for v in row)
    text += ' ' + ' '.join(str(i) for t in triangles for i in t)
    out = subprocess.run([str(exe)], input=text, capture_output=True, text=True, check=True).stdout.split()
    return [int(x) for x in out]


def flat(surface, exe, **extra):
    return dict(extra, texture=surface['textures'][0][1], positions=[c for p in surface['positions'] for c in p],
                uv=[c for p in surface['uv0'] for c in p], tangents=tangents(exe, surface),
                indices=[i for t in surface['indices'] for i in t])


# ------------------------------------------------------------------------------- the candidates' normal maps
def bytes_around_zero(values, width, shift):
    """Slopes as bytes, the mean at 127.5 (= zero); halves are rounded up and down in turn."""
    return bytes(max(1, min(255, int(v + shift + (0.25 if ((i % width) + i // width) & 1 else 0.75))))
                 for i, v in enumerate(values))


def encode_centred(fx, fy, w, h):
    """One DXT5 level; the compression's own mean error is taken out again (best of three tries)."""
    cx = 127.5 - sum(fx) / len(fx)
    cy = 127.5 - sum(fy) / len(fy)
    best = None
    ex = ey = 0.0
    for _ in range(3):
        cx, cy = cx - ex, cy - ey
        rgba = bytearray(w * h * 4)
        rgba[1::4] = bytes_around_zero(fy, w, cy)
        rgba[3::4] = bytes_around_zero(fx, w, cx)
        data = dxt.encode_level(bytes(rgba), w, h, dxt.FORMAT_DXT5)
        decoded = dxt_decode.decode_level(data, w, h, 'dxt5')
        ex, ey = sum(decoded[3::4]) / (w * h) - 127.5, sum(decoded[1::4]) / (w * h) - 127.5
        if best is None or abs(ex) + abs(ey) < best[0]:
            best = (abs(ex) + abs(ey), data)
    return best[1]


def halve(f, w, h):
    w2, h2 = max(1, w // 2), max(1, h // 2)
    sx, sy = (2 if w > 1 else 1), (2 if h > 1 else 1)
    return [sum(f[(y * sy + j) * w + x * sx + i] for j in range(sy) for i in range(sx)) / (sx * sy)
            for y in range(h2) for x in range(w2)], w2, h2


def centred_map(base):
    source = next(p for p in (plan.GAME_DIR / 'GFX').iterdir() if p.name.lower() == base.split('/')[1])
    rgba, w, h, _ = normal_maps.level0(source)
    fx, fy = [float(v) for v in rgba[3::4]], [float(v) for v in rgba[1::4]]
    out, levels, width, height = bytearray(), 0, w, h
    while True:
        out += encode_centred(fx, fy, w, h)
        levels += 1
        if w == 1 and h == 1:
            return bytes(out), {'format': 2, 'mips': levels, 'width': width, 'height': height}
        fx, _, _ = halve(fx, w, h)
        fy, w, h = halve(fy, w, h)


# -------------------------------------------------------------------------------
def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    work = Path(sys.argv[1]).resolve()
    exe = work / 'tangent_dump'
    subprocess.run(['g++', '-std=c++17', '-O2', '-I', str(ROOT / 'src'), '-o', str(exe), str(HERE / 'tangent_dump.cpp')], check=True)
    entries = {e['path']: e for e in pack.read_pack(work / 'assets/game.pak')[1]}

    meshes = {key: [flat(s, exe) for s in mesh_reader.read_entry(entries[name]['data'])['surfaces']]
              for key, name in (('map', 'gfx/map.x.m'), ('map_a2', 'gfx/map_a2.x.m'))}
    table, blob = {}, bytearray()
    for name in TEXTURES:
        header, body = textures.parse_entry(entries[name]['data'])
        table[name] = {'format': header['format'], 'mips': header['mips'], 'width': entries[name]['meta0'],
                       'height': entries[name]['meta1'], 'offset': len(blob)}
        blob += body
    for base in MAPS:
        data, info = centred_map(base)
        table[base + '.nm.fixed'] = dict(info, offset=len(blob))
        blob += data

    # every brick surface of every mesh, for the seam check
    walls = []
    for name, entry in entries.items():
        if name.endswith(('.m', '.h')):
            for surface in mesh_reader.read_entry(entry['data'])['surfaces']:
                if surface['textures'] and 'brickwall' in surface['textures'][0][1]:
                    walls.append(flat(surface, exe, mesh=name))
    (work / 'walls.json').write_text(json.dumps(walls, separators=(',', ':')))

    app = (HERE / 'app.js').read_text()
    data = json.dumps({'meshes': meshes, 'textures': table}, separators=(',', ':'))
    packed = base64.b64encode(zlib.compress(bytes(blob), 9)).decode('ascii')

    def fill(template):
        return template.replace('"__DATA__"', data).replace('__BLOB__', packed)

    page = (HERE / 'page.html').read_text().replace('/*APP*/', app).replace('/*UI*/', (HERE / 'ui.js').read_text())
    (HERE.parent / 'preview.html').write_text(fill(page))
    for name, antialias in (('test.html', 'true'), ('test_nomsaa.html', 'false')):
        (work / name).write_text(fill(
            '<!doctype html><meta charset="utf-8"><body style="margin:0;background:#000">'
            '<canvas id="c" width="960" height="544"></canvas>\n'
            '<script src="https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js"></script>\n<script>\n' + app +
            f'\nconst P = new Preview(document.getElementById("c"), {antialias});\n'
            'window.ready = P.load("__DATA__", "__BLOB__").then(() => { window.P = P; window.V = VARIANTS; window.VW = VIEWS; return true; });\n'
            '</script>\n'))
    print(f'{HERE.parent / "preview.html"}: {(HERE.parent / "preview.html").stat().st_size} bytes; test pages and walls.json in {work}')


if __name__ == '__main__':
    main()
