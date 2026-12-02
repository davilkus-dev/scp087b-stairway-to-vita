"""Tests for the static mesh converter (M2 step 4): tools/assets/xfile.py and mesh.py.

Small hand-written .x and .b3d files with exact expected vertices, indices and surface order,
the DeleD ";;," typo, material names with spaces, frames with transforms, a .b3d brush with the
second UV set, winding, texture links, the u16 limit and determinism; plus a check of every
shipped model through the independent reader (tests/mesh_reader.py).
"""
import math
import random
import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, mesh, pack, plan, uses, xfile  # noqa: E402
from assets.mesh import MeshError  # noqa: E402
import mesh_reader  # noqa: E402

TEXTURES = frozenset(['gfx/a.jpg.t9', 'gfx/b.jpg.t9', 'gfx/c.jpg.t9', 'gfx/lm0.jpg.t57',
                      'gfx/lm1.jpg.t57', 'gfx/glass.png.t11', 'gfx/grate.png.t15',
                      'gfx/map/d.jpg.t9', 'gfx/floor_tex.png.t9'])


def x_text(*parts, header='xof 0302txt 0032\r\n'):
    return (header + '\r\n'.join(parts) + '\r\n').encode('cp1252')


def material(name, rgba=(1, 1, 1, 1), texture=None, spaces=False):
    body = f'Material {name} {{\n{rgba[0]};{rgba[1]};{rgba[2]};{rgba[3]};;\n0.0;\n0;0;0;;\n0;0;0;;\n'
    if texture:
        body += f'TextureFileName {{\n"{texture}";\n}}\n'
    return body + '}'


def mesh_obj(verts, faces, mat_names, face_mats, uvs=None, name='Mesh1', typo=False, extra=''):
    """A Mesh with MeshMaterialList (by reference), MeshNormals and MeshTextureCoords. With
    ``typo`` the list separators are written the DeleD way (';;,')."""
    sep = ';;,' if typo else ';,'
    v = ',\n'.join(f'{x};{y};{z};' for x, y, z in verts) + ';'
    f = ',\n'.join(f'{len(t)};' + ','.join(str(i) for i in t) + ';' for t in faces) + ';'
    out = f'Mesh {name} {{\n{len(verts)};\n{v}\n{len(faces)};\n{f}\n'
    out += f'MeshMaterialList {{\n{len(mat_names)};\n{len(faces)};\n'
    out += ',\n'.join(str(i) for i in face_mats) + ';\n'
    out += ''.join('{ ' + n + ' }\n' for n in mat_names) + '}\n'
    out += f'MeshNormals {{\n{len(verts)};\n' + ',\n'.join(f'0;1;0{sep}' for _ in verts) + ';\n'
    out += f'{len(faces)};\n' + ',\n'.join(f'{len(t)};' + ','.join('0' for _ in t) + ';'
                                          for t in faces) + ';\n}\n'
    if uvs is not None:
        out += f'MeshTextureCoords {{\n{len(uvs)};\n' + ',\n'.join(
            f'{u};{w}{sep}' for u, w in uvs) + ';\n}\n'
    return out + extra + '}'


SQUARE = [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)]


def convert(data, original='GFX/room.x', mode='LoadMesh', textures=TEXTURES):
    r = mesh.convert_bytes(data, original, mode, textures)
    return r, mesh_reader.read_entry(r['data'], (r['meta0'], r['meta1']), textures)


class TestXFile(unittest.TestCase):
    def test_tokens_comments_and_references(self):
        objs = xfile.parse(x_text('// c1', '# c2', 'template Foo {\n <a-b>\n DWORD n;\n}',
                                  'Material m1 { 1;0.5;0;1;;0;0;0;0;;0;0;0;;\n}',
                                  'Mesh { 0;\n 0;\n MeshMaterialList { 1;0;;\n { m1 }\n}\n}'))
        self.assertEqual([o.type for o in objs], ['Material', 'Mesh'])
        self.assertEqual(objs[0].data[:4], [1, 0.5, 0, 1])
        ref = objs[1].children[0].children[0]
        self.assertEqual((type(ref).__name__, ref.name), ('XRef', 'm1'))

    def test_names_with_spaces(self):
        objs = xfile.parse(x_text('Material brickwall (4) { 1;1;1;1;;0;0;0;0;;0;0;0;;\n}'))
        self.assertEqual(objs[0].name, 'brickwall (4)')

    def test_not_a_text_x_file(self):
        for blob in (b'', b'xof 0302bin 0032 xx', b'xof 0302txt 0032\nMesh {', b'junk' * 10):
            with self.assertRaises(xfile.XError):
                xfile.parse(blob)

    def test_float32_rounding(self):
        self.assertEqual(xfile.f32(0.1), 0.10000000149011612)
        with self.assertRaises(xfile.XError):
            xfile.f32(1e39)


class TestXLoader(unittest.TestCase):
    def test_fan_triangulation_and_winding(self):
        # loader_x.cpp:273-284: a face (v0 v1 v2 v3 v4) is the fan (v0 v1 v2) (v0 v2 v3) (v0 v3 v4);
        # flip_tris is off for .x (identity loader matrix), so the order is the file's order.
        data = x_text(material('A', texture='a.jpg'),
                      mesh_obj(SQUARE + [(0.5, 0, 2)], [(0, 1, 2, 3, 4)], ['A'], [0]))
        r, m = convert(data)
        s = m['surfaces'][0]
        self.assertEqual(s['indices'], [(0, 1, 2), (0, 2, 3), (0, 3, 4)])
        self.assertEqual(s['positions'], [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1), (0.5, 0, 2)])

    def test_degenerate_faces_are_skipped(self):
        data = x_text(material('A', texture='a.jpg'),
                      mesh_obj(SQUARE, [(0, 1), (0, 1, 2)], ['A'], [0, 0]))
        _, m = convert(data)
        self.assertEqual(m['surfaces'][0]['indices'], [(0, 1, 2)])

    def test_surfaces_split_by_brush_in_material_list_order(self):
        # Faces use B, A, B. The brushes are ordered by Brush::operator< (memcmp of the render
        # state); the canvas pointer part is replaced by the creation rank (D-129), so the
        # surface order is the order of the materials in the list, not of the faces.
        verts = [(i, 0, 0) for i in range(6)]
        faces = [(0, 1, 2), (2, 3, 4), (4, 5, 0)]
        for order, first in ((['A', 'B'], 'a.jpg'), (['B', 'A'], 'b.jpg')):
            idx = {n: i for i, n in enumerate(order)}
            data = x_text(material('A', texture='a.jpg'), material('B', texture='b.jpg'),
                          mesh_obj(verts, faces, order, [idx['B'], idx['A'], idx['B']]))
            _, m = convert(data)
            self.assertEqual([s['textures'][0][1] for s in m['surfaces']],
                             [f'gfx/{first}.t9', 'gfx/' + ('b' if first == 'a.jpg' else 'a') +
                              '.jpg.t9'])
            by = {s['textures'][0][1]: s for s in m['surfaces']}
            a, b = by['gfx/a.jpg.t9'], by['gfx/b.jpg.t9']
            # vertices are added in the order the triangles use them; a vertex used by both
            # brushes exists in both surfaces
            self.assertEqual(a['positions'], [(2, 0, 0), (3, 0, 0), (4, 0, 0)])
            self.assertEqual(a['indices'], [(0, 1, 2)])
            self.assertEqual(b['positions'], [(0, 0, 0), (1, 0, 0), (2, 0, 0), (4, 0, 0),
                                              (5, 0, 0)])
            self.assertEqual(b['indices'], [(0, 1, 2), (3, 4, 0)])

    def test_equal_brushes_merge_across_meshes_and_materials(self):
        # Two materials with the same texture are one brush; two top-level Mesh objects add to
        # the same surface (endMesh: findSurface, meshloader.cpp:108-109). The second mesh's
        # vertices follow the first mesh's (surface->numVertices()).
        data = x_text(material('A', texture='a.jpg'), material('A2', texture='A.JPG'),
                      mesh_obj(SQUARE, [(0, 1, 2)], ['A'], [0], name='M1'),
                      mesh_obj([(5, 5, 5), (6, 5, 5), (6, 5, 6)], [(0, 1, 2)], ['A2'], [0],
                               name='M2'))
        _, m = convert(data)
        self.assertEqual(len(m['surfaces']), 1)
        s = m['surfaces'][0]
        self.assertEqual(s['indices'], [(0, 1, 2), (3, 4, 5)])
        self.assertEqual(s['positions'][3:], [(5, 5, 5), (6, 5, 5), (6, 5, 6)])

    def test_brush_colour_alpha_and_texture_rules(self):
        # parseMaterial (loader_x.cpp:129-140): colour from the material, alpha only if
        # non-zero, a texture forces colour (1,1,1). Untextured colours are stored as RGBA8.
        data = x_text(material('Plain', (0.5, 0.25, 1, 0.5)), material('Zero', (1, 0, 0, 0)),
                      material('Tex', (0.2, 0.3, 0.4, 1), texture='a.jpg'),
                      mesh_obj(SQUARE, [(0, 1, 2), (0, 2, 3), (1, 2, 3)],
                               ['Plain', 'Zero', 'Tex'], [0, 1, 2]))
        _, m = convert(data)
        got = {s['textures'][0][1] if s['textures'] else None: s for s in m['surfaces']}
        self.assertEqual(len(m['surfaces']), 3)
        plain = [s for s in m['surfaces'] if not s['textures'] and s['colour'][0] == 128][0]
        self.assertEqual((plain['colour'], plain['blend']), ((128, 64, 255, 128), 1))
        zero = [s for s in m['surfaces'] if not s['textures'] and s['colour'][0] == 255][0]
        self.assertEqual((zero['colour'], zero['blend']), ((255, 0, 0, 255), 0))
        self.assertEqual((got['gfx/a.jpg.t9']['colour'], got['gfx/a.jpg.t9']['blend']),
                         ((255, 255, 255, 255), 0))
        self.assertEqual(got['gfx/a.jpg.t9']['textures'][0], (0, 'gfx/a.jpg.t9', 2, 0))

    def test_deled_typo_and_clean_text_give_the_same_mesh(self):
        verts = [(0.5, 1, -2.25), (1, 2, 3), (-1, 0, 0.125)]
        a = x_text(material('A', texture='a.jpg'),
                   mesh_obj(verts, [(0, 1, 2)], ['A'], [0], uvs=[(0, 0), (1, 0), (1, 1)]))
        b = x_text(material('A', texture='a.jpg'),
                   mesh_obj(verts, [(0, 1, 2)], ['A'], [0], uvs=[(0, 0), (1, 0), (1, 1)],
                            typo=True))
        self.assertNotEqual(a, b)
        ra, rb = convert(a)[0], convert(b)[0]
        self.assertEqual(ra['data'], rb['data'])

    def test_material_names_with_spaces_and_duplicates(self):
        txt = x_text(material('brickwall (4)', texture='a.jpg'),
                     material('twin', texture='b.jpg'), material('twin', texture='b.jpg'),
                     mesh_obj(SQUARE, [(0, 1, 2), (0, 2, 3)], ['brickwall (4)', 'twin'],
                              [0, 1]))
        _, m = convert(txt)
        self.assertEqual([s['textures'][0][1] for s in m['surfaces']],
                         ['gfx/a.jpg.t9', 'gfx/b.jpg.t9'])
        clash = x_text(material('twin', texture='a.jpg'), material('twin', texture='b.jpg'),
                       mesh_obj(SQUARE, [(0, 1, 2)], ['twin'], [0]))
        with self.assertRaisesRegex(MeshError, 'two different Materials'):
            convert(clash)
        with self.assertRaisesRegex(MeshError, 'unknown object'):
            convert(x_text(mesh_obj(SQUARE, [(0, 1, 2)], ['nothere'], [0])))

    def test_uv_and_vertex_colours(self):
        data = x_text(material('A', texture='a.jpg'),
                      mesh_obj(SQUARE[:3], [(0, 1, 2)], ['A'], [0],
                               uvs=[(0.25, 0.5), (1, 0), (0, 1)],
                               extra='MeshVertexColors {\n3;\n0;1;0;0;1;;,\n1;0;1;0;1;;,\n'
                                     '2;0;0;1;1;;;\n}'))
        _, m = convert(data)
        s = m['surfaces'][0]
        self.assertEqual(s['uv0'], [(0.25, 0.5), (1, 0), (0, 1)])
        self.assertIsNone(s['uv1'])              # no texture selects set 2
        self.assertEqual(s['colours'], [(255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255)])
        _, white = convert(x_text(material('A', texture='a.jpg'),
                                  mesh_obj(SQUARE[:3], [(0, 1, 2)], ['A'], [0])))
        self.assertIsNone(white['surfaces'][0]['colours'])
        self.assertEqual(white['surfaces'][0]['uv0'], [(0.0, 0.0)] * 3)   # no coordinates: 0

    def test_bad_data_stops_the_build(self):
        with self.assertRaisesRegex(MeshError, 'uses vertex 9'):
            convert(x_text(material('A', texture='a.jpg'),
                           mesh_obj(SQUARE, [(0, 1, 9)], ['A'], [0])))
        with self.assertRaisesRegex(MeshError, 'material 1'):
            convert(x_text(material('A', texture='a.jpg'),
                           mesh_obj(SQUARE, [(0, 1, 2)], ['A'], [1])))
        with self.assertRaisesRegex(MeshError, 'animation'):
            convert(x_text(material('A', texture='a.jpg'),
                           mesh_obj(SQUARE, [(0, 1, 2)], ['A'], [0]), 'AnimationSet { }'))

    def test_empty_mesh_like_mapnothing(self):
        r, m = convert(x_text('Material mat_0 { 1;1;1;1;;0.0;0;0;0;;0;0;0;;\n}',
                              'Mesh {\n0;\n0;\nMeshMaterialList {\n1;\n0;\n{mat_0}\n}\n}'))
        self.assertEqual((m['vertices'], m['triangles'], len(m['surfaces'])), (0, 0, 0))


FRAMES = x_text(
    material('A', texture='a.jpg'), material('B', texture='b.jpg'),
    'Frame Outer {',
    'FrameTransformMatrix { -2;0;0;0;,0;2;0;0;,0;0;-2;0;,10;20;30;1;;; }',   # 180 deg about Y, x2
    mesh_obj([(1, 0, 0), (0, 1, 0), (0, 0, 1)], [(0, 1, 2)], ['B'], [0], name='MeshOuter'),
    'Frame Inner {',
    'FrameTransformMatrix { 1;0;0;0;,0;1;0;0;,0;0;1;0;,0.5;0;0;1;;; }',
    mesh_obj([(0, 0, 0), (1, 1, 1), (2, 2, 2)], [(0, 1, 2)], ['A'], [0], name='MeshInner'),
    '}',
    '}',
    mesh_obj([(7, 7, 7), (8, 8, 8), (9, 9, 9)], [(0, 1, 2)], ['A'], [0], name='MeshRoot'))


class TestFrames(unittest.TestCase):
    def test_loadmesh_collapses_the_hierarchy(self):
        # bbblitz3d.cpp:164-174 collapseMesh: children first (depth first), the node itself last;
        # each mesh is transformed by its world transform, then added (meshmodel.cpp:51-71).
        # Outer = 180 degrees about Y, scale 2, translation (10,20,30): (x,y,z) -> (-2x+10, 2y+20,
        # -2z+30). Inner is a translation of (0.5,0,0) inside Outer: world = Outer * Inner.
        _, m = convert(FRAMES)
        self.assertEqual(m['load'], 0)
        self.assertEqual(len(m['nodes']), 1)
        by = {s['textures'][0][1]: s for s in m['surfaces']}
        # surface order: Inner (brush A) is collapsed first, then Outer (brush B), then the root
        # mesh, whose brush A merges into the A surface created by Inner
        self.assertEqual([s['textures'][0][1] for s in m['surfaces']],
                         ['gfx/a.jpg.t9', 'gfx/b.jpg.t9'])
        self.assertEqual(by['gfx/b.jpg.t9']['positions'], [(8, 20, 30), (10, 22, 30),
                                                           (10, 20, 28)])
        a = by['gfx/a.jpg.t9']
        self.assertEqual(a['positions'][:3], [(9, 20, 30), (7, 22, 28), (5, 24, 26)])
        self.assertEqual(a['positions'][3:], [(7, 7, 7), (8, 8, 8), (9, 9, 9)])
        self.assertEqual(a['indices'], [(0, 1, 2), (3, 4, 5)])

    def test_loadanimmesh_keeps_the_hierarchy(self):
        r, m = convert(FRAMES, mode='LoadAnimMesh')
        self.assertTrue(r['path'].endswith('.x.h'))
        self.assertEqual(m['load'], 1)
        self.assertEqual([n['name'] for n in m['nodes']], ['', 'Outer', 'Inner'])
        self.assertEqual([n['parent'] for n in m['nodes']], [-1, 0, 1])
        # the root mesh belongs to node 0, then Outer's, then Inner's
        self.assertEqual([n['count'] for n in m['nodes']], [1, 1, 1])
        outer = m['nodes'][1]
        # Entity::setLocalTform: position, scale from the row lengths, rotation from matrixQuat
        self.assertEqual((outer['pos'], outer['scale'], outer['rot']),
                         ((10, 20, 30), (2, 2, 2), (0, 0, 1, 0)))
        # vertices stay in the node's own space
        self.assertEqual(m['surfaces'][2]['positions'], [(0, 0, 0), (1, 1, 1), (2, 2, 2)])

    def test_collapse_order_with_several_children(self):
        data = x_text(
            material('A', texture='a.jpg'), material('B', texture='b.jpg'),
            material('C', texture='c.jpg'),
            'Frame F1 {', mesh_obj(SQUARE[:3], [(0, 1, 2)], ['C'], [0]), '}',
            'Frame F2 {', mesh_obj(SQUARE[:3], [(0, 1, 2)], ['B'], [0]),
            'Frame F2a {', mesh_obj(SQUARE[:3], [(0, 1, 2)], ['A'], [0]), '}', '}')
        _, m = convert(data)
        self.assertEqual([s['textures'][0][1] for s in m['surfaces']],
                         ['gfx/c.jpg.t9', 'gfx/a.jpg.t9', 'gfx/b.jpg.t9'])

    def test_negative_zero_and_identity_shortcut(self):
        # t*v with the identity transform is ((x*1 + y*0) + z*0) + 0; the shortcut in
        # transform_node must give the same bits for every vector, including -0.0.
        rnd = random.Random(7)
        vals = [0.0, -0.0, 1.5, -2.25, 1e-38, -3e30, 0.1, 123456.789]
        for _ in range(500):
            v = tuple(xfile.f32(rnd.choice(vals) if rnd.random() < .5 else rnd.uniform(-9, 9))
                      for _ in range(3))
            full = mesh.t_vec(mesh.IDENTITY_T, v)
            short = tuple(c + 0.0 for c in v)
            self.assertEqual([struct.pack('<f', c) for c in full],
                             [struct.pack('<f', c) for c in short], v)
        data = x_text(material('A', texture='a.jpg'),
                      mesh_obj([(-0.0, 1, -0.0), (1, -0.0, 2), (2, 2, 2)], [(0, 1, 2)],
                               ['A'], [0]))
        _, m = convert(data)
        self.assertEqual(struct.pack('<3f', *m['surfaces'][0]['positions'][0]),
                         struct.pack('<3f', 0.0, 1.0, 0.0))

    def test_set_local_tform_goes_through_scale_and_quaternion(self):
        # A mirrored matrix (determinant -1, like the root frame of spider.x) is not kept as a
        # mirror: scale is the row length and the rotation comes from matrixQuat, which
        # orthogonalises first (entity.cpp:150-155, geom.h:526-556).
        n = mesh.Node()
        n.set_local_tform((((1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0)), mesh.ZERO))
        self.assertEqual(n.scl, (1.0, 1.0, 1.0))
        w, (x, y, z) = n.rot
        self.assertAlmostEqual(w, 0.0, places=6)
        self.assertAlmostEqual(y, math.sqrt(.5), places=6)
        self.assertAlmostEqual(z, math.sqrt(.5), places=6)
        # the rebuilt transform maps (1,0,0) to (-1,0,0), not to (1,0,0) as the file's matrix does
        out = mesh.t_vec(n.local_tform(), (1.0, 0.0, 0.0))
        self.assertAlmostEqual(out[0], -1.0, places=6)


def b3d_chunk(tag, payload):
    return tag + struct.pack('<I', len(payload)) + payload


def b3d_string(s):
    return s.encode('cp1252') + b'\0'


def b3d_file(textures, brushes, nodes):
    texs = b''.join(b3d_string(n) + struct.pack('<ii2f2ff', fl, bl, 0, 0, 1, 1, 0)
                    for n, fl, bl in textures)
    brus = struct.pack('<i', 2) + b''.join(
        b3d_string('b') + struct.pack('<4ffii', *col, 0.0, blend, fx) + struct.pack('<2i', *ids)
        for col, blend, fx, ids in brushes)
    return b3d_chunk(b'BB3D', struct.pack('<i', 1) + b3d_chunk(b'TEXS', texs) +
                     b3d_chunk(b'BRUS', brus) + nodes)


def b3d_node(name, pos, children=b'', rot=(1, 0, 0, 0), scl=(1, 1, 1)):
    return b3d_chunk(b'NODE', b3d_string(name) + struct.pack('<3f3f4f', *pos, *scl, *rot) +
                     children)


def b3d_mesh(verts, tris_by_brush, flags=0, sets=2):
    """verts: (x, y, z, [rgba], [(u, v) per set]); tris_by_brush: [(brush_id, [(a, b, c)])]."""
    vb = struct.pack('<3i', flags, sets, 2)
    for x, y, z, rgba, uvs in verts:
        vb += struct.pack('<3f', x, y, z)
        if flags & 2:
            vb += struct.pack('<4f', *rgba)
        for u, v in uvs:
            vb += struct.pack('<2f', u, v)
    out = struct.pack('<i', -1) + b3d_chunk(b'VRTS', vb)
    for brush, tris in tris_by_brush:
        out += b3d_chunk(b'TRIS', struct.pack('<i', brush) + b''.join(
            struct.pack('<3i', *t) for t in tris))
    return b3d_chunk(b'MESH', out)


class TestB3DLoader(unittest.TestCase):
    TEX = [('a.jpg', 1, 2), ('lm0.jpg', 0x10031, 2), ('lm1.jpg', 0x10031, 2), ('b.jpg', 1, 2)]
    BRU = [((1, 1, 1, 1), 1, 0, (0, 1)), ((1, 1, 1, 1), 1, 0, (3, 2)),
           ((1, 1, 1, 1), 1, 0, (3, -1))]

    def model(self):
        tri = [(0, 1, 2)]
        v = [(0, 0, 0, None, [(0, 0), (.5, .5)]), (1, 0, 0, None, [(1, 0), (.25, .75)]),
             (0, 1, 0, None, [(0, 1), (1, 1)])]
        kids = (b3d_node('A', (1, 0, 0), b3d_mesh(v, [(0, tri)])) +
                b3d_node('B', (0, 2, 0), b3d_mesh(v, [(2, tri), (1, tri)])))
        return b3d_file(self.TEX, self.BRU, b3d_node('root', (10, 0, 0), kids))

    def test_second_uv_set_texture_names_and_node_order(self):
        r, m = convert(self.model(), 'GFX/ending.b3d')
        self.assertTrue(r['path'].endswith('.b3d.m'))
        names = [[t[1] for t in s['textures']] for s in m['surfaces']]
        # A's surface first (A is collapsed before B); B's two brushes are ordered by the
        # first texture's creation rank (a.jpg=1, b.jpg=4): (b.jpg only) and (b.jpg + lm1)
        # differ in the second slot, which compares after the first.
        self.assertEqual(names[0], ['gfx/a.jpg.t9', 'gfx/lm0.jpg.t57'])
        self.assertEqual(sorted(map(len, names[1:])), [1, 2])
        lm = m['surfaces'][0]
        self.assertEqual(lm['textures'], [(0, 'gfx/a.jpg.t9', 2, 0),
                                          (1, 'gfx/lm0.jpg.t57', 2, 1)])     # TEX_COORDS2 = 1
        self.assertEqual(lm['uv0'], [(0, 0), (1, 0), (0, 1)])
        self.assertEqual(lm['uv1'], [(.5, .5), (.25, .75), (1, 1)])
        self.assertEqual(lm['positions'], [(11, 0, 0), (12, 0, 0), (11, 1, 0)])   # root + A
        for s in m['surfaces'][1:]:
            self.assertIsNone(s['uv1'] if len(s['textures']) == 1 else None)
            self.assertEqual(s['positions'][0], (10, 2, 0))                       # root + B
        one_tex = [s for s in m['surfaces'] if len(s['textures']) == 1][0]
        self.assertIsNone(one_tex['uv1'])
        # brush blend 1 (alpha) without a transparent texture is the opaque state, blend 0
        self.assertEqual({s['blend'] for s in m['surfaces']}, {0})

    def test_vertex_colour_and_clamped_truncated_conversion(self):
        # readColor (loader_b3d.cpp:74-80): clamp to 0..1, then int(x*255) truncates
        v = [(0, 0, 0, (1, .5, 2, 1), [(0, 0)]), (1, 0, 0, (0, 0, -1, .5), [(1, 0)]),
             (0, 1, 0, (1, 1, 1, 1), [(0, 1)])]
        data = b3d_file(self.TEX, self.BRU, b3d_node('root', (0, 0, 0),
                                                     b3d_mesh(v, [(2, [(0, 1, 2)])], flags=2,
                                                              sets=1)))
        _, m = convert(data, 'GFX/ending.b3d')
        self.assertEqual(m['surfaces'][0]['colours'], [(255, 127, 255, 255), (0, 0, 0, 127),
                                                       (255, 255, 255, 255)])
        self.assertIsNone(m['surfaces'][0]['uv1'])      # one set stored, no texture picks set 2

    def test_brush_blend_and_alpha_rules(self):
        # Brush::getBlend (brush.cpp:197-230)
        def blend_of(tex_flags, brush_blend, alpha=1.0, fx=0):
            textures = [('glass.png', tex_flags, 2)] if tex_flags & 2 else [('a.jpg', tex_flags, 2)]
            data = b3d_file(textures, [((1, 1, 1, alpha), brush_blend, fx, (0, -1))],
                            b3d_node('root', (0, 0, 0), b3d_mesh(
                                [(0, 0, 0, None, [(0, 0)]), (1, 0, 0, None, [(0, 0)]),
                                 (0, 1, 0, None, [(0, 0)])], [(0, [(0, 1, 2)])], sets=1)))
            tex = TEXTURES | {'gfx/glass.png.t11', 'gfx/a.jpg.t9'}
            return convert(data, 'GFX/m.b3d', textures=tex)[1]['surfaces'][0]
        self.assertEqual(blend_of(1, 1)['blend'], 0)                    # alpha brush, opaque tex
        self.assertEqual(blend_of(3, 1)['blend'], 1)                    # transparent texture
        self.assertEqual(blend_of(3, 0)['blend'], 1)                    # single transparent tex
        self.assertEqual(blend_of(1, 3)['blend'], 3)                    # add stays
        self.assertEqual(blend_of(1, 0, alpha=0.5)['blend'], 1)         # entity alpha < 1
        self.assertEqual(blend_of(1, 0, fx=0x20)['blend'], 1)           # vertex alpha
        masked = b3d_file([('grate.png', 4, 2)], [((1, 1, 1, 1), 0, 0, (0, -1))],
                          b3d_node('root', (0, 0, 0), b3d_mesh(
                              [(0, 0, 0, None, [(0, 0)])] * 3, [(0, [(0, 1, 2)])], sets=1)))
        s = convert(masked, 'GFX/m.b3d')[1]['surfaces'][0]
        self.assertEqual((s['fx'], s['blend'], s['textures'][0][1]), (0x2000, 0,
                                                                      'gfx/grate.png.t15'))

    def test_unsupported_b3d_content_stops_the_build(self):
        v = [(0, 0, 0, None, [(0, 0)])] * 3
        bone = b3d_chunk(b'BONE', b'')
        data = b3d_file(self.TEX, self.BRU, b3d_node('root', (0, 0, 0), b3d_mesh(
            v, [(0, [(0, 1, 2)])], sets=1) + bone))
        with self.assertRaisesRegex(MeshError, 'BONE after another chunk'):
            convert(data, 'GFX/m.b3d')
        # a chunk the original skips silently is not accepted (D-015)
        data = b3d_file(self.TEX, self.BRU, b3d_node('root', (0, 0, 0), b3d_chunk(b'XXXX', b'')))
        with self.assertRaisesRegex(MeshError, 'unknown chunk'):
            convert(data, 'GFX/m.b3d')
        # animation on a file without a skinned mesh
        data = b3d_file(self.TEX, self.BRU, b3d_node('root', (0, 0, 0), b3d_chunk(
            b'ANIM', struct.pack('<iif', 0, 10, 60.0))))
        with self.assertRaisesRegex(MeshError, 'ANIM but no skinned mesh'):
            convert(data, 'GFX/m.b3d')
        moved = struct.pack('<ii2f2ff', 1, 2, 0.5, 0, 1, 1, 0)
        tex = b3d_chunk(b'TEXS', b3d_string('a.jpg') + moved)
        data = b3d_chunk(b'BB3D', struct.pack('<i', 1) + tex + b3d_node('r', (0, 0, 0)))
        with self.assertRaisesRegex(MeshError, 'texture matrix'):
            convert(data, 'GFX/m.b3d')
        with self.assertRaisesRegex(MeshError, 'truncated|past the end'):
            convert(self.model()[:-10], 'GFX/m.b3d')


class TestLinksAndLimits(unittest.TestCase):
    def test_every_texture_must_have_an_entry(self):
        data = x_text(material('A', texture='a.jpg'), mesh_obj(SQUARE, [(0, 1, 2)], ['A'], [0]))
        with self.assertRaisesRegex(MeshError, r'gfx/a\.jpg\.t9'):
            convert(data, textures=frozenset(['gfx/b.jpg.t9']))
        # the flags are part of the name: a model brush needs the .t9 entry
        with self.assertRaisesRegex(MeshError, 'do not exist'):
            convert(data, textures=frozenset(['gfx/a.jpg.t11']))

    def test_texture_is_looked_up_next_to_the_model_by_base_name(self):
        # cachedtexture.cpp:105-108: model folder + lower-cased base name; a stored directory is
        # dropped (loader_x.cpp:138 passes the stored name, Windows paths included)
        data = x_text(material('D', texture='C:\\Dev\\Textures\\D.JPG'),
                      mesh_obj(SQUARE, [(0, 1, 2)], ['D'], [0]))
        _, m = convert(data, 'GFX\\map\\thing.x'.replace('\\', '/'))
        self.assertEqual(m['surfaces'][0]['textures'][0][1], 'gfx/map/d.jpg.t9')
        data = x_text(material('F', texture='Floor Tex.png'),
                      mesh_obj(SQUARE, [(0, 1, 2)], ['F'], [0]))
        _, m = convert(data)
        self.assertEqual(m['surfaces'][0]['textures'][0][1], 'gfx/floor_tex.png.t9')

    def test_u16_limit(self):
        def big(n_verts):
            tris = [(i, i + 1, i + 2) for i in range(0, n_verts - 2, 3)]
            verts = [(i, 0, 0) for i in range(n_verts)]
            return x_text(material('A', texture='a.jpg'), mesh_obj(verts, tris, ['A'],
                                                                  [0] * len(tris)))
        r = mesh.convert_bytes(big(65535), 'GFX/big.x', 'LoadMesh', TEXTURES)
        self.assertEqual(r['stats']['max_surface_vertices'], 65535)
        mesh_reader.read_entry(r['data'], None, TEXTURES)
        with self.assertRaisesRegex(MeshError, r'65538 vertices.*limit is 65535'):
            mesh.convert_bytes(big(65538), 'GFX/big.x', 'LoadMesh', TEXTURES)

    def test_vertices_are_not_welded(self):
        # the same position listed twice stays two vertices; unused vertices are dropped (only
        # vertices a triangle uses are added, meshloader.cpp:113-122)
        verts = [(0, 0, 0), (0, 0, 0), (1, 0, 0), (9, 9, 9), (0, 1, 0)]
        data = x_text(material('A', texture='a.jpg'),
                      mesh_obj(verts, [(0, 2, 4), (1, 2, 4)], ['A'], [0, 0]))
        _, m = convert(data)
        s = m['surfaces'][0]
        self.assertEqual(len(s['positions']), 4)
        self.assertNotIn((9, 9, 9), s['positions'])
        self.assertEqual(s['indices'], [(0, 1, 2), (3, 1, 2)])

    def test_collision_order_comes_from_the_same_entry(self):
        data = x_text(material('A', texture='a.jpg'), material('B', texture='b.jpg'),
                      mesh_obj(SQUARE, [(0, 1, 2), (0, 2, 3), (1, 2, 3)], ['A', 'B'],
                               [1, 0, 1]))
        _, m = convert(data)
        tris, verts = mesh_reader.collision_triangles(m)
        # meshmodel.cpp:138-155: surfaces in order (A, then B), triangles in order, indices
        # offset by the vertices of earlier surfaces
        self.assertEqual([(s, j) for s, j, _ in tris], [(0, 0), (1, 0), (1, 1)])
        self.assertEqual(len(verts), 3 + 4)       # A: 3 vertices, B: 4
        self.assertEqual(tris[0][2], [(0, 0, 0), (1, 0, 1), (0, 0, 1)])


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestShippedModels(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.items, cls.report = plan.build_plan()
        # entry names the texture converter makes (uses.collect is what it is driven by)
        cls.textures = {uses.entry_path(u.file, u.kind, u.flags)
                        for found in cls.report['uses'].values() for u in found
                        if u.kind == 'texture'}
        cls.todo = [i for i in cls.items if plan.pack_type(i.path) == 'mesh']
        cls.disk = cli._media_files(plan.GAME_DIR)
        cls.results = cli._convert_meshes(cls.items, cls.report, cls.textures, 1, cls.disk)

    def test_what_is_converted(self):
        self.assertEqual(len(self.todo), 49)         # 47 .x + endingScene.b3d + mental.b3d
        self.assertIn('gfx/npc/mental.b3d', {i.path for i in self.todo})
        self.assertEqual(plan.pack_type('gfx/npc/mental.b3d'), 'mesh')
        modes = {k: [u.mode for u in v] for k, v in self.report['mesh_uses'].items()}
        self.assertEqual(modes['GFX/map/spider.x'], ['LoadAnimMesh'])
        self.assertEqual(modes['GFX/npc/mental.b3d'], ['LoadAnimMesh'])
        self.assertEqual(sum(m == ['LoadMesh'] for m in modes.values()), 47)

    def test_every_entry_passes_the_independent_reader(self):
        total_v = total_t = 0
        for it in self.todo:
            (e,) = self.results[(it.pack, it.path)]
            m = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), self.textures)
            total_v += m['vertices']
            total_t += m['triangles']
            tris, verts = mesh_reader.collision_triangles(m)
            self.assertEqual((len(tris), len(verts)), (m['triangles'], m['vertices']))
            self.assertLessEqual(max((len(s['positions']) for s in m['surfaces']), default=0),
                                 65535, it.path)
        self.assertEqual((total_v, total_t), (52105 + 3348, 32182 + 5412))   # + mental.b3d

    def test_known_shapes(self):
        def get(path):
            (e,) = self.results[('game', path)]
            return e, mesh_reader.read_entry(e['data'], None, self.textures)
        e, m = get('gfx/endingscene.b3d')
        self.assertEqual((len(m['surfaces']), m['vertices'], m['triangles']), (17, 4663, 2813))
        self.assertTrue(all(len(s['textures']) == 2 and s['uv1'] is not None
                            and s['textures'][1][1].endswith('.t57')
                            and s['textures'][1][3] == 1 for s in m['surfaces']))
        e, m = get('gfx/map/spider.x')
        self.assertEqual([n['name'] for n in m['nodes']], ['', 'Root', 'Spider_Armature', 'Spider'])
        self.assertEqual((m['load'], m['vertices'], m['triangles']), (1, 4308, 2136))
        e, m = get('gfx/mapnothing.x')
        self.assertEqual((m['vertices'], m['triangles'], len(m['surfaces'])), (0, 0, 0))
        e, m = get('gfx/map20.x')
        self.assertEqual((m['vertices'], m['triangles']), (2989, 1769))
        # no vertex colours anywhere and one UV set only in endingScene
        for it in self.todo:
            (e,) = self.results[(it.pack, it.path)]
            attrs = e['stats']['vertex_attrs']
            self.assertEqual('colour' in attrs, False, it.path)
            self.assertEqual('uv1' in attrs, it.path == 'gfx/endingscene.b3d', it.path)

    def test_triangles_match_a_second_reading_of_the_source_text(self):
        # Independent of xfile.py: pull the numbers of each Mesh block out of the raw text with a
        # regex, fan-triangulate the faces, and compare the multiset of position triples with
        # what the entry holds (the surface split and vertex copying must not lose or add one).
        import collections
        import re
        num = re.compile(r'-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?')
        game = plan.GAME_DIR
        checked = 0
        for it in self.todo:
            if not it.path.endswith('.x') or 'spider' in it.path:
                continue
            text = (game / it.original).read_text(encoding='cp1252')
            want = collections.Counter()
            for m in re.finditer(r'(?m)^Mesh\b[^{\n]*\{', text):
                block = text[m.end():]
                block = block[:re.search(r'[A-Za-z]', block).start()]
                n = [float(x) for x in num.findall(block)]
                nv = int(n[0])
                verts = [tuple(xfile.f32(c) + 0.0 for c in n[1 + 3 * k:4 + 3 * k])
                         for k in range(nv)]
                pos = 1 + 3 * nv
                n_faces = int(n[pos])
                pos += 1
                for _ in range(n_faces):
                    cnt = int(n[pos])
                    idx = [int(x) for x in n[pos + 1:pos + 1 + cnt]]
                    pos += cnt + 1
                    for j in range(2, cnt):
                        want[(verts[idx[0]], verts[idx[j - 1]], verts[idx[j]])] += 1
            (e,) = self.results[(it.pack, it.path)]
            m = mesh_reader.read_entry(e['data'], None, self.textures)
            got = collections.Counter()
            for s_ in m['surfaces']:
                for a, b, c in s_['indices']:
                    got[(s_['positions'][a], s_['positions'][b], s_['positions'][c])] += 1
            self.assertEqual(got, want, it.path)
            checked += sum(want.values())
        self.assertEqual(checked, 32182 - 2813 - 2136)       # all but endingScene and spider

    def test_spider_world_transform_against_double_precision(self):
        # Spider.x is a chain of three frames (reflection-like root, scale 20 + translation,
        # translation). Collapsing it as LoadMesh would give world(v) = Root(Armature(Spider(v))):
        # Root maps (x, y, z) to (-x, z, y) (a rotation: the stored matrix swaps y and z, which
        # Blitz cannot keep as a mirror), Armature is 20*v + (0, .24223, 41.00544), Spider is
        # v + (0, .012111, -2.050272). Checked here in double precision against the float32 code.
        data = (plan.GAME_DIR / 'GFX/map/spider.x').read_bytes()
        collapsed = mesh_reader.read_entry(mesh.convert_bytes(
            data, 'GFX/map/spider.x', 'LoadMesh', self.textures)['data'])
        kept = mesh_reader.read_entry(mesh.convert_bytes(
            data, 'GFX/map/spider.x', 'LoadAnimMesh', self.textures)['data'])
        (a,), (b,) = collapsed['surfaces'], kept['surfaces']
        self.assertEqual(a['indices'], b['indices'])
        worst = 0.0
        for (x, y, z), (lx, ly, lz) in zip(a['positions'], b['positions']):
            px, py, pz = lx, ly + 0.012111, lz - 2.050272
            qx, qy, qz = 20 * px, 20 * py + 0.24223, 20 * pz + 41.00544
            want = (-qx, qz, qy)
            scale = max(abs(qx), abs(qy), abs(qz), 1.0)
            worst = max(worst, max(abs(w - g) for w, g in zip(want, (x, y, z))) / scale)
        self.assertLess(worst, 1e-6)       # measured 2.5e-7: float32 rounding of three transforms

    def test_same_bytes_for_any_number_of_jobs(self):
        again = cli._convert_meshes(self.items, self.report, self.textures, 3, self.disk)
        for key, results in self.results.items():
            self.assertEqual([r['data'] for r in results], [r['data'] for r in again[key]], key)


class TestPackIntegration(unittest.TestCase):
    def test_type_and_versions(self):
        self.assertEqual(pack.TYPE_NAMES[pack.TYPE_MESH], 'mesh')
        self.assertEqual(pack.TYPE_MESH, 4)
        from assets import PIPELINE_VERSION
        self.assertEqual(PIPELINE_VERSION, 5)
        self.assertEqual(mesh.MESH_VERSION, 2)


if __name__ == '__main__':
    unittest.main()
