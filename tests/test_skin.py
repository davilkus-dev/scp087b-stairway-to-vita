"""Tests for the skinned mesh converter (M2 step 5, D-130): tools/assets/mesh.py.

A small hand-written skinned .b3d (3 bones, a vertex with 5 influences, keys on some frames only,
two KEYS chunks that overlap) with exact expected bones, weights, key tracks, inverse bind
transforms and poses; the texture rules of a missing file; every case that must stop the build;
determinism; and the real ``mental.b3d`` through the independent reader and the test-only pose
evaluator (tests/skin_pose.py), including the bounding box per frame.
"""
import math
import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, mesh, plan, uses  # noqa: E402
from assets.mesh import MeshError  # noqa: E402
from assets.xfile import f32  # noqa: E402
import mesh_reader  # noqa: E402
import skin_pose  # noqa: E402
from test_mesh import b3d_chunk, b3d_string  # noqa: E402

DISK = frozenset(['gfx/npc/tex.png'])
TEX_ENTRY = f'gfx/npc/tex.png.t{uses.effective_flags(1)}'
S = math.sqrt(0.5)


def keys_chunk(flags, keys):
    """keys: [(frame, [values...])] with the values of the kinds in ``flags`` in file order."""
    body = struct.pack('<i', flags)
    for frame, vals in keys:
        body += struct.pack('<i', frame) + struct.pack(f'<{len(vals)}f', *vals)
    return b3d_chunk(b'KEYS', body)


def bone_chunk(pairs):
    return b3d_chunk(b'BONE', b''.join(struct.pack('<if', v, w) for v, w in pairs))


def node(name, pos, children=b'', rot=(1, 0, 0, 0), scl=(1, 1, 1)):
    return b3d_chunk(b'NODE', b3d_string(name) + struct.pack('<3f3f4f', *pos, *scl, *rot) +
                     children)


def mesh_chunk(verts, tris, normals=True):
    vb = struct.pack('<3i', 1 if normals else 0, 1, 2)
    for x, y, z in verts:
        vb += struct.pack('<3f', x, y, z) + (struct.pack('<3f', 0, 1, 0) if normals else b'')
        vb += struct.pack('<2f', x / 10, y / 10)
    return b3d_chunk(b'MESH', struct.pack('<i', -1) + b3d_chunk(b'VRTS', vb) + b3d_chunk(
        b'TRIS', struct.pack('<i', 0) + b''.join(struct.pack('<3i', *t) for t in tris)))


def model(root_children=None, tex_name='tex.png', anim=(0, 12, 30.0), verts=None, tris=None,
          bones=None, extra_root=b'', seqs=True):
    """Root 'mesh' (MESH + ANIM) with bone b1 (child b2) and bone b3; see ``expected`` below."""
    verts = verts if verts is not None else [(1, 1, 0), (2, 0, 0), (0, 3, 0), (5, 5, 5),
                                             (9, 9, 9)]
    tris = tris if tris is not None else [(0, 1, 2), (2, 1, 3)]
    b1 = bone_chunk([(0, 0.4), (0, 0.05), (1, 0.5)])
    b2 = bone_chunk([(0, 0.3), (0, 0.15), (1, 0.5), (2, 0.5)])
    b3 = bone_chunk([(0, 0.1), (4, 1.0)])
    if bones:
        b1, b2, b3 = bones
    kids = node('b1', (1, 0, 0),
                b1 + keys_chunk(1, [(0, (1, 0, 0)), (10, (1, 2, 0))]) +
                keys_chunk(4, [(2, (1, 0, 0, 0)), (6, (0.5, 0.5, 0.5, 0.5))]) +
                keys_chunk(1, [(10, (1, 3, 0))]) +                       # replaces frame 10
                node('b2', (0, 1, 0),
                     b2 + keys_chunk(7, [(2, (0, 1, 0, 2, 1, 1, 1, 0, 0, 0)),
                                         (8, (0, 3, 0, 2, 1, 1, S, 0, 0, S))]),
                     scl=(2, 1, 1))) + node('b3', (0, 0, 5), b3)
    if root_children is not None:
        kids = root_children
    root = node('mesh', (0, 0, 0), mesh_chunk(verts, tris) +
                (b3d_chunk(b'ANIM', struct.pack('<iif', *anim)) if anim else b'') +
                (b3d_chunk(b'SEQS', b3d_string('Animation') + struct.pack('<3i', 1, 12, 0))
                 if seqs else b'') + extra_root + kids)
    return file_with(root, tex_name)


def file_with(root, tex_name='tex.png'):
    texs = b3d_string(tex_name) + struct.pack('<ii2f2ff', 1, 2, 0, 0, 1, 1, 0)
    brus = struct.pack('<i', 1) + b3d_string('m') + struct.pack('<4ffii', .8, .8, .8, 1, 0, 1, 0) + \
        struct.pack('<i', 0)
    return b3d_chunk(b'BB3D', struct.pack('<i', 1) + b3d_chunk(b'TEXS', texs) +
                     b3d_chunk(b'BRUS', brus) + root)


def convert(data, original='GFX/npc/m.b3d', textures=frozenset([TEX_ENTRY]), disk=DISK):
    r = mesh.convert_bytes(data, original, 'LoadAnimMesh', textures, disk)
    return r, mesh_reader.read_entry(r['data'], (r['meta0'], r['meta1']), textures)


class TestFixture(unittest.TestCase):
    def setUp(self):
        self.r, self.m = convert(model(), textures=frozenset([TEX_ENTRY]))

    def test_nodes_in_load_order_with_loaded_transforms(self):
        # loader_b3d.cpp:248-316: children are appended as they finish; the entry keeps what
        # Entity holds (position, scale, rotation quaternion w x y z)
        m = self.m
        self.assertEqual([(n['name'], n['parent']) for n in m['nodes']],
                         [('mesh', -1), ('b1', 0), ('b2', 1), ('b3', 0)])
        self.assertEqual(m['nodes'][2]['scale'], (2.0, 1.0, 1.0))
        self.assertEqual(m['nodes'][2]['pos'], (0.0, 1.0, 0.0))
        self.assertEqual(m['nodes'][1]['rot'], (1.0, 0.0, 0.0, 0.0))
        self.assertEqual(m['load'], 1)

    def test_bones_weights_and_the_vertex_with_five_influences(self):
        # v0 gets (b1 .4) (b1 .05) (b2 .3) (b2 .15) (b3 .1): insertion keeps the four largest in
        # descending order, a smaller or equal weight goes behind (meshloader.cpp:49-62); .05 is
        # dropped; the rest is divided by its sum .95 (:98-100)
        s = self.m['surfaces'][0]
        self.assertEqual(s['bones'], [(1, 2, 2, 3), (1, 2, 255, 255), (2, 255, 255, 255),
                                      (255, 255, 255, 255)])
        # largest remainder: 107.37 80.53 40.26 26.84 -> 107 81 40 27 (sum 255)
        self.assertEqual(s['weights'], [(107, 81, 40, 27), (128, 127, 0, 0), (255, 0, 0, 0),
                                        (0, 0, 0, 0)])
        # the equal weights of v1 keep the file order (.5 > .5 is false: b2 goes behind b1)
        # and every stored weight is within 1/255 of what Blitz holds in float
        t = f32(1.0) / f32(f32(f32(f32(f32(0.4) + f32(0.3)) + f32(0.15)) + f32(0.1)))
        want = [f32(f32(w) * f32(t)) for w in (0.4, 0.3, 0.15, 0.1)]
        for q, w in zip(s['weights'][0], want):
            self.assertLess(abs(q / 255 - w), 1 / 255)
        sk = self.r['stats']['skin']
        self.assertEqual((sk['vertices_over_4_influences'], sk['vertices_losing_influences'],
                          sk['max_influences_in_file']), (1, 1, 5))
        self.assertEqual(sk['vertices_by_kept_influences'], {'0': 1, '1': 1, '2': 1, '4': 1})
        self.assertLessEqual(sk['weight_u8_max_error'], 1 / 255)

    def test_unused_vertex_is_dropped_with_its_bone_data(self):
        # v4 (bone b3 weight 1) is in no triangle; endMesh copies only used vertices
        s = self.m['surfaces'][0]
        self.assertEqual(len(s['positions']), 4)
        self.assertEqual(s['positions'][3], (5.0, 5.0, 5.0))
        self.assertEqual(self.m['vertices'], 4)
        self.assertEqual(s['indices'], [(0, 1, 2), (2, 1, 3)])

    def test_inverse_bind_is_the_inverse_of_the_loaded_world_transform(self):
        # meshmodel.cpp:206-208 ``-bones[k]->getWorldTform()``; b2 is scaled (2,1,1) at (0,1,0)
        # under b1 at (1,0,0): world = diag(2,1,1), (1,1,0); inverse = diag(.5,1,1), (-.5,-1,0)
        objs = self.m['skin']['objects']
        self.assertEqual([o['node'] for o in objs], [0, 1, 2, 3])          # mesh, then BONE order
        I3 = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
        want = [(I3, (0.0, 0.0, 0.0)), (I3, (-1.0, 0.0, 0.0)),
                (((0.5, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)), (-0.5, -1.0, 0.0)),
                (I3, (0.0, 0.0, -5.0))]
        for o, (m3, v) in zip(objs, want):
            self.assertEqual((o['inverse'][0:3], o['inverse'][3]), (m3, v))

    def test_key_tracks_as_blitz_holds_them(self):
        # two KEYS chunks on b1 merge into one Animation (setKey = ``keys[time]=value``); a later
        # chunk replaces the same frame; each kind is its own sorted map; frames need not match
        o = self.m['skin']['objects']
        self.assertEqual(o[1]['pos'], [(0, (1.0, 0.0, 0.0)), (10, (1.0, 3.0, 0.0))])
        self.assertEqual(o[1]['rot'], [(2, (1.0, 0.0, 0.0, 0.0)), (6, (0.5, 0.5, 0.5, 0.5))])
        self.assertEqual(o[1]['scl'], [])
        self.assertEqual(o[2]['pos'], [(2, (0.0, 1.0, 0.0)), (8, (0.0, 3.0, 0.0))])
        self.assertEqual(o[2]['scl'], [(2, (2.0, 1.0, 1.0)), (8, (2.0, 1.0, 1.0))])
        self.assertEqual(o[2]['rot'], [(2, (1.0, 0.0, 0.0, 0.0)), (8, (f32(S), 0.0, 0.0, f32(S)))])
        self.assertEqual((o[0]['pos'], o[3]['pos'], o[3]['rot']), ([], [], []))
        sk = self.r['stats']['skin']
        self.assertEqual(sk['keys_overwritten'], 1)
        self.assertEqual(sk['key_counts'], {'pos': 4, 'scl': 2, 'rot': 4})
        self.assertEqual((self.m['skin']['frames'], self.m['skin']['anim_flags'],
                          self.m['skin']['fps']), (12, 0, 30.0))

    def test_rotation_keys_are_stored_unnormalised(self):
        data = model(root_children=node('b1', (0, 0, 0), bone_chunk([(0, 1.0), (1, 1.0),
                                                                     (2, 1.0)]) +
                                        keys_chunk(4, [(0, (2, 0, 0, 0))])))
        _, m = convert(data)
        self.assertEqual(m['skin']['objects'][1]['rot'], [(0, (2.0, 0.0, 0.0, 0.0))])

    def test_seqs_chunks_are_noted_and_ignored(self):
        self.assertTrue(any(n.startswith("SEQS 'Animation' frames 1-12") for n in self.r['notes']))
        _, m = convert(model(seqs=False))
        self.assertEqual(m['skin']['frames'], 12)

    def test_deterministic(self):
        again = convert(model(), textures=frozenset([TEX_ENTRY]))[0]
        self.assertEqual(self.r['data'], again['data'])
        self.assertEqual((self.r['meta0'], self.r['meta1']), (4, 2))


class TestSampling(unittest.TestCase):
    """The rules of docs/ASSETS.md "How Blitz samples a track" (animation.cpp:22-48)."""

    def setUp(self):
        _, self.m = convert(model())
        self.b2 = self.m['skin']['objects'][2]

    def test_before_first_between_exact_and_after_last(self):
        p = self.b2['pos']                                           # frames 2 and 8
        at = lambda t: skin_pose.sample_track(p, t, False)           # noqa: E731
        self.assertEqual(at(0.0), (0.0, 1.0, 0.0))                   # before the first key
        self.assertEqual(at(1.99), (0.0, 1.0, 0.0))
        self.assertEqual(at(2.0), (0.0, 1.0, 0.0))                   # exactly the first key
        self.assertAlmostEqual(at(2.5)[1], 1 + 2 * (0.5 / 6))        # delta uses the float time
        self.assertAlmostEqual(at(5.0)[1], 2.0)
        self.assertAlmostEqual(at(7.99)[1], 1 + 2 * (5.99 / 6))
        self.assertEqual(at(8.0), (0.0, 3.0, 0.0))                   # upper_bound(8) = end
        self.assertEqual(at(11.0), (0.0, 3.0, 0.0))                  # after the last key

    def test_int_truncation_picks_the_key_pair(self):
        # next = upper_bound((int)time): a time just below a key still interpolates towards it
        p = self.b2['pos']
        self.assertAlmostEqual(skin_pose.sample_track(p, 7.999, False)[1],
                               1 + 2 * (5.999 / 6), places=9)

    def test_rotation_is_slerp_and_takes_the_short_way(self):
        ident, quarter = (1.0, 0.0, 0.0, 0.0), (S, 0.0, 0.0, S)      # 90 degrees about z
        mid = skin_pose.quat_slerp(ident, quarter, 0.5)
        self.assertAlmostEqual(mid[0], math.cos(math.pi / 8))
        self.assertAlmostEqual(mid[3], math.sin(math.pi / 8))
        neg = tuple(-x for x in quarter)                             # same rotation, d < 0
        self.assertAlmostEqual(skin_pose.quat_slerp(ident, neg, 0.5)[3], math.sin(math.pi / 8))
        # nearly parallel: linear blend, not the sine form (geom.h:224)
        near = (1.0, 1e-7, 0.0, 0.0)
        self.assertEqual(skin_pose.quat_slerp(ident, near, 0.5), (1.0, 5e-8, 0.0, 0.0))

    def test_set_anim_time_wraps(self):
        self.assertEqual(skin_pose.set_anim_time(12.5, 12), 0.5)
        self.assertEqual(skin_pose.set_anim_time(-0.5, 12), 11.5)
        self.assertEqual(skin_pose.set_anim_time(305.0, 305), 0.0)


class TestPose(unittest.TestCase):
    def setUp(self):
        _, self.m = convert(model())

    def test_rest_pose_reproduces_the_vertices(self):
        # world(rest) * inverse(rest) is the identity for every object, so the skinned mesh at
        # the loaded pose is the stored mesh
        got = skin_pose.skin_vertices(self.m, None)
        for g, w in zip(got, self.m['surfaces'][0]['positions']):
            for a, b in zip(g, w):
                self.assertAlmostEqual(a, b, places=6)

    def test_posed_vertices_at_time_2(self):
        # b1 at time 2: position (1, .6, 0) (frame 0 -> 10 of (1,0,0) -> (1,3,0)), rotation at
        # its key = identity; b2 at its first key: (0,1,0) scale (2,1,1). b1's bone matrix is a
        # translation by (0,.6,0); so is b2's (scale cancels in world*inverse); b3 has no keys.
        got = skin_pose.skin_vertices(self.m, 2.0)
        want = [(1.0, (391.8 / 255), 0.0), (2.0, 0.6, 0.0), (0.0, 3.6, 0.0), (5.0, 5.0, 5.0)]
        for g, w in zip(got, want):
            for a, b in zip(g, w):
                self.assertAlmostEqual(a, b, places=6)

    def test_before_the_first_key_equals_the_first_key(self):
        a = skin_pose.skin_vertices(self.m, 0.0)
        b = skin_pose.skin_vertices(self.m, 0.0)
        self.assertEqual(a, b)
        self.assertEqual(skin_pose.sample_track(self.m['skin']['objects'][2]['pos'], 0.0, False),
                         skin_pose.sample_track(self.m['skin']['objects'][2]['pos'], 2.0, False))


class TestTexture(unittest.TestCase):
    def test_missing_file_means_no_texture_in_the_brush(self):
        # cachedtexture.cpp:30-41 / :111-128: no file next to the model and none at the stored
        # path -> no frames; texture.cpp:149-151 getCanvas = 0; brush.cpp:131-134 max_tex = 0
        r, m = convert(model(), disk=frozenset())
        s = m['surfaces'][0]
        self.assertEqual((s['textures'], s['colour'], s['blend'], s['fx']),
                         ([], (204, 204, 204, 255), 0, 0))   # colour .8 is NOT forced to white
        self.assertEqual(r['stats']['textures'], [])
        self.assertTrue(any('does not exist' in n for n in r['notes']))

    def test_existing_file_links_to_its_entry(self):
        r, m = convert(model())
        self.assertEqual(m['surfaces'][0]['textures'], [(0, TEX_ENTRY, 2, 0)])
        with self.assertRaisesRegex(MeshError, 'do not exist'):
            convert(model(), textures=frozenset())

    def test_the_name_inside_the_model_is_ignored_except_its_file_name(self):
        # the stored name is a Windows path; only its base name is looked up next to the model
        data = model(tex_name='C:\\Documents and Settings\\Someone\\My Documents\\tex.png')
        _, m = convert(data, textures=frozenset([TEX_ENTRY]))
        self.assertEqual(m['surfaces'][0]['textures'][0][1], TEX_ENTRY)


class TestStopsTheBuild(unittest.TestCase):
    def fails(self, data, pattern, mode='LoadAnimMesh'):
        with self.assertRaisesRegex(MeshError, pattern):
            mesh.convert_bytes(data, 'GFX/npc/m.b3d', mode, frozenset(), DISK)

    def test_cases(self):
        v = [(0, 0, 0), (1, 0, 0), (0, 1, 0)]
        one = [(0, 1, 2)]
        ok = [bone_chunk([(0, 1.0)]), bone_chunk([(1, 1.0)]), bone_chunk([(2, 1.0)])]
        with self.assertRaisesRegex(MeshError, 'LoadMesh'):
            mesh.convert_bytes(model(), 'GFX/npc/m.b3d', 'LoadMesh', frozenset(), DISK)
        self.fails(model(anim=None), 'positive ANIM')
        self.fails(model(anim=(0, 0, 30.0)), 'positive ANIM')
        self.fails(model(verts=v, tris=one, bones=[bone_chunk([(3, 1.0)])] + ok[1:]),
                   'names vertex 3')
        self.fails(model(verts=v, tris=one, bones=[bone_chunk([(0, 0.0)])] + ok[1:]),
                   'weights sum')
        self.fails(model(verts=v, tris=one, bones=[bone_chunk([(0, float('nan'))])] + ok[1:]),
                   'not finite')
        self.fails(model(verts=v, tris=one, bones=[bone_chunk([(0, -1.0)])] + ok[1:]),
                   'weights sum')
        # KEYS with a flag the original does not read, and a chunk that is not whole keys
        self.fails(model(root_children=node('b', (0, 0, 0), ok[0] + keys_chunk(8, []))),
                   'KEYS flags')
        self.fails(model(root_children=node('b', (0, 0, 0), ok[0] + b3d_chunk(
            b'KEYS', struct.pack('<i', 1) + b'\0' * 5))), 'whole number')
        # keys on a node that is not a bone are never played by the original
        self.fails(model(root_children=node('a', (0, 0, 0), ok[0]) + node(
            'b', (0, 0, 0), keys_chunk(1, [(0, (1, 0, 0))]))),
                   'KEYS but no BONE')
        # chunks the original skips silently
        self.fails(model(extra_root=b3d_chunk(b'ZZZZ', b'')), 'unknown chunk')
        self.fails(model(extra_root=b3d_chunk(b'SEQS', b'x\0\0')), 'SEQS chunk')
        self.fails(model(extra_root=b3d_chunk(b'ANIM', b'\0' * 8)), 'ANIM chunk')
        # a bone number that cannot be stored in the u8 slot (255 = none)
        many = b''.join(node(f'n{i}', (0, 0, 0), bone_chunk([(0, 1.0)])) for i in range(255))
        self.fails(model(root_children=many), 'does not fit')
        # a skinned mesh below another node, and BONE chunks nobody claims
        inner = node('mesh', (0, 0, 0), mesh_chunk(v, one) + b3d_chunk(
            b'ANIM', struct.pack('<iif', 0, 5, 1.0)) + node('b', (0, 0, 0), ok[0]))
        self.fails(file_with(node('outer', (0, 0, 0), inner)), 'not the root')
        self.fails(file_with(node('b', (0, 0, 0), bone_chunk([]))), 'no mesh claimed')
        self.fails(file_with(node('b', (0, 0, 0), ok[0])), 'outside a mesh')


class TestMental(unittest.TestCase):
    """The real file, through the pipeline code (needs reference/original)."""

    @classmethod
    def setUpClass(cls):
        if not plan.GAME_DIR.is_dir():
            raise unittest.SkipTest('reference/original not present')
        data = (plan.GAME_DIR / 'GFX/npc/mental.b3d').read_bytes()
        cls.disk = frozenset(cli._media_files(plan.GAME_DIR))
        cls.r = mesh.convert_bytes(data, 'GFX/npc/mental.b3d', 'LoadAnimMesh', frozenset(),
                                   cls.disk)
        cls.m = mesh_reader.read_entry(cls.r['data'], (cls.r['meta0'], cls.r['meta1']),
                                       frozenset())

    def test_numbers(self):
        m, st = self.m, self.r['stats']
        self.assertEqual((len(m['nodes']), len(m['surfaces']), m['vertices'], m['triangles']),
                         (36, 1, 3348, 5412))
        sk = st['skin']
        self.assertEqual((sk['bones'], sk['objects'], sk['frames'], sk['fps'], sk['anim_flags']),
                         (35, 36, 305, 1.0, 0))
        self.assertEqual(sk['key_counts'], {'pos': 1905, 'scl': 1905, 'rot': 1905})
        self.assertEqual((sk['vertices_over_4_influences'], sk['vertices_losing_influences'],
                          sk['max_influences_in_file'], sk['keys_overwritten']), (0, 0, 1, 0))
        self.assertEqual(sk['vertices_by_kept_influences'], {'1': 3348})
        self.assertEqual(sk['weight_u8_max_error'], 0.0)
        s = m['surfaces'][0]
        self.assertTrue(all(w == (255, 0, 0, 0) for w in s['weights']))
        self.assertTrue(all(1 <= b[0] <= 35 and b[1:] == (255, 255, 255) for b in s['bones']))
        self.assertEqual((s['colour'], s['blend'], s['fx'], s['textures']),
                         ((204, 204, 204, 255), 0, 0, []))
        self.assertEqual(len(self.r['data']), 230272)

    def test_every_node_is_a_bone_and_rest_pose_is_the_mesh(self):
        objs = self.m['skin']['objects']
        self.assertEqual(sorted(o['node'] for o in objs), list(range(36)))
        got = skin_pose.skin_vertices(self.m, None)
        want = self.m['surfaces'][0]['positions']
        worst = max(abs(a - b) for g, w in zip(got, want) for a, b in zip(g, w))
        self.assertLess(worst, 1e-4)

    def test_key_frames_the_game_uses(self):
        # game.bb:1968-1971 (0-14, 205-299, 32-44), 3397 (206-250), 3607 (88-94)
        frames = {k: sorted({f for o in self.m['skin']['objects'] for f, _ in o[k]})
                  for k in ('pos', 'scl', 'rot')}
        self.assertEqual((frames['pos'][0], frames['pos'][-1]), (1, 305))
        for lo, hi in ((0, 14), (32, 44), (88, 94), (205, 299), (206, 250)):
            self.assertTrue(any(lo <= f <= hi for f in frames['rot']), (lo, hi))

    def test_bounding_boxes_per_frame(self):
        boxes = {}
        for t in (0.0, 7.5, 40.0, 250.0):
            pts = skin_pose.skin_vertices(self.m, t)
            lo, hi = skin_pose.bbox(pts)
            boxes[t] = (lo, hi)
            self.assertTrue(all(math.isfinite(c) for c in lo + hi))
        # before the first key = the first key (frame 1)
        self.assertEqual(skin_pose.skin_vertices(self.m, 0.0),
                         skin_pose.skin_vertices(self.m, 1.0))
        print('\nmental.b3d bounding box per frame (model units, entity scale 1, doubles):')
        for t, (lo, hi) in boxes.items():
            print(f'  frame {t:6.1f}  min ({lo[0]:9.4f} {lo[1]:9.4f} {lo[2]:9.4f})  '
                  f'max ({hi[0]:9.4f} {hi[1]:9.4f} {hi[2]:9.4f})')


if __name__ == '__main__':
    unittest.main()
