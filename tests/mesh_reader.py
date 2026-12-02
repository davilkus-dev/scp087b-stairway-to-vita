"""Test-only independent reader for ``mesh`` pack entries (docs/ASSETS.md, "Static meshes" and
"Skinned mesh").

It shares no code with ``tools/assets/mesh.py``: the layout is written out again here from the
documentation, so a wrong offset or size in the writer shows up as a failure. It checks what
the engine will rely on (header, sizes, alignment, index range, texture links) and returns the
decoded data for further tests.
"""
import math
import struct

HEADER_SIZE, NODE_SIZE, SURFACE_SIZE = 48, 52, 56
SKIN_HEADER_SIZE, SKIN_OBJECT_SIZE, POS_KEY_SIZE, ROT_KEY_SIZE = 32, 76, 16, 20


class MeshFormatError(ValueError):
    pass


def _u(fmt, blob, off):
    return struct.unpack_from('<' + fmt, blob, off)


def read_entry(blob, toc_meta=None, texture_entries=None):
    """Decode and check one mesh entry. ``toc_meta`` = (meta0, meta1) from the pack TOC (vertex
    and triangle count); ``texture_entries`` = set of existing texture entry names.

    Returns {'load', 'nodes', 'surfaces', 'vertices', 'triangles'}; every surface is a dict with
    'colour', 'blend', 'fx', 'textures' (list of (slot, name, blend, flags)), 'positions',
    'uv0', 'uv1' (or None), 'colours' (or None) and 'indices' (list of (a, b, c)); for a skinned
    entry also 'bones' and 'weights' (4 u8 each per vertex), and the key 'skin' (see
    ``_read_skin``)."""
    def fail(msg):
        raise MeshFormatError(msg)
    if len(blob) < HEADER_SIZE or blob[:4] != b'VMSH':
        fail('bad magic')
    (version, load, n_nodes, n_surfs, n_verts, n_tris, nodes_off, surf_off, str_off, str_size,
     data_off, total, skin_off) = _u('HHHHIIIIIIIII', blob, 4)
    if version != 2:
        fail(f'version {version}')
    if load not in (0, 1):
        fail(f'load kind {load}')
    if total != len(blob):
        fail(f'size field {total} != entry size {len(blob)}')
    if n_nodes < 1 or (load == 0 and n_nodes != 1):
        fail('node count')
    if nodes_off != HEADER_SIZE or surf_off != nodes_off + NODE_SIZE * n_nodes:
        fail('node table position')
    if str_off != surf_off + SURFACE_SIZE * n_surfs:
        fail('string table position')
    skin_at = str_off + str_size + (-str_size % 4)
    if skin_off not in (0, skin_at):
        fail(f'skin section at {skin_off}, expected {skin_at}')
    if (skin_off != 0 and load != 1) or data_off > total:
        fail('skin section in a collapsed mesh, or data start past the end')
    skin = None
    if skin_off:
        skin, skin_size = _read_skin(blob, skin_off, n_nodes, fail)
        if data_off != skin_off + skin_size:
            fail(f'data start {data_off} != end of the skin section {skin_off + skin_size}')
    elif data_off != skin_at:
        fail('data start')
    if toc_meta is not None and toc_meta != (n_verts, n_tris):
        fail(f'TOC meta {toc_meta} != header counts {(n_verts, n_tris)}')
    strings = blob[str_off:str_off + str_size]

    def text(off, ln):
        if off + ln > str_size:
            fail('string out of range')
        return strings[off:off + ln].decode('ascii')

    nodes, covered = [], 0
    for i in range(n_nodes):
        (parent, first, count, nlen, noff, *rest) = _u('hHHHI3f3f4f', blob,
                                                       nodes_off + i * NODE_SIZE)
        if not (-1 <= parent < i) or (i == 0 and parent != -1):
            fail(f'node {i}: parent {parent}')
        if first != covered:
            fail(f'node {i}: surfaces are not consecutive')
        covered += count
        if not all(math.isfinite(x) for x in rest):
            fail(f'node {i}: non-finite transform')
        nodes.append({'parent': parent, 'first': first, 'count': count,
                      'name': text(noff, nlen), 'pos': tuple(rest[0:3]),
                      'scale': tuple(rest[3:6]), 'rot': tuple(rest[6:10])})
    if covered != n_surfs:
        fail('node surface ranges do not cover the surfaces')

    surfaces, cursor, sv, st = [], data_off, 0, 0
    for i in range(n_surfs):
        rec = _u('IIII4BBBHB3x' + 'IHBBHH' * 2, blob, surf_off + i * SURFACE_SIZE)
        nv, nt, voff, ioff = rec[0:4]
        colour, blend, vflags, fx, ntex = rec[4:8], rec[8], rec[9], rec[10], rec[11]
        texrec = rec[12:]
        if nv > 65535:
            fail(f'surface {i}: {nv} vertices')
        if vflags & ~7 or ntex > 2 or blend > 5:
            fail(f'surface {i}: flags')
        if bool(vflags & 4) != bool(skin):
            fail(f'surface {i}: skin vertex flag {vflags & 4} but skin section {bool(skin)}')
        stride = 20 + (4 if vflags & 1 else 0) + (8 if vflags & 2 else 0) + (8 if vflags & 4 else 0)
        if voff != cursor:
            fail(f'surface {i}: vertex block at {voff}, expected {cursor}')
        if ioff != voff + stride * nv:
            fail(f'surface {i}: index block position')
        ilen = 6 * nt
        cursor = ioff + ilen + (-ilen % 4)
        if cursor > total:
            fail(f'surface {i}: runs past the end')
        positions, uv0, uv1, colours = [], [], ([] if vflags & 2 else None), \
            ([] if vflags & 1 else None)
        bones, weights = [], []
        for k in range(nv):
            off = voff + k * stride
            x, y, z, u, v = _u('5f', blob, off)
            if not all(math.isfinite(a) for a in (x, y, z, u, v)):
                fail(f'surface {i} vertex {k}: non-finite')
            positions.append((x, y, z))
            uv0.append((u, v))
            off += 20
            if vflags & 1:
                colours.append(tuple(blob[off:off + 4]))
                off += 4
            if vflags & 2:
                uv1.append(_u('2f', blob, off))
                off += 8
            if vflags & 4:
                b4, w4 = tuple(blob[off:off + 4]), tuple(blob[off + 4:off + 8])
                n = sum(1 for b in b4 if b != 255)
                if b4[:n] != tuple(b for b in b4 if b != 255) or any(b >= skin['count'] and b != 255
                                                                     for b in b4):
                    fail(f'surface {i} vertex {k}: bone slots {b4}')
                if n and (sum(w4) != 255 or any(w4[n:])):
                    fail(f'surface {i} vertex {k}: weights {w4} for {n} bones')
                if not n and any(w4):
                    fail(f'surface {i} vertex {k}: weights without bones')
                bones.append(b4)
                weights.append(w4)
        idx = [_u('3H', blob, ioff + 6 * t) for t in range(nt)]
        if any(max(t) >= nv for t in idx):
            fail(f'surface {i}: index out of range')
        if blob[ioff + ilen:cursor] != b'\0' * (cursor - ioff - ilen):
            fail(f'surface {i}: index padding is not zero')
        textures = []
        for t in range(ntex):
            noff, nlen, slot, tblend, tflags, pad = texrec[6 * t:6 * t + 6]
            name = text(noff, nlen)
            if pad:
                fail(f'surface {i}: texture record padding')
            if texture_entries is not None and name not in texture_entries:
                fail(f'surface {i}: texture {name!r} has no entry')
            textures.append((slot, name, tblend, tflags))
        if any(texrec[6 * t:6 * t + 6] != (0,) * 6 for t in range(ntex, 2)):
            fail(f'surface {i}: unused texture record is not zero')
        if bool(vflags & 2) != any(f & 1 for _, _, _, f in textures):
            fail(f'surface {i}: UV set 1 stored without (or missing for) a TEX_COORDS2 texture')
        sv += nv
        st += nt
        surfaces.append({'colour': colour, 'blend': blend, 'fx': fx, 'textures': textures,
                         'positions': positions, 'uv0': uv0, 'uv1': uv1, 'colours': colours,
                         'indices': idx, 'bones': bones or None, 'weights': weights or None})
    if cursor != total:
        fail(f'{total - cursor} unexplained bytes at the end')
    if (sv, st) != (n_verts, n_tris):
        fail('header counts do not match the surfaces')
    if skin:
        for o in skin['objects']:
            if o['node'] >= n_nodes:
                fail('bone object names a node that does not exist')
    return {'load': load, 'nodes': nodes, 'surfaces': surfaces, 'vertices': n_verts,
            'triangles': n_tris, 'skin': skin}


def _read_skin(blob, off, n_nodes, fail):
    """The skin section: header (object count, frames, ANIM flags, fps, key counts), one record
    per animator object and three key arrays. Returns ({...}, size in bytes).
    {'count', 'frames', 'anim_flags', 'fps', 'objects': [{'node', 'is_mesh', 'inverse': (i, j, k,
    v), 'pos': [(frame, (x, y, z))], 'scl': [...], 'rot': [(frame, (w, x, y, z))]}]}"""
    count, frames, anim_flags, fps, n_pos, n_scl, n_rot, zero = _u('IIIfIIII', blob, off)
    if zero or count < 1 or frames < 1 or not math.isfinite(fps):
        fail('skin header')
    size = SKIN_HEADER_SIZE + SKIN_OBJECT_SIZE * count + POS_KEY_SIZE * (n_pos + n_scl) + \
        ROT_KEY_SIZE * n_rot
    if off + size > len(blob):
        fail('skin section runs past the end')
    pos_off = off + SKIN_HEADER_SIZE + SKIN_OBJECT_SIZE * count
    scl_off = pos_off + POS_KEY_SIZE * n_pos
    rot_off = scl_off + POS_KEY_SIZE * n_scl
    objects, next_key, seen_nodes = [], {'pos': 0, 'scl': 0, 'rot': 0}, set()
    for k in range(count):
        rec = _u('HH12f6I', blob, off + SKIN_HEADER_SIZE + SKIN_OBJECT_SIZE * k)
        node, flags, floats, ranges = rec[0], rec[1], rec[2:14], rec[14:20]
        if flags != (1 if k == 0 else 0) or node in seen_nodes or node >= n_nodes:
            fail(f'skin object {k}: node {node} flags {flags}')
        if k == 0 and node != 0:
            fail('object 0 must be the mesh node (node 0)')
        seen_nodes.add(node)
        if not all(math.isfinite(x) for x in floats):
            fail(f'skin object {k}: non-finite inverse bind')
        o = {'node': node, 'is_mesh': k == 0,
             'inverse': (tuple(floats[0:3]), tuple(floats[3:6]), tuple(floats[6:9]),
                         tuple(floats[9:12]))}
        for t, (kind, base, size_) in enumerate((('pos', pos_off, POS_KEY_SIZE),
                                                 ('scl', scl_off, POS_KEY_SIZE),
                                                 ('rot', rot_off, ROT_KEY_SIZE))):
            first, n = ranges[2 * t], ranges[2 * t + 1]
            if first != next_key[kind]:
                fail(f'skin object {k}: {kind} keys do not follow the previous track')
            next_key[kind] += n
            track = []
            for j in range(n):
                vals = _u('i3f' if kind != 'rot' else 'i4f', blob, base + size_ * (first + j))
                if track and vals[0] <= track[-1][0]:
                    fail(f'skin object {k}: {kind} keys are not sorted by frame')
                if not all(math.isfinite(x) for x in vals[1:]):
                    fail(f'skin object {k}: non-finite {kind} key')
                track.append((vals[0], tuple(vals[1:])))
            o[kind] = track
        objects.append(o)
    if (next_key['pos'], next_key['scl'], next_key['rot']) != (n_pos, n_scl, n_rot):
        fail('key counts of the objects do not add up to the header')
    return {'count': count, 'frames': frames, 'anim_flags': anim_flags, 'fps': fps,
            'objects': objects}, size


def collision_triangles(mesh):
    """The triangles ``MeshModel::getCollider`` hands to ``MeshCollider`` (meshmodel.cpp:138-155):
    surfaces in order, triangles in order; indices are offset by the vertices of the earlier
    surfaces. Returns [(surface, index in surface, [p0, p1, p2])] and the vertex list."""
    verts, tris = [], []
    for s_no, s in enumerate(mesh['surfaces']):
        for j, t in enumerate(s['indices']):
            tris.append((s_no, j, tuple(t[n] + len(verts) for n in range(3))))
        verts.extend(s['positions'])
    return [(s, j, [verts[n] for n in t]) for s, j, t in tris], verts
