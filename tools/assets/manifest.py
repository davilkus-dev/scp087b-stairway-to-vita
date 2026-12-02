"""Manifest: original Blitz path -> packed entry, with type, sizes and source hash."""
import hashlib
import json

from . import PIPELINE_VERSION, audio, pack, paths

MANIFEST_VERSION = 2   # 2: adds the ``cache`` record (key and pack digests, step 7)

# Versions of everything that can change output bytes: the pipeline, the pack format, one
# version per converter (bump it when that converter's output bytes change) and the libraries
# that decode source files (Pillow for images, Pillow with its FreeType for the font glyph bitmaps, ffmpeg for sounds: a
# different FreeType may hint a glyph differently and a different ffmpeg build may
# decode to different samples). The build cache (step 7) is keyed on this dict.
def tool_versions():
    import PIL
    from PIL import features
    return {'pipeline': PIPELINE_VERSION, 'pack_format': pack.VERSION,
            'converters': {'raw': 1, 'texture': 2, 'audio': 1, 'mesh': 2, 'font': 1},
            'pillow': PIL.__version__,
            'libjpeg_turbo': features.version('libjpeg_turbo') or features.version('jpg'),
            'zlib': features.version('zlib'),
            'freetype': features.version('freetype2'),
            'ffmpeg': audio.ffmpeg_info()}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def build_manifest(records, report, versions=None, cache=None):
    """records: list of dicts with pack, path, original, overlay, type, size, source_size,
    source_sha256, crc32, offset and optionally ``extra`` (converter fields such as width, height
    and format of a texture). ``versions``: the ``tool_versions()`` the key was made from
    (default: ask again). ``cache``: {key, input_files, packs} for cache.stale_reason. Output is
    deterministic (no timestamps, sorted)."""
    spell = report['code_spellings']
    entries = []
    for r in sorted(records, key=lambda r: (paths.PACK_ORDER[r['pack']], r['path'])):
        e = {'blitz': paths.blitz_path(r['original']), 'path': r['path'], 'pack': r['pack'],
             'type': pack.TYPE_NAMES[r['type']], 'size': r['size'],
             'source_size': r['source_size'], 'source_sha256': r['source_sha256'],
             'crc32': r['crc32']}
        e.update(r.get('extra', {}))
        if r['overlay']:
            e['overlay'] = True
        if r['path'] in spell:
            e['code_spellings'] = spell[r['path']]
        entries.append(e)
    return {'manifest_version': MANIFEST_VERSION,
            'tools': tool_versions() if versions is None else versions,
            'cache': cache, 'entries': entries,
            'missing': report['missing'],
            'substituted': report['substituted'],
            'missing_model_textures': report['missing_model_textures'],
            'not_shipped': {'unused': report['unused'], 'replaced': report['excluded'],
                            'overlay_without_english_file': report['overlay_unused']}}


def dumps(manifest):
    return json.dumps(manifest, indent=1, sort_keys=True, ensure_ascii=True) + '\n'
