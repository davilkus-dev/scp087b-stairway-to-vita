#!/usr/bin/env python3
"""Which world_ffp variants does the converted data need? (M3 step 3.1, D-133)

Reads the packs written by ``tools/assets`` (``build/<preset>/assets/*.pak``) and sorts every surface of
every ``mesh`` entry by what the world shader has to do for it: texture count (0, 1, 2), the UV set of
each stage, the texture blend, the texture's alpha and mask flags, vertex colours, brush fx bits. Each
surface lands in one of the baked programs or in "unsupported" with the reason, so a data change that
needs another variant fails a test instead of drawing wrongly on the console.

    python3 tools/shader_variants.py build/vita/assets

Layout of the entries: docs/ASSETS.md ("Static meshes", "Textures and images"). This reader looks only
at the header and the surface table; tests/mesh_reader.py checks the whole entry independently.
"""
import collections
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from assets.pack import read_pack  # noqa: E402

PACKS = ('menu', 'game', 'en', 'ru')
TYPE_TEXTURE, TYPE_MESH = 1, 4

# Programs that exist for the world pass (src/engine/render/shader_programs.h).
WORLD_1TEX = 'world_ffp'
WORLD_2TEX_UV2 = 'world_ffp_lm'
WORLD_SKINNED = 'world_skinned (M4)'

# gxscene.h: texture blends the shaders implement through stage0Mode / stage1Mode, brush fx bits.
SUPPORTED_TEXTURE_BLENDS = {1: 'alpha', 2: 'multiply', 3: 'add', 5: 'multiply x2'}
FX_ALPHATEST = 0x2000
TEXFLAG_ALPHA, TEXFLAG_MASK = 0x2, 0x4

_HEADER = struct.Struct('<4sHHHHIIIIIIIII')
_SURFACE = struct.Struct('<IIII4BBBHB3x' + 'IHBBHH' * 2)
SURFACE_SIZE = 56
assert _SURFACE.size <= SURFACE_SIZE  # the record has trailing bytes this reader does not need


class Surface:
    def __init__(self, mesh, index, record, strings):
        (self.vertices, self.triangles, _, _, r, g, b, a, self.blend, self.vertex_flags, self.fx,
         self.texture_count) = record[:12]
        self.mesh, self.index, self.colour = mesh, index, (r, g, b, a)
        self.textures = []
        for k in range(self.texture_count):
            name_off, name_len, slot, blend, flags, _ = record[12 + 6 * k:18 + 6 * k]
            self.textures.append({'name': strings[name_off:name_off + name_len].decode('ascii'),
                                  'slot': slot, 'blend': blend, 'uv_set2': bool(flags & 1)})

    @property
    def skinned(self):
        return bool(self.vertex_flags & 4)


def read_surfaces(path, blob):
    (magic, version, load, n_nodes, n_surfs, _nv, _nt, _nodes_off, surf_off, str_off, str_size, _data,
     _total, _skin) = _HEADER.unpack_from(blob, 0)
    if magic != b'VMSH' or version != 2:
        raise ValueError(f'{path}: not a version 2 mesh entry')
    strings = blob[str_off:str_off + str_size]
    return [Surface(path, i, _SURFACE.unpack_from(blob, surf_off + i * SURFACE_SIZE), strings)
            for i in range(n_surfs)]


def read_textures(asset_dir):
    """{entry name: {'format', 'mips', 'flags'}} of every texture entry of the four packs."""
    textures = {}
    for name in PACKS:
        _, entries = read_pack(Path(asset_dir) / f'{name}.pak')
        for entry in entries:
            if entry['type'] == TYPE_TEXTURE:
                fmt, mips, flags = struct.unpack_from('<BBH', entry['data'], 0)
                textures[entry['path']] = {'format': fmt, 'mips': mips, 'flags': flags}
    return textures


def read_all_surfaces(asset_dir):
    surfaces = []
    for name in PACKS:
        _, entries = read_pack(Path(asset_dir) / f'{name}.pak')
        for entry in entries:
            if entry['type'] == TYPE_MESH:
                surfaces.extend(read_surfaces(entry['path'], entry['data']))
    return surfaces


def classify(surface, textures):
    """Return (variant, reasons). ``variant`` is a program name or None; ``reasons`` lists what the shader
    set cannot do for this surface (empty when variant is not None)."""
    if surface.skinned:
        return WORLD_SKINNED, []
    reasons = []
    if surface.vertex_flags & 1:
        reasons.append('vertex colours (EntityFX 2 path: the world shaders have no colour attribute)')
    if surface.fx & ~FX_ALPHATEST:
        reasons.append(f'brush fx bits 0x{surface.fx & ~FX_ALPHATEST:x} in the entry')
    for tex in surface.textures:
        info = textures.get(tex['name'])
        if info is None:
            reasons.append(f'texture {tex["name"]} has no entry')
            continue
        if info['flags'] & TEXFLAG_MASK or (tex['slot'] == 0 and surface.fx & FX_ALPHATEST):
            reasons.append(f'masked texture {tex["name"]} (alpha test: no world variant discards)')
        if tex['blend'] not in SUPPORTED_TEXTURE_BLENDS:
            reasons.append(f'texture blend {tex["blend"]} of {tex["name"]}')
    n = surface.texture_count
    if n == 0:
        reasons.append('no texture (world_ffp is baked for one texture)')
    elif n == 1:
        if surface.textures[0]['uv_set2']:
            reasons.append('texture 0 reads UV set 1 (only the second stage of world_ffp_lm does)')
    elif n == 2:
        if surface.textures[0]['uv_set2'] or not surface.textures[1]['uv_set2']:
            reasons.append('two textures but not (UV set 0, UV set 1)')
        if not surface.vertex_flags & 2:
            reasons.append('two textures on UV set 1 but no UV1 stored in the vertices')
    if reasons:
        return None, reasons
    return (WORLD_1TEX, []) if n == 1 else (WORLD_2TEX_UV2, [])


def enumerate_variants(asset_dir):
    """Returns (counts, unsupported, details): counts {variant: surfaces}; unsupported
    [(mesh, surface index, reasons)]; details {variant: sorted set of (mesh, texture-and-blend summary)}."""
    textures = read_textures(asset_dir)
    counts = collections.Counter()
    unsupported = []
    details = collections.defaultdict(set)
    for surface in read_all_surfaces(asset_dir):
        variant, reasons = classify(surface, textures)
        if variant is None:
            unsupported.append((surface.mesh, surface.index, reasons))
            continue
        counts[variant] += 1
        flags = [textures[t['name']]['flags'] for t in surface.textures]
        details[variant].add((surface.mesh, tuple(('uv2' if t['uv_set2'] else 'uv1', t['blend'], f)
                                                  for t, f in zip(surface.textures, flags))))
    return counts, unsupported, details


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    counts, unsupported, details = enumerate_variants(argv[1])
    print('world surface variants needed by the converted meshes:')
    for variant, n in sorted(counts.items()):
        meshes = {m for m, _ in details[variant]}
        print(f'  {variant:20s} {n:4d} surfaces in {len(meshes)} mesh entries')
    for mesh, index, reasons in unsupported:
        print(f'  UNSUPPORTED {mesh} surface {index}: ' + '; '.join(reasons))
    if unsupported:
        sys.exit(1)


if __name__ == '__main__':
    main(sys.argv)
