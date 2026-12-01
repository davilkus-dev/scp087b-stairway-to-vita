#!/usr/bin/env python3
"""Offline import feasibility check. Requires system libassimp; no browser code.

Does not convert/export assets or change originals. Normalization happens in memory.
"""
import ctypes as c
import ctypes.util
import json
from pathlib import Path
import re


class Mesh(c.Structure):
    _fields_ = [('primitive_types', c.c_uint), ('vertices', c.c_uint), ('faces', c.c_uint)]


class Scene(c.Structure):
    _fields_ = [('flags', c.c_uint), ('root', c.c_void_p), ('num_meshes', c.c_uint),
                ('meshes', c.POINTER(c.POINTER(Mesh))), ('num_materials', c.c_uint),
                ('materials', c.c_void_p), ('num_animations', c.c_uint), ('animations', c.c_void_p)]


def normalize_x(data):
    text = data.decode('cp1252')
    # DeleD writes an extra semicolon before commas in normal/UV arrays.
    text = text.replace(';;,', ';,')
    # One unused editor scene has non-identifier material names such as brickwall (4).
    names = re.findall(r'\bMaterial\s+([^\r\n{]+)\{', text)
    for name in names:
        name = name.strip()
        if not re.fullmatch(r'[A-Za-z_]\w*', name):
            replacement = re.sub(r'\W', '_', name)
            text = re.sub(r'(\bMaterial\s+)'+re.escape(name)+r'(\s*\{)',
                          lambda m: m[1]+replacement+m[2], text)
            text = re.sub(r'\{\s*'+re.escape(name)+r'\s*\}', '{'+replacement+'}', text)
    return text.encode('cp1252')


def main():
    root = Path(__file__).resolve().parents[1]
    lib = c.CDLL(ctypes.util.find_library('assimp'))
    lib.aiImportFileFromMemory.argtypes = [c.c_char_p, c.c_uint, c.c_uint, c.c_char_p]
    lib.aiImportFileFromMemory.restype = c.POINTER(Scene)
    lib.aiReleaseImport.argtypes = [c.POINTER(Scene)]
    lib.aiGetErrorString.restype = c.c_char_p

    def inspect(data, ext):
        if not data:
            return {'error': 'Empty file (0 bytes)'}
        scene = lib.aiImportFileFromMemory(data, len(data), 8, ext.lstrip('.').encode())
        if not scene:
            return {'error': lib.aiGetErrorString().decode('utf8', 'replace')[:180]}
        try:
            s = scene.contents
            return {'meshes': s.num_meshes, 'materials': s.num_materials, 'animations': s.num_animations,
                    'vertices': sum(s.meshes[i].contents.vertices for i in range(s.num_meshes)),
                    'triangles': sum(s.meshes[i].contents.faces for i in range(s.num_meshes)),
                    'max_mesh_vertices': max((s.meshes[i].contents.vertices for i in range(s.num_meshes)), default=0)}
        finally:
            lib.aiReleaseImport(scene)

    rows = []
    for p in sorted((root/'originals/shared/GFX').rglob('*')):
        if p.suffix.lower() not in {'.x', '.b3d', '.3ds'}:
            continue
        data = p.read_bytes()
        row = {'path': p.relative_to(root/'originals/shared').as_posix(), 'raw': inspect(data, p.suffix)}
        if p.suffix.lower() == '.x':
            normalized = normalize_x(data)
            row['normalization_changed_bytes'] = normalized != data
            row['normalized'] = inspect(normalized, p.suffix)
        rows.append(row)
    (root/'audit/native-import-validation.json').write_text(json.dumps(rows, indent=2)+'\n')
    print(json.dumps({'models': len(rows), 'raw_successes': sum('error' not in r['raw'] for r in rows),
        'normalized_successes': sum('error' not in r.get('normalized', r['raw']) for r in rows),
        'remaining': [{'path': r['path'], **r.get('normalized', r['raw'])} for r in rows
                      if 'error' in r.get('normalized', r['raw'])]}, indent=2))


if __name__ == '__main__':
    main()
