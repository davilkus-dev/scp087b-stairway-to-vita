#!/usr/bin/env python3
"""Build the streamed web asset set from the original v4.1 game folders.

python3 tools/build_assets.py --en "<EN game dir>" --ru "<RU game dir>" --basisu <path/to/basisu>

Textures -> KTX2 (Basis ETC1S, UASTC for faces/lightmaps), HTML pictures -> WebP,
audio -> Ogg Opus 48 kHz with exact sample counts, GLB -> unused attributes stripped.
Needs Python 3.10+, Pillow (WebP), NumPy, FFmpeg with libopus, basisu 1.16+/2.x.
"""
import argparse
import concurrent.futures as cf
import json
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'public/assets'
INVENTORY = ROOT / 'tools/asset-inventory.json'

# Never loaded by game.bb/server.bb, or only by the removed desktop launcher.
UNUSED_MODELS = {'GFX/map/Door.3ds', 'GFX/endindScene.x', 'GFX/endingscene2.x', 'GFX/ending2.x', 'GFX/lightcone.b3d',
                 'GFX/map24.x', 'GFX/mapend.x', 'GFX/maze.x', 'GFX/stairs.x', 'GFX/stairs2.x', 'GFX/npc/player.b3d',
                 'GFX/endingScene.x', 'GFX/map.b3d', 'GFX/test.x', 'GFX/map25.x'}
UNUSED_AUDIO = {'SFX/PDrumble.ogg', 'SFX/Button.ogg'}
CODE_TEXTURES = ['GFX/map/door.jpg', 'GFX/map/label.jpg', 'GFX/brickwall.jpg', 'GFX/brickwall_a2.jpg', 'GFX/sign.jpg',
                 'GFX/white.jpg'] + [f'GFX/npc/glimpse{n}.png' for n in range(1, 5)] + \
                [f'GFX/npc/{s}.jpg' for s in ('mental', '173', 'eyekiller', 'clothwander', 'unknown')]
HTML_IMAGES = [f'GFX/intro{n}.jpg' for n in range(1, 6)] + ['GFX/scpdone.jpg', 'GFX/scplogo.png', 'GFX/sign.jpg']
VIGNETTE = 'GFX/fog.jpg'
# Faces and lightmaps band visibly in ETC1S; everything else is ETC1S at its best quality.
UASTC = ('npc/', 'lightmap')
STREAM_SECONDS = 12.0


def run(*cmd):
    subprocess.run([str(c) for c in cmd], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)


def source(dirs, entry):
    p = entry['sourcePaths'][0]
    return dirs[p['locale']] / p['path']


def glb_read(path):
    b = path.read_bytes()
    n = struct.unpack('<I', b[12:16])[0]
    doc = json.loads(b[20:20 + n])
    rest = b[20 + n:]
    binary = rest[8:8 + struct.unpack('<I', rest[:4])[0]] if rest else b''
    return doc, binary


def glb_strip(src, dst):
    """Drop NORMAL (the game lights by ambient only) and repack used buffer views."""
    doc, binary = glb_read(src)
    for mesh in doc.get('meshes', []):
        for prim in mesh['primitives']:
            prim['attributes'].pop('NORMAL', None)
            prim['attributes'].pop('TANGENT', None)
    used = set()
    for mesh in doc.get('meshes', []):
        for prim in mesh['primitives']:
            used.update(prim['attributes'].values())
            if 'indices' in prim:
                used.add(prim['indices'])
    for skin in doc.get('skins', []):
        if 'inverseBindMatrices' in skin:
            used.add(skin['inverseBindMatrices'])
    for anim in doc.get('animations', []):
        for s in anim['samplers']:
            used.update((s['input'], s['output']))
    accessors = doc.get('accessors', [])
    remap_acc = {old: new for new, old in enumerate(sorted(used))}
    views = sorted({accessors[i]['bufferView'] for i in used if 'bufferView' in accessors[i]} |
                   {img['bufferView'] for img in doc.get('images', []) if 'bufferView' in img})
    remap_view, out = {}, bytearray()
    for new, old in enumerate(views):
        v = doc['bufferViews'][old]
        out += b'\0' * (-len(out) % 4)
        start = len(out)
        out += binary[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']]
        nv = {k: x for k, x in v.items() if k != 'byteOffset'}
        nv['byteOffset'] = start
        remap_view[old] = (new, nv)
    doc['bufferViews'] = [remap_view[o][1] for o in views]  # emptied lists are dropped below
    doc['accessors'] = [dict(accessors[o], bufferView=remap_view[accessors[o]['bufferView']][0])
                        if 'bufferView' in accessors[o] else accessors[o] for o in sorted(used)]
    for img in doc.get('images', []):
        if 'bufferView' in img:
            img['bufferView'] = remap_view[img['bufferView']][0]
    for mesh in doc.get('meshes', []):
        for prim in mesh['primitives']:
            prim['attributes'] = {k: remap_acc[a] for k, a in prim['attributes'].items()}
            if 'indices' in prim:
                prim['indices'] = remap_acc[prim['indices']]
    for skin in doc.get('skins', []):
        if 'inverseBindMatrices' in skin:
            skin['inverseBindMatrices'] = remap_acc[skin['inverseBindMatrices']]
    for anim in doc.get('animations', []):
        for s in anim['samplers']:
            s['input'], s['output'] = remap_acc[s['input']], remap_acc[s['output']]
    # Textures are KTX2 files next to the models (KHR_texture_basisu); the vignette stays a PNG.
    for img in doc.get('images', []):
        aid = img.get('extras', {}).get('assetId')
        if aid and 'uri' in img:
            img['uri'], img['mimeType'] = f'../tex/{aid}.ktx2', 'image/ktx2'
    for tex in doc.get('textures', []):
        if 'source' in tex:
            tex.setdefault('extensions', {})['KHR_texture_basisu'] = {'source': tex.pop('source')}
    if doc.get('textures'):
        for key in ('extensionsUsed', 'extensionsRequired'):
            doc[key] = sorted(set(doc.get(key, [])) | {'KHR_texture_basisu'})
    for key in ('accessors', 'bufferViews', 'buffers'):
        if not doc.get(key):
            doc.pop(key, None)
    out += b'\0' * (-len(out) % 4)
    if doc.get('buffers'):
        doc['buffers'] = [{'byteLength': len(out)}]
    js = json.dumps(doc, separators=(',', ':')).encode()
    js += b' ' * (-len(js) % 4)
    body = struct.pack('<I4s', len(js), b'JSON') + js + (struct.pack('<I4s', len(out), b'BIN\0') + out if out else b'')
    dst.write_bytes(struct.pack('<4sII', b'glTF', 2, 12 + len(body)) + body)
    refs = {i.get('extras', {}).get('assetId') for i in doc.get('images', [])}
    refs |= {m.get('extras', {}).get('lightmap', {}).get('assetId') for m in doc.get('materials', [])}
    return {x for x in refs if x}


def average(img, alpha):
    if alpha:
        return [0, 0, 0, 0]
    a = np.asarray(img.convert('RGB'), dtype=np.float64).reshape(-1, 3).mean(0)
    return [int(round(x)) for x in a] + [255]


def build_texture(tid, entry, dirs, basisu, tmp):
    src = source(dirs, entry)
    img = Image.open(src)
    alpha = bool(entry['hasAlpha'])
    path = entry['sourcePaths'][0]['path']
    uastc = any(k in path.lower() for k in UASTC)
    pot = lambda n: 1 << max(0, round(np.log2(n)))
    img = img.convert('RGBA' if alpha else 'RGB')
    if (pot(img.width), pot(img.height)) != img.size:  # Blitz3D/DX7 also rescales to powers of two.
        img = img.resize((pot(img.width), pot(img.height)), Image.LANCZOS)
    png = tmp / f'{tid}.png'
    img.save(png)
    out = OUT / 'tex' / f'{tid}.ktx2'
    if uastc:
        run(basisu, '-uastc', '-uastc_level', 2, '-uastc_rdo_l', 1.0, '-mipmap', '-ktx2', '-ktx2_zstandard_level', 19,
            '-quiet', png, '-output_file', out)
    else:
        run(basisu, '-etc1s', '-q', 255, '-mipmap', '-ktx2', '-quiet', png, '-output_file', out)
    return tid, {'url': f'assets/tex/{tid}.ktx2', 'bytes': out.stat().st_size, 'width': img.width,
                 'height': img.height, 'alpha': alpha, 'avg': average(img, alpha), 'mode': 'uastc' if uastc else 'etc1s'}


def build_audio(aid, entry, dirs):
    src = source(dirs, entry)
    channels = entry['channels']
    out = OUT / 'sfx' / f'{aid}.ogg'
    pcm = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(src), '-ac', str(channels), '-ar', '48000', '-f', 'f32le', '-'],
                         check=True, capture_output=True).stdout
    samples = len(pcm) // (4 * channels)
    run('ffmpeg', '-v', 'error', '-y', '-i', src, '-ac', channels, '-ar', 48000, '-c:a', 'libopus',
        '-b:a', '80k' if channels == 2 else '40k', '-vbr', 'on', '-application', 'audio', '-frame_duration', 20,
        '-map_metadata', -1, out)
    duration = samples / 48000
    return aid, {'url': f'assets/sfx/{aid}.ogg', 'bytes': out.stat().st_size, 'channels': channels,
                 'samples': samples, 'duration': round(duration, 6), 'stream': duration > STREAM_SECONDS}


def build_menu_theme():
    src = ROOT / 'tools' / 'source' / 'ajoura-the-scp-foundation-main-theme.mp3'
    out = OUT / 'sfx' / 'menu_theme.ogg'
    pcm = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(src), '-ac', '2', '-ar', '48000', '-f', 'f32le', '-'],
                         check=True, capture_output=True).stdout
    samples = len(pcm) // 8
    run('ffmpeg', '-v', 'error', '-y', '-i', src, '-vn', '-ac', 2, '-ar', 48000, '-c:a', 'libopus', '-b:a', '72k', '-vbr', 'on',
        '-application', 'audio', '-frame_duration', 20, '-map_metadata', -1, out)
    return {'url': 'assets/sfx/menu_theme.ogg', 'bytes': out.stat().st_size, 'channels': 2, 'samples': samples,
            'duration': round(samples / 48000, 6), 'stream': True}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--en', required=True, type=Path)
    ap.add_argument('--ru', required=True, type=Path)
    ap.add_argument('--basisu', default='basisu')
    ap.add_argument('--models', type=Path, help='directory with the previously converted GLBs (default: output)')
    ap.add_argument('--jobs', type=int, default=2)
    a = ap.parse_args()
    inv = json.loads(INVENTORY.read_text())
    dirs = {'en': a.en, 'ru': a.ru}
    model_src = a.models or OUT / 'mdl'
    staging = Path(tempfile.mkdtemp(prefix='scp-models-'))
    for p in model_src.glob('*.glb'):
        shutil.copy2(p, staging / p.name)
    for d in ('mdl', 'tex', 'img', 'sfx'):
        shutil.rmtree(OUT / d, ignore_errors=True)
        (OUT / d).mkdir(parents=True)
    aliases = inv['aliases']
    ids = lambda paths: {aliases[p][loc] for p in paths if p in aliases for loc in ('en', 'ru')}
    manifest = {'version': 3, 'aliases': {}, 'textures': {}, 'images': {}, 'models': {}, 'audio': {},
                'fonts': {'pretext': {'url': 'assets/fonts/pretext.woff2'}}}
    referenced = set()
    keep_models = {i for p, v in aliases.items() if p not in UNUSED_MODELS for i in v.values() if i in inv['models']}
    for mid in sorted(keep_models):
        glb = staging / inv['models'][mid]['glb']
        if not glb.exists():
            glb = staging / f'{mid}.glb'
        dst = OUT / 'mdl' / f'{mid}.glb'
        referenced |= glb_strip(glb, dst)
        manifest['models'][mid] = {'url': f'assets/mdl/{mid}.glb', 'bytes': dst.stat().st_size}
        doc, _ = glb_read(dst)
        if doc.get('skins'):  # Enemy query boxes are needed before the rig itself downloads.
            pos = doc['accessors'][doc['meshes'][0]['primitives'][0]['attributes']['POSITION']]
            manifest['models'][mid]['bounds'] = {'min': pos['min'], 'max': pos['max']}
    gpu = (referenced | ids(CODE_TEXTURES)) & set(inv['textures'])
    with tempfile.TemporaryDirectory() as t, cf.ThreadPoolExecutor(a.jobs) as pool:
        jobs = [pool.submit(build_texture, tid, inv['textures'][tid], dirs, a.basisu, Path(t)) for tid in sorted(gpu)]
        jobs += [pool.submit(build_audio, aid, e, dirs) for aid, e in sorted(inv['audio'].items())
                 if not any(p['path'] in UNUSED_AUDIO for p in e['sourcePaths'])]
        for job in jobs:
            key, value = job.result()
            manifest['textures' if key in gpu else 'audio'][key] = value
    manifest['audio']['menu_theme'] = build_menu_theme()
    for tid in sorted(ids([VIGNETTE])):
        img = Image.open(source(dirs, inv['textures'][tid])).convert('L').resize((512, 512), Image.LANCZOS)
        img.save(OUT / 'img' / f'{tid}.png', optimize=True)
        manifest['textures'][tid] = {'url': f'assets/img/{tid}.png', 'bytes': (OUT / 'img' / f'{tid}.png').stat().st_size,
                                     'width': 512, 'height': 512, 'alpha': False, 'avg': [255, 255, 255, 255], 'mode': 'luminance'}
    for tid in sorted(ids(HTML_IMAGES)):
        img = Image.open(source(dirs, inv['textures'][tid]))
        img = img.convert('RGBA' if inv['textures'][tid]['hasAlpha'] or img.mode in ('RGBA', 'LA', 'P') else 'RGB')
        dst = OUT / 'img' / f'{tid}.webp'
        img.save(dst, 'WEBP', quality=86, method=6)
        manifest['images'][tid] = {'url': f'assets/img/{tid}.webp', 'bytes': dst.stat().st_size,
                                   'width': img.width, 'height': img.height}
    for path, loc in aliases.items():
        if any(i in manifest[k] for i in loc.values() for k in ('textures', 'images', 'models', 'audio')):
            manifest['aliases'][path] = loc
    shutil.rmtree(staging, ignore_errors=True)
    (OUT / 'manifest.json').write_text(json.dumps(manifest, separators=(',', ':'), sort_keys=True))
    total = sum(v['bytes'] for k in ('textures', 'images', 'models', 'audio') for v in manifest[k].values())
    print(f"textures {len(manifest['textures'])} images {len(manifest['images'])} models {len(manifest['models'])} "
          f"audio {len(manifest['audio'])} total {total / 1e6:.1f} MB")


if __name__ == '__main__':
    main()
