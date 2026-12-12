"""M3 step 3.2: the entry decoders and GPU size rules, proven on host data through their Python port.

tests/loader_port.py repeats src/engine/assets/{texture,mesh,font}_entry.cpp and
src/engine/render/gpu_sizes.h rule for rule (the C++ is never run on a host: no PC build, D-110). Here
the port decodes every texture, mesh and font entry of the real packs and damaged copies of some of
them, one broken rule at a time; other tests keep the port and the C++ text in step and check the
layering and the CMake source list. Nothing here ran on a Vita.

SHOW_LOADER_NUMBERS=1 prints the expected per-type numbers (counts, bytes on disk, estimated GPU bytes)
that the loader logs on the console, for the PR text.
"""
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, pack, plan  # noqa: E402
import font_reader  # noqa: E402
import loader_port as lp  # noqa: E402
import mesh_reader  # noqa: E402

SRC = ROOT / 'src'
STATUS_H = (SRC / 'engine/assets/entry_status.h').read_text()
TEXTURE_H = (SRC / 'engine/assets/texture_entry.h').read_text()
MESH_H = (SRC / 'engine/assets/mesh_entry.h').read_text()
FONT_H = (SRC / 'engine/assets/font_entry.h').read_text()
GPU_SIZES_H = (SRC / 'engine/render/gpu_sizes.h').read_text()

NEW_SOURCES = [
    'src/debug/render_test.cpp',
    'src/engine/assets/font_entry.cpp', 'src/engine/assets/mesh_entry.cpp',
    'src/engine/assets/texture_entry.cpp', 'src/engine/render/font.cpp',
    'src/engine/render/gpu_memory.cpp', 'src/engine/render/mesh.cpp', 'src/engine/render/painter.cpp',
    'src/engine/render/resource_set.cpp', 'src/engine/render/scene_renderer.cpp',
    'src/engine/render/texture.cpp', 'src/engine/scene/brush.cpp', 'src/engine/scene/camera.cpp',
    'src/engine/scene/frustum.cpp', 'src/engine/scene/scene.cpp',
    'src/platform/file_reader.cpp', 'src/platform/memory_info.cpp']


def constant(text, name):
    m = re.search(rf'\b{name}\s*=\s*(0x[0-9A-Fa-f]+|\d+)', text)
    assert m, name
    return int(m.group(1), 0)


class TestPortMatchesCpp(unittest.TestCase):
    def test_status_names_and_order(self):
        body = re.search(r'enum class ParseStatus[^{]*\{(.*?)\};', STATUS_H, re.S).group(1)
        names = re.findall(r'^\s*(\w+)\s*(?:=\s*0)?,', body, re.M)
        self.assertEqual(names, lp.STATUS)

    def test_every_status_has_a_text(self):
        cases = re.findall(r'case ParseStatus::(\w+):\s*return "([^"]+)";', STATUS_H)
        self.assertEqual([n for n, _ in cases], lp.STATUS)
        self.assertEqual(len({t for _, t in cases}), len(lp.STATUS))

    def test_constants(self):
        self.assertEqual(constant(TEXTURE_H, 'kTextureHeaderBytes'), lp.TEXTURE_HEADER)
        self.assertEqual(constant(TEXTURE_H, 'kMaxTextureSize'), lp.MAX_TEXTURE_SIZE)
        self.assertEqual(constant(TEXTURE_H, 'kMaxMipLevels'), lp.MAX_MIP_LEVELS)
        for cpp, py in (('kTexFlagColor', lp.FLAG_COLOR), ('kTexFlagAlpha', lp.FLAG_ALPHA),
                        ('kTexFlagMask', lp.FLAG_MASK), ('kTexFlagMips', lp.FLAG_MIPS),
                        ('kTexFlagClampU', lp.FLAG_CLAMP_U), ('kTexFlagClampV', lp.FLAG_CLAMP_V),
                        ('kTexFlagImage2d', lp.FLAG_IMAGE2D)):
            self.assertEqual(constant(TEXTURE_H, cpp), py, cpp)
        self.assertEqual(constant(MESH_H, 'kMeshHeaderBytes'), lp.MESH_HEADER)
        self.assertEqual(constant(MESH_H, 'kMeshNodeBytes'), lp.MESH_NODE)
        self.assertEqual(constant(MESH_H, 'kMeshSurfaceBytes'), lp.MESH_SURFACE)
        self.assertEqual(constant(MESH_H, 'kMeshSkinHeaderBytes'), lp.SKIN_HEADER)
        self.assertEqual(constant(MESH_H, 'kMeshSkinObjectBytes'), lp.SKIN_OBJECT)
        self.assertEqual(constant(MESH_H, 'kMeshMaxTextures'), lp.MESH_MAX_TEXTURES)
        self.assertEqual(constant(MESH_H, 'kMeshMaxSurfaceVertices'), lp.MESH_MAX_SURFACE_VERTICES)
        self.assertEqual(constant(MESH_H, 'kVertexColors'), lp.V_COLORS)
        self.assertEqual(constant(MESH_H, 'kVertexUv1'), lp.V_UV1)
        self.assertEqual(constant(MESH_H, 'kVertexSkin'), lp.V_SKIN)
        self.assertEqual(constant(MESH_H, 'kMeshTexUv1'), lp.TEX_UV1)
        self.assertEqual(constant(FONT_H, 'kFontHeaderBytes'), lp.FONT_HEADER)
        self.assertEqual(constant(FONT_H, 'kFontGlyphBytes'), lp.FONT_GLYPH)
        self.assertEqual(constant(FONT_H, 'kMaxFontAtlasSize'), lp.MAX_FONT_ATLAS)
        mesh_cpp = (SRC / 'engine/assets/mesh_entry.cpp').read_text()
        self.assertEqual(constant(mesh_cpp, 'kMaxBrushBlend'), lp.MAX_BRUSH_BLEND)
        self.assertEqual(constant(mesh_cpp, 'kMeshVersion'), 2)

    def test_formats_match_the_converter(self):
        self.assertEqual((constant(TEXTURE_H, 'Dxt1'), constant(TEXTURE_H, 'Dxt1Alpha'), constant(TEXTURE_H, 'Dxt5')),
                         (lp.FORMAT_DXT1, lp.FORMAT_DXT1_ALPHA, lp.FORMAT_DXT5))
        self.assertIn('format == TextureFormat::Dxt5 ? 16u : 8u', TEXTURE_H)

    def test_gpu_size_formulas_in_header(self):
        # The three rules gpu_sizes.h states: POT rounding, 4x4 blocks, 8 byte rows for A8.
        self.assertIn('NearestPowerOfTwo(width)', GPU_SIZES_H)
        self.assertIn('((width + 3) / 4) * ((height + 3) / 4) * blockBytes', GPU_SIZES_H)
        self.assertIn('((width + 7) / 8 * 8) * height', GPU_SIZES_H)

    def test_new_sources_listed_once(self):
        cmake = (ROOT / 'CMakeLists.txt').read_text()
        for source in NEW_SOURCES:
            self.assertEqual(cmake.count(source), 1, source)
            self.assertTrue((ROOT / source).is_file(), source)

    def test_layering(self):
        """Rule 8: <psp2/...> only in src/main.cpp and src/platform; vitaGL only in src/engine/render; the
        decoders and src/core are plain C++."""
        for path in sorted(SRC.rglob('*')):
            if path.suffix not in ('.h', '.cpp'):
                continue
            rel = path.relative_to(SRC).as_posix()
            includes = re.findall(r'#include\s+[<"]([^>"]+)[>"]', path.read_text())
            for inc in includes:
                if inc.startswith('psp2'):
                    self.assertTrue(rel == 'main.cpp' or rel.startswith('platform/'), f'{rel}: {inc}')
                if inc in ('vitaGL.h', 'vitashark.h'):
                    self.assertTrue(rel.startswith('engine/render/'), f'{rel}: {inc}')
                if inc.startswith('soloud'):
                    self.assertTrue(rel.startswith('engine/audio/'), f'{rel}: {inc}')
                if rel.startswith(('engine/assets/', 'core/')):
                    self.assertFalse(inc.startswith(('psp2', 'vita', 'GL', 'EGL', 'soloud')), f'{rel}: {inc}')
            if rel.startswith('debug/'):
                # The debug module reaches the GPU only through engine/render's own wrappers.
                self.assertNotIn('vitaGL.h', includes, rel)
            if rel.startswith('engine/assets/'):
                self.assertNotIn('cstdio', includes, rel)
            if rel.startswith('engine/scene/'):
                # The scene graph is plain C++ (M3 step 3.3): no GL, no renderer headers; it only forward declares
                # render::Mesh and render::Texture and handles them as pointers.
                for inc in includes:
                    self.assertFalse(inc.startswith(('engine/render/', 'platform/', 'debug/')), f'{rel}: {inc}')

    def test_no_second_backend_or_gl_compile(self):
        for path in sorted(SRC.rglob('*.cpp')):
            text = path.read_text()
            self.assertNotIn('glCompileShader', text, path)
            self.assertNotIn('glBegin', text, path)
            # Asset textures go up compressed (texture.cpp) and the font atlas as A8; the scene renderer makes two
            # textures that are not assets: the 1 x 1 white texture, the empty scene render target (M3 step 3.3) and the
            # blur history target (M3 step 3.5).
            stripped = text.replace('glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA', '')
            if path.name == 'scene_renderer.cpp':
                self.assertEqual(stripped.count('glTexImage2D('), 3, path)
            elif path.name == 'font.cpp':
                # D-162: the second call is the atlas's last bleed-free level (vitaGL builds the chain up to it, no data sent)
                self.assertEqual(stripped.count('glTexImage2D('), 1, path)
            elif path.name == 'video_surface.cpp':
                # M6 step 6.6: the video's textures start as 8 x 8 placeholders that vglSetupTexture replaces with the decoder's frames
                self.assertEqual(stripped.count('glTexImage2D('), 1, path)
            else:
                self.assertNotIn('glTexImage2D', stripped, path)


class TestSizeRules(unittest.TestCase):
    @staticmethod
    def vitagl_mipchain_size(level, width, height, block):
        """A second, literal transcription of gpu_get_compressed_mipchain_size / _mip_size in
        third_party/vitaGL/source/utils/gpu_utils.c (width and height are the rounded-up sizes)."""
        size = 0
        for _ in range(level + 1):
            size += ((width + 3) // 4) * ((height + 3) // 4) * block
            if width > 1:
                width //= 2
            if height > 1:
                height //= 2
        return size

    def test_dxt_sizes_follow_vitagl(self):
        for w, h in ((1024, 1024), (512, 512), (256, 256), (128, 256), (4, 4), (1, 1), (960, 540), (640, 480), (512, 300)):
            for block in (8, 16):
                for levels in (1, 3, lp.mip_chain_length(lp.nearest_po2(w), lp.nearest_po2(h))):
                    want = self.vitagl_mipchain_size(levels - 1, lp.nearest_po2(w), lp.nearest_po2(h), block)
                    self.assertEqual(lp.dxt_texture_gpu_bytes(w, h, block, levels), want, (w, h, block, levels))

    def test_known_values(self):
        self.assertEqual(lp.dxt_texture_gpu_bytes(1024, 1024, 8, 11), 699064)   # stored size 699080 minus the 16-byte header
        self.assertEqual(lp.dxt_texture_gpu_bytes(960, 540, 8, 1), 524288)      # 960 x 540 sits in a 1024 x 1024 box
        self.assertEqual(lp.dxt_texture_gpu_bytes(640, 480, 8, 1), 1024 * 512 // 2)
        self.assertEqual(lp.a8_texture_gpu_bytes(1024, 1024, 1), 1048576)
        self.assertEqual(lp.a8_texture_gpu_bytes(1024, 1024, 11), 1398136)   # 1398101 + 35 bytes of row padding on the 4, 2 and 1 pixel levels
        self.assertEqual(lp.a8_texture_gpu_bytes(4, 4, 1), 4 * 8)

    def test_mip_chain_length(self):
        self.assertEqual([lp.mip_chain_length(*s) for s in ((1, 1), (2, 1), (4, 4), (128, 256), (1024, 1024))],
                         [1, 2, 3, 9, 11])


class TestDamage(unittest.TestCase):
    """One broken rule at a time, on small entries of the real packs."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        out = Path(cls.tmp.name)
        cls.manifest = cli.build(plan.GAME_DIR, plan.OVERLAY_DIR, out, jobs=os.cpu_count() or 1)
        cls.entries = {}
        for name in ('game', 'en', 'ru'):
            _, entries = pack.read_pack(out / f'{name}.pak')
            cls.entries[name] = entries
        cls.out = out

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def entry(self, packname, path):
        for e in self.entries[packname]:
            if e['path'] == path:
                return lp.Entry(e['meta0'], e['meta1']), bytearray(e['data'])
        self.fail(path)

    def assertStatus(self, got, want, label=''):
        self.assertEqual(got[0], want, label)
        self.assertEqual(got[1] is None, want != 'Ok', label)

    def test_texture_rules(self):
        entry, data = self.entry('game', 'gfx/npc/glimpse1.png.t11')       # DXT5, 256, 9 levels
        self.assertStatus(lp.parse_texture(entry, bytes(data)), 'Ok')

        def with_(offset, value, size=1):
            d = bytearray(data)
            d[offset:offset + size] = value.to_bytes(size, 'little')
            return bytes(d)
        self.assertStatus(lp.parse_texture(entry, bytes(data[:15])), 'TooShort')
        self.assertStatus(lp.parse_texture(entry, with_(0, 3)), 'BadFormat')
        self.assertStatus(lp.parse_texture(entry, with_(9, 1)), 'BadReserved')
        self.assertStatus(lp.parse_texture(entry, with_(2, 0x0100, 2)), 'BadFlags')
        self.assertStatus(lp.parse_texture(entry, with_(2, 0x800B, 2)), 'BadFlags')   # image flag with mips flag
        self.assertStatus(lp.parse_texture(lp.Entry(0, 256), bytes(data)), 'BadDimensions')
        self.assertStatus(lp.parse_texture(lp.Entry(8192, 256), bytes(data)), 'BadDimensions')
        self.assertStatus(lp.parse_texture(entry, with_(1, 0)), 'BadMipCount')
        self.assertStatus(lp.parse_texture(entry, with_(1, 10)), 'BadMipCount')       # longer than the chain
        self.assertStatus(lp.parse_texture(lp.Entry(255, 256), bytes(data)), 'BadDimensions')   # chain on NPOT
        self.assertStatus(lp.parse_texture(entry, bytes(data) + b'\0'), 'BadSize')
        self.assertStatus(lp.parse_texture(entry, bytes(data[:-1])), 'BadSize')
        e2, img = self.entry('game', 'gfx/scplogo.png.img')                      # 960 x 540, one level
        self.assertStatus(lp.parse_texture(e2, bytes(img)), 'Ok')
        d = bytearray(img)
        d[1] = 2
        self.assertStatus(lp.parse_texture(e2, bytes(d)), 'BadMipCount')          # a 2D image has one level

    def test_mesh_rules(self):
        entry, data = self.entry('game', 'gfx/map0.x.m')
        self.assertStatus(lp.parse_mesh(entry, bytes(data)), 'Ok')

        def with_(offset, value, size=4):
            d = bytearray(data)
            d[offset:offset + size] = value.to_bytes(size, 'little', signed=value < 0)
            return bytes(d)
        self.assertStatus(lp.parse_mesh(entry, bytes(data[:47])), 'TooShort')
        self.assertStatus(lp.parse_mesh(entry, b'VMSX' + bytes(data[4:])), 'BadMagic')
        self.assertStatus(lp.parse_mesh(entry, with_(4, 3, 2)), 'BadVersion')
        self.assertStatus(lp.parse_mesh(entry, with_(6, 2, 2)), 'BadHeader')        # load kind
        self.assertStatus(lp.parse_mesh(entry, with_(8, 0, 2)), 'BadHeader')        # no node
        self.assertStatus(lp.parse_mesh(entry, with_(40, len(data) + 4)), 'BadSize')
        self.assertStatus(lp.parse_mesh(entry, with_(20, 52)), 'BadTable')          # node table position
        self.assertStatus(lp.parse_mesh(entry, with_(28, 1)), 'BadTable')           # string table position
        self.assertStatus(lp.parse_mesh(entry, with_(32, 1 << 20)), 'BadTable')     # strings past the entry
        self.assertStatus(lp.parse_mesh(entry, with_(44, 100)), 'BadHeader')        # skin section where none is allowed
        self.assertStatus(lp.parse_mesh(entry, with_(36, 48)), 'BadHeader')         # data start wrong
        self.assertStatus(lp.parse_mesh(lp.Entry(entry.meta0 + 1, entry.meta1), bytes(data)), 'BadHeader')
        nodes_end = 48 + 52
        self.assertStatus(lp.parse_mesh(entry, with_(48, 5, 2)), 'BadTable')        # root with a parent
        self.assertStatus(lp.parse_mesh(entry, with_(50, 1, 2)), 'BadTable')        # first surface not consecutive
        self.assertStatus(lp.parse_mesh(entry, with_(48 + 8, 1 << 20)), 'BadReference')   # node name outside strings
        s0 = nodes_end
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 21, 0x10, 1)), 'BadFlags')      # unknown vertex flag
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 21, 5, 1)), 'BadFlags')         # skin flag without skin section
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 24, 3, 1)), 'BadTable')         # three texture records
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 20, 9, 1)), 'BadTable')         # brush blend 9
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 8, 52)), 'BadBlock')            # vertex block position
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 12, 52)), 'BadBlock')           # index block position
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 28, 1 << 20)), 'BadReference')  # texture name outside strings
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 28 + 8, 1, 2)), 'BadFlags')     # UV1 texture without UV1 data
        self.assertStatus(lp.parse_mesh(entry, with_(s0, 0xFFFF0, 4)), 'BadBlock')        # vertex count over u16
        self.assertStatus(lp.parse_mesh(entry, with_(s0 + 4, 1000)), 'BadBlock')          # triangle count: blocks overrun

    def test_skinned_mesh_keeps_its_section(self):
        entry, data = self.entry('game', 'gfx/npc/mental.b3d.h')
        status, info = lp.parse_mesh(entry, bytes(data))
        self.assertEqual(status, 'Ok')
        self.assertEqual(info['load_kind'], 1)
        self.assertTrue(info['skin'] and info['skin']['size'] > 0)
        self.assertEqual(info['skin']['offset'] + info['skin']['size'], info['surfaces'][0]['vertex_offset'])
        self.assertTrue(all(s['flags'] & lp.V_SKIN for s in info['surfaces']))
        d = bytearray(data)
        d[info['skin']['offset']:info['skin']['offset'] + 4] = (info['skin']['objects'] + 1).to_bytes(4, 'little')
        self.assertStatus(lp.parse_mesh(entry, bytes(d)), 'BadBlock')              # skin size no longer fits

    def test_font_rules(self):
        entry, data = self.entry('game', 'gfx/courier.ttf.f18')
        self.assertStatus(lp.parse_font(entry, bytes(data)), 'Ok')

        def with_(offset, value, size=1):
            d = bytearray(data)
            d[offset:offset + size] = value.to_bytes(size, 'little', signed=value < 0)
            return bytes(d)
        self.assertStatus(lp.parse_font(entry, bytes(data[:47])), 'TooShort')
        self.assertStatus(lp.parse_font(entry, with_(0, 2)), 'BadVersion')
        self.assertStatus(lp.parse_font(entry, with_(1, 2)), 'BadFlags')
        self.assertStatus(lp.parse_font(entry, with_(28, 12, 2)), 'BadReserved')          # record size
        self.assertStatus(lp.parse_font(entry, with_(30, 1, 2)), 'BadReserved')
        self.assertStatus(lp.parse_font(entry, with_(32, 52, 4)), 'BadTable')             # glyph table position
        self.assertStatus(lp.parse_font(entry, with_(36, 64, 4)), 'BadTable')             # atlas inside the table / unaligned gap
        self.assertStatus(lp.parse_font(entry, with_(4, 100, 2)), 'BadDimensions')        # not a power of two
        self.assertStatus(lp.parse_font(lp.Entry(entry.meta0 * 2, entry.meta1), bytes(data)), 'BadDimensions')
        self.assertStatus(lp.parse_font(entry, with_(2, 2)), 'BadMipCount')
        self.assertStatus(lp.parse_font(entry, bytes(data) + b'\0'), 'BadSize')
        self.assertStatus(lp.parse_font(entry, with_(14, 0, 2)), 'BadHeader')            # ascent 0
        self.assertStatus(lp.parse_font(entry, with_(12, 99, 2)), 'BadHeader')           # cell height
        self.assertStatus(lp.parse_font(entry, with_(8, 0, 2)), 'BadTable')              # no glyphs
        status, info = lp.parse_font(entry, bytes(data))
        first = lp.FONT_HEADER
        inked = next(i for i, g in enumerate(info['glyphs']) if g[3] != 0) * lp.FONT_GLYPH + first
        self.assertStatus(lp.parse_font(entry, with_(first, info['glyphs'][1][0], 2)), 'BadTable')   # codes not ascending
        self.assertStatus(lp.parse_font(entry, with_(inked + 2, 4000, 2)), 'BadBlock')   # glyph outside the atlas
        self.assertStatus(lp.parse_font(entry, with_(inked + 14, 0, 2)), 'BadTable')     # advance 0
        self.assertStatus(lp.parse_font(entry, with_(inked + 12, 30000, 2)), 'BadTable')  # glyph leaves the line
        self.assertStatus(lp.parse_font(entry, with_(22, 0x2603, 2)), 'BadTable')        # default char not in the table

    def test_any_single_byte_change_gives_a_status_not_an_exception(self):
        samples = (('game', 'gfx/map0.x.m', lp.parse_mesh, 100), ('game', 'gfx/npc/glimpse1.png.t11', lp.parse_texture, 16),
                   ('game', 'gfx/courier.ttf.f18', lp.parse_font, 80))
        for packname, path, parse, span in samples:
            entry, data = self.entry(packname, path)
            for offset in range(min(len(data), 200 if parse is lp.parse_mesh else span + 100)):
                for value in (0, 0xFF, data[offset] ^ 0x5A):
                    d = bytearray(data)
                    d[offset] = value
                    status, _ = parse(entry, bytes(d))
                    self.assertIn(status, lp.STATUS)


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealPacks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.out = Path(cls.tmp.name)
        cls.manifest = cli.build(plan.GAME_DIR, plan.OVERLAY_DIR, cls.out, jobs=os.cpu_count() or 1)
        cls.packs = {}
        for name in ('game', 'en', 'ru'):
            _, cls.packs[name] = pack.read_pack(cls.out / f'{name}.pak')

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def language_set(self, lang):
        return self.packs['game'] + self.packs[lang]

    def decoded(self, lang):
        """(path, kind, info, entry dict) for every texture, mesh and font entry of game.pak + lang.pak."""
        out = []
        for e in self.language_set(lang):
            if e['type'] not in (pack.TYPE_TEXTURE, pack.TYPE_MESH, pack.TYPE_FONT):
                continue
            entry = lp.Entry(e['meta0'], e['meta1'])
            parse = {pack.TYPE_TEXTURE: lp.parse_texture, pack.TYPE_MESH: lp.parse_mesh,
                     pack.TYPE_FONT: lp.parse_font}[e['type']]
            status, info = parse(entry, e['data'])
            self.assertEqual(status, 'Ok', f"{lang}: {e['path']}")
            out.append((e['path'], e['type'], info, e))
        return out

    def test_every_entry_of_both_language_sets_decodes(self):
        for lang in ('en', 'ru'):
            decoded = self.decoded(lang)
            kinds = {t for _, t, _, _ in decoded}
            self.assertEqual(kinds, {pack.TYPE_TEXTURE, pack.TYPE_MESH, pack.TYPE_FONT})
            names = [p for p, _, _, _ in decoded]
            self.assertEqual(len(names), len(set(names)), 'a name in both game.pak and the language pack')

    def test_textures_agree_with_the_manifest(self):
        by_path = {m['path']: m for m in self.manifest['entries']}
        for path, kind, info, e in self.decoded('en'):
            if kind != pack.TYPE_TEXTURE:
                continue
            m = by_path[path]
            self.assertEqual((info['width'], info['height'], info['mips']), (m['width'], m['height'], m['mips']), path)
            self.assertEqual(info['flags'], m['flags'], path)
            self.assertEqual({'dxt1': 0, 'dxt1a': 1, 'dxt5': 2}.get(m['format'], 0) if m['format'] != 'dxt1' else 0,
                             info['format'] if info['format'] != lp.FORMAT_DXT1_ALPHA else 0, path)
            self.assertEqual(info['levels'][-1]['offset'] + info['levels'][-1]['size'], len(e['data']), path)
            if info['image2d']:
                self.assertEqual(info['mips'], 1)
            else:
                # A POT chain stored without padding: the stored size is the GPU size plus the 16-byte header.
                self.assertEqual(lp.dxt_texture_gpu_bytes(info['width'], info['height'], lp.block_bytes(info['format']),
                                                          info['mips']) + lp.TEXTURE_HEADER, len(e['data']), path)

    def test_meshes_agree_with_the_independent_reader(self):
        textures = {e['path'] for e in self.language_set('en') if e['type'] == pack.TYPE_TEXTURE}
        for path, kind, info, e in self.decoded('en'):
            if kind != pack.TYPE_MESH:
                continue
            truth = mesh_reader.read_entry(e['data'], (e['meta0'], e['meta1']), textures)
            self.assertEqual(len(info['surfaces']), len(truth['surfaces']), path)
            self.assertEqual((info['vertices'], info['triangles']), (truth['vertices'], truth['triangles']), path)
            self.assertEqual(info['load_kind'], truth['load'], path)
            for mine, theirs in zip(info['surfaces'], truth['surfaces']):
                self.assertEqual(mine['vertices'], len(theirs['positions']), path)
                self.assertEqual(mine['triangles'], len(theirs['indices']), path)
                self.assertEqual(mine['textures'], [t[1] for t in theirs['textures']], path)
                self.assertEqual(mine['blend'], theirs['blend'], path)
            for surface in info['surfaces']:
                for link in surface['textures']:
                    self.assertIn(link, textures, f'{path}: {link}')       # the loader's link check passes

    def test_fonts_agree_with_the_independent_reader(self):
        for path, kind, info, e in self.decoded('en'):
            if kind != pack.TYPE_FONT:
                continue
            truth = font_reader.read_entry(e['data'], (e['meta0'], e['meta1']))
            self.assertEqual(len(info['glyphs']), truth.glyph_count, path)
            self.assertEqual((info['atlas_width'], info['atlas_height'], info['mips']),
                             (truth.atlas_w, truth.atlas_h, truth.mips), path)
            self.assertEqual(info['cell_height'], truth.cell_height, path)
            self.assertEqual(info['table_bytes'], truth.atlas_offset, path)
            for text in (b'SCP-087', b'The quick brown fox 0123456789', bytes(range(32, 127)), b'\xe9\x01\xff'):
                self.assertEqual(lp.font_string_width(info, text), truth.string_width(text), (path, text))
            # UTF-8 texts (M3 step 3.5): the reader is written per character, the loader decodes the bytes
            for text in ('Press \ue000 to continue', '\u041d\u0430\u0436\u043c\u0438\u0442\u0435 \ue001', '\u00e9\U0001f600'):
                self.assertEqual(lp.font_string_width(info, text.encode()), truth.string_width(text), (path, text))

    def test_load_numbers(self):
        """The expected per-type numbers of the loader's log lines (counts, bytes on disk, estimated GPU
        bytes), and the plan's budget (section 11, about 60 MiB for everything)."""
        budget = 60 * 1024 * 1024
        for lang in ('en', 'ru'):
            totals = {k: [0, 0, 0, 0] for k in ('textures', 'meshes', 'fonts')}
            largest = 0
            for path, kind, info, e in self.decoded(lang):
                largest = max(largest, len(e['data']))
                if kind == pack.TYPE_TEXTURE:
                    row, gpu, cpu = totals['textures'], lp.dxt_texture_gpu_bytes(
                        info['width'], info['height'], lp.block_bytes(info['format']), info['mips']), 0
                elif kind == pack.TYPE_MESH:
                    row, gpu, cpu = totals['meshes'], lp.mesh_gpu_bytes(info), lp.mesh_cpu_bytes(info)
                else:
                    row, gpu, cpu = totals['fonts'], lp.a8_texture_gpu_bytes(
                        info['atlas_width'], info['atlas_height'], info['mips']), info['table_bytes']
                row[0] += 1
                row[1] += len(e['data'])
                row[2] += gpu
                row[3] += cpu
            all_gpu = sum(r[2] for r in totals.values())
            all_cpu = sum(r[3] for r in totals.values())
            self.assertLess(all_gpu + all_cpu, budget, lang)
            self.assertTrue(all(r[0] > 0 for r in totals.values()))
            self.assertLessEqual(largest, 4 * 1024 * 1024)          # one read buffer of this size is enough
            if os.environ.get('SHOW_LOADER_NUMBERS'):
                print(f'\n[{lang}] read buffer {(largest + 4095) // 4096 * 4096} bytes (largest entry {largest})')
                for name, (count, disk, gpu, cpu) in totals.items():
                    print(f'  {name:9s} count={count:3d} disk={disk:9d} gpu_est={gpu:9d} cpu={cpu:8d}')
                print(f'  total     disk={sum(r[1] for r in totals.values())} gpu_est={all_gpu} cpu={all_cpu} '
                      f'(budget {budget})')

    def test_english_and_russian_differ_only_in_the_language_pack(self):
        en = {e['path'] for e in self.packs['en'] if e['type'] in (1, 4, 5)}
        ru = {e['path'] for e in self.packs['ru'] if e['type'] in (1, 4, 5)}
        game = {e['path'] for e in self.packs['game'] if e['type'] in (1, 4, 5)}
        self.assertFalse(en & game)
        self.assertFalse(ru & game)
        self.assertEqual(en, ru)    # every localised picture exists in both languages


if __name__ == '__main__':
    unittest.main()
