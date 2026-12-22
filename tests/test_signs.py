"""M3 step 3.6: the floor signs. CreateCube against the Blitz3D source, the glyph layout against hand values worked
out from ``Text(256, 256, text, True, True)``, glyph quads against their cube faces, the fog equation, the depth bias,
the sign texture flags, the HUD font's ASCII metrics and the logo comparison / prompt rectangle."""
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import fonts  # noqa: E402
import font_reader  # noqa: E402
import logo_report  # noqa: E402
import signs_port as sp  # noqa: E402

SIGN_FONT = ROOT / 'tools/font_sources/stairwell_type/StairwellType.ttf'   # D-193
GAME_BB = ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb'
GXFONT = ROOT / 'reference/blitz3d/gxruntime/gxfont.cpp'
BLITZ_CUBE_H = ROOT / 'src/core/blitz_cube.h'
HAVE_REF = GAME_BB.is_file()


def sign_font():
    chars = ''.join(chr(c) for c in range(32, 123))
    blob = fonts.convert(SIGN_FONT.read_bytes(), 128, 'gfx/pretext.ttf', chars)
    return font_reader.read_entry(blob['data'], (blob['width'], blob['height']))


def header_numbers(name):
    """The numbers of `constexpr ... name[...] = {{...}}` of src/core/blitz_cube.h, flat."""
    text = BLITZ_CUBE_H.read_text()
    body = re.search(name + r'\[[^=]*=\s*(\{.*?\});', text, re.S).group(1)
    return [float(n) for n in re.findall(r'-?\d+(?:\.\d+)?', body)]


class TestCreateCube(unittest.TestCase):
    """The cube is read from reference/blitz3d/blitz3d/meshutil.cpp:4-33 and compared with src/core/blitz_cube.h."""

    @classmethod
    def setUpClass(cls):
        cls.cube = sp.parse_cube()

    def test_counts_and_ranges(self):
        c = self.cube
        self.assertEqual((len(c['vertices']), len(c['triangles'])), (24, 12))
        for pos, _, _ in c['vertices']:
            self.assertTrue(all(abs(v) == 1.0 for v in pos))

    def test_every_face_runs_the_uv_square_in_the_same_order(self):
        for face in range(6):
            uvs = [self.cube['vertices'][face * 4 + j][2] for j in range(4)]
            self.assertEqual(uvs, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)], face)

    def test_triangles(self):
        for face in range(6):
            k = face * 4
            self.assertEqual(self.cube['triangles'][face * 2:face * 2 + 2], [(k, k + 1, k + 2), (k, k + 2, k + 3)])

    def test_every_triangle_is_clockwise_seen_from_outside(self):
        # Blitz front faces are clockwise; with the same UV order on all faces this means no face is mirrored.
        for tri in self.cube['triangles']:
            self.assertTrue(sp.triangle_faces_outward(self.cube, tri), tri)

    def test_face_axes_by_hand(self):
        # (normal, direction of +u = vertex 1 - vertex 0, direction of +v = vertex 3 - vertex 0), worked out from the
        # corner table 2,3,1,0 / 3,7,5,1 / 7,6,4,5 / 6,2,0,4 / 6,7,3,2 / 0,1,5,4 with Box::corner (x: bit 0, y: bit 1, z: bit 2).
        expected = [
            ((0, 0, -1), (2, 0, 0), (0, -2, 0)),    # front: u to +x, v down
            ((1, 0, 0), (0, 0, 2), (0, -2, 0)),
            ((0, 0, 1), (-2, 0, 0), (0, -2, 0)),
            ((-1, 0, 0), (0, 0, -2), (0, -2, 0)),
            ((0, 1, 0), (2, 0, 0), (0, 0, -2)),
            ((0, -1, 0), (2, 0, 0), (0, 0, 2)),
        ]
        for face, (n, du, dv) in enumerate(expected):
            v = [self.cube['vertices'][face * 4 + j] for j in range(4)]
            self.assertEqual(v[0][1], tuple(float(a) for a in n))
            self.assertEqual(sp.sub(v[1][0], v[0][0]), tuple(float(a) for a in du), face)
            self.assertEqual(sp.sub(v[3][0], v[0][0]), tuple(float(a) for a in dv), face)

    def test_header_tables_equal_the_source(self):
        c = self.cube
        flat_norms = [x for n in c['norms'] for x in n]
        self.assertEqual(header_numbers('kNormals'), flat_norms)
        self.assertEqual(header_numbers('kUv'), [x for t in c['tex_coords'] for x in t[:2]])
        self.assertEqual([int(x) for x in header_numbers('kCorners')], c['verts'])

    def test_corner_function_in_the_source(self):
        # parse_cube asserts Box::corner of geom.h:361-363 as it reads it; this is the same line, here as a test.
        geom = sp.GEOM_H.read_text(encoding='latin-1')
        self.assertIn('return Vector( ((n&1)?b:a).x,((n&2)?b:a).y,((n&4)?b:a).z );', geom)

    def test_sign_cube_in_the_game(self):
        text = GAME_BB.read_bytes().decode('cp1252').replace('\r', '')
        self.assertIn('room\\sign = CreateCube()', text)
        self.assertRegex(text, r'ScaleEntity room\\sign, ?0\.25, ?0\.25, ?0\.25')


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestGlyphLayout(unittest.TestCase):
    """Text(256, 256, text, True, True) on the 512 x 512 canvas. Hand values: advances and offsets are the sign font's
    metrics of the converted font; the centring is worked out here with C integer division."""

    @classmethod
    def setUpClass(cls):
        cls.font = sign_font()
        cls.cube = sp.parse_cube()

    def rects(self, text):
        return [(g['x'], g['y'], g['w'], g['h']) for g in sp.layout_sign_text(self.font, text)]

    def test_152(self):
        # width 3 * 86 = 258 -> origin x = 256 - 129 = 127; height 128 -> y = 256 - 64 = 192; pens 127, 213, 299;
        # ink x = pen + xoff (19, 11, 10), y = 192 + 22
        self.assertEqual(self.font.string_width('152'), 258)
        self.assertEqual(self.rects('152'), [(146, 214, 47, 84), (224, 214, 63, 84), (309, 214, 64, 84)])
        canvas, box = font_reader.render(self.font, '152', 256, 256, True, True, 512, 512)
        self.assertEqual(box, (146, 214, 373, 298))      # the ink: x 146..372, y 214..297

    def test_exclamation_mark(self):
        # width 30 -> x = 256 - 15 = 241, ink at pen + 0, y = 192 + 43
        self.assertEqual(self.rects('!'), [(241, 235, 30, 60)])

    def test_left(self):
        # widths 61 + 66 + 61 + 69 = 257: odd, 257 // 2 = 128 -> x = 128; pens 128, 189, 255, 316; xoff 0 each;
        # every capital is 84 high with yoff 22
        self.assertEqual(self.font.string_width('LEFT'), 257)
        self.assertEqual(self.rects('LEFT'), [(128, 214, 60, 84), (189, 214, 66, 84), (255, 214, 60, 84),
                                               (316, 214, 69, 84)])

    def test_four_random_characters(self):
        # r # Z 8: advances 77, 33, 64, 86 = 260 -> x = 126; pens 126, 203, 236, 300; xoff 0, 0, 0, 9
        self.assertEqual(self.rects('r#Z8'), [(126, 230, 77, 69), (203, 234, 32, 63), (236, 214, 63, 84),
                                              (309, 214, 67, 84)])

    def test_blanks_only_advance(self):
        # D, blank, A, T, blank: widths 68 + 38 + 65 + 69 + 38 = 278 -> x = 117; the blanks have no glyph
        self.assertEqual(self.rects('D AT '), [(117, 214, 68, 84), (223, 214, 64, 84), (288, 214, 69, 84)])
        self.assertEqual(self.rects(' '), [])

    def test_long_text_is_clipped_like_the_copy(self):
        # "b hin  y  ": 524 wide -> x = 256 - 262 = -6; the b starts 6 pixels left of the canvas; only the part inside is kept
        text = 'b hin  y  '
        self.assertEqual(self.font.string_width(text), 524)
        glyphs = sp.layout_sign_text(self.font, text)
        self.assertEqual(len(glyphs), 5)
        self.assertEqual(glyphs[0]['x'], -6)
        clipped = sp.clip_glyph(glyphs[0])
        self.assertEqual(clipped[:4], (0, 214, 60, 298))
        self.assertEqual(clipped[4:], (glyphs[0]['ax'] + 6, glyphs[0]['ay']))
        for g in glyphs:
            self.assertIsNotNone(sp.clip_glyph(g))

    def test_layout_agrees_with_the_reader_for_all_printable_ascii(self):
        for ch in range(33, 123):
            text = chr(ch)
            ref = [(x, y, g.w, g.h) for c, x, y, g in font_reader.layout(self.font, text, 256, 256, True, True)
                   if g.w and g.h]
            self.assertEqual(self.rects(text), ref, text)

    def test_every_text_of_the_game_fits_the_glyph_list(self):
        # game.bb:2058-2096: the longest text is 10 characters; none has more than MAX_GLYPHS glyphs
        self.assertLessEqual(len('b hin  y  '), sp.MAX_GLYPHS)
        for text in ('b hin  y  ', 'CA T ON', 'pro l m', 'ifrfk', 'D AT '):
            self.assertLessEqual(len(sp.layout_sign_text(self.font, text)), sp.MAX_GLYPHS)

    def test_game_texts_are_in_the_source(self):
        text = GAME_BB.read_bytes().decode('cp1252').replace('\r', '')
        for s in ('"b hin  y  "', '"CA T ON"', '"pro l m"', '"ifrfk"'):
            self.assertIn(s, text, s)
        self.assertRegex(text, r'Text\(?\s*256, ?256, ?[^\n]*True, ?True')

    def test_atlas_margin_around_every_glyph(self):
        # The quad is grown by QUAD_MARGIN texels: the atlas must hold zero coverage there.
        data, aw, ah = self.font.levels[0]
        for g in self.font.glyphs.values():
            if not (g.w and g.h):
                continue
            for y in range(g.y - sp.QUAD_MARGIN, g.y + g.h + sp.QUAD_MARGIN):
                for x in range(g.x - sp.QUAD_MARGIN, g.x + g.w + sp.QUAD_MARGIN):
                    inside = g.x <= x < g.x + g.w and g.y <= y < g.y + g.h
                    self.assertTrue(0 <= x < aw and 0 <= y < ah)
                    if not inside:
                        self.assertEqual(data[y * aw + x], 0, (g.code, x, y))


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestGlyphQuads(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.font = sign_font()
        cls.cube = sp.parse_cube()
        cls.aw, cls.ah = 1024, 1024

    def quads(self, text, camera):
        glyphs = sp.layout_sign_text(self.font, text)
        return glyphs, sp.glyph_quads(self.cube, glyphs, self.aw, self.ah, camera)

    def test_visible_faces(self):
        c = self.cube
        self.assertEqual(sp.visible_faces(c, (0, 0, -3)), [0])
        self.assertEqual(sp.visible_faces(c, (3, 0, 0)), [1])
        self.assertEqual(sp.visible_faces(c, (3, 3, 3)), [1, 2, 4])
        self.assertEqual(sp.visible_faces(c, (0, 0, -1)), [])      # exactly on the plane: edge on
        self.assertEqual(sp.visible_faces(c, (0, 0, 0)), [])       # inside

    def test_quad_counts(self):
        glyphs, q = self.quads('152', (0, 0, -3))
        self.assertEqual(len(q), 3 * 6)
        glyphs, q = self.quads('LEFT', (2, 2, 2))
        self.assertEqual(len(q), 3 * 4 * 6)

    def test_quads_lie_in_the_face_and_map_through_the_cube_uvs(self):
        for text in ('152', '!', 'LEFT', 'r#Z8', 'b hin  y  '):
            for camera in ((0, 0, -3), (3, 0, 0), (0, 0, 3), (-3, 0, 0), (0, 3, 0), (0, -3, 0), (2.5, 2.5, 2.5)):
                glyphs, q = self.quads(text, camera)
                faces = sp.visible_faces(self.cube, camera)
                self.assertEqual(len(q), len(faces) * len(glyphs) * 6)
                per = len(glyphs) * 6
                for fi, face in enumerate(faces):
                    n = self.cube['vertices'][face * 4][1]
                    axis = [i for i in range(3) if n[i] != 0][0]
                    for k, v in enumerate(q[fi * per:(fi + 1) * per]):
                        self.assertEqual(v[axis], n[axis])            # coplanar with the face
                        for a in range(3):
                            self.assertLessEqual(abs(v[a]), 1.0)      # inside the face square
                        self.assertTrue(0.0 <= v[3] <= 1.0 and 0.0 <= v[4] <= 1.0)
                    # the quad of glyph i spans the glyph rectangle grown by the margin and clipped to the canvas: its
                    # canvas texels (u, v of the face) and its atlas texels move together
                    for i, g in enumerate(glyphs):
                        tri = q[fi * per + i * 6:fi * per + i * 6 + 6]
                        c0, c2 = tri[0], tri[2]   # corners 0 and 2 of the quad: triangles (0, 1, 2) and (0, 2, 3)
                        expect = sp.clip_glyph({'x': g['x'] - sp.QUAD_MARGIN, 'y': g['y'] - sp.QUAD_MARGIN,
                                                'w': g['w'] + 2 * sp.QUAD_MARGIN, 'h': g['h'] + 2 * sp.QUAD_MARGIN,
                                                'ax': g['ax'] - sp.QUAD_MARGIN, 'ay': g['ay'] - sp.QUAD_MARGIN})
                        x0, y0, x1, y1, ax, ay = expect
                        self.assertAlmostEqual(c0[3], ax / self.aw, places=9)
                        self.assertAlmostEqual(c0[4], ay / self.ah, places=9)
                        self.assertAlmostEqual(c2[3], (ax + x1 - x0) / self.aw, places=9)
                        self.assertAlmostEqual(c2[4], (ay + y1 - y0) / self.ah, places=9)
                        for (px, py), vert in zip(((x0, y0), (x1, y1)), (c0, c2)):
                            want = sp.face_point(self.cube, face, px / 512, py / 512)
                            for a in range(3):
                                self.assertAlmostEqual(vert[a], want[a], places=9)

    def test_texel_correspondence_of_the_original(self):
        # The original copies the back buffer to the texture without scaling: canvas pixel (px, py) is texel (px, py), so
        # the glyph's atlas texel (ax + i, ay + j) belongs at canvas (g.x + i, g.y + j). Check the quad for "152".
        glyphs, q = self.quads('152', (0, 0, -3))
        for i, g in enumerate(glyphs):
            tri = q[i * 6:i * 6 + 6]
            # the face is the front face: u = (x + 1) / 2, v = (1 - y) / 2
            u0, v0 = (tri[0][0] + 1) / 2, (1 - tri[0][1]) / 2
            self.assertAlmostEqual(u0 * 512, g['x'] - sp.QUAD_MARGIN, places=6)
            self.assertAlmostEqual(v0 * 512, g['y'] - sp.QUAD_MARGIN, places=6)
            self.assertAlmostEqual(tri[0][3] * self.aw, g['ax'] - sp.QUAD_MARGIN, places=6)


class TestFogEquivalence(unittest.TestCase):
    """The port draws the cube (sign texel, lit, fogged), then the glyph quad (text colour, lit, fogged, alpha =
    coverage). That equals the original's baked texel, lit and fogged, for black and white fog."""

    def test_by_hand(self):
        # sign texel 0.5, full coverage, lit 0.5, fog factor 0.5, white fog: 0.5 * 0.5 * (0, 0, 16/255) + 0.5 * 1
        got = sp.port_pixel((0.5, 0.5, 0.5), 1.0, 0.5, 0.5, 1.0)
        self.assertAlmostEqual(got[0], 0.5)
        self.assertAlmostEqual(got[1], 0.5)
        self.assertAlmostEqual(got[2], 0.5 + 0.25 * 16 / 255)
        # black fog, no coverage: the sign texel, lit and faded: 0.5 * 0.5 * 0.8 + 0
        got = sp.port_pixel((0.8, 0.8, 0.8), 0.0, 0.5, 0.5, 0.0)
        self.assertAlmostEqual(got[0], 0.2)

    def test_equal_on_a_grid(self):
        texels = [(0.0, 0.0, 0.0), (1.0, 1.0, 1.0), (0.25, 0.5, 0.75), (0.9, 0.1, 0.4)]
        for fog in (0.0, 1.0):
            for sign in texels:
                for c in (0.0, 0.25, 0.5, 0.75, 1.0):
                    for lit in (0.1, 80 / 255, 1.0):
                        for f in (0.0, 0.2, 0.5, 1.0):
                            a = sp.original_pixel(sign, c, lit, f, fog)
                            b = sp.port_pixel(sign, c, lit, f, fog)
                            for x, y in zip(a, b):
                                self.assertAlmostEqual(x, y, places=12)

    def test_text_colour_is_the_blitz_black(self):
        # Blitz draws black text as 0x10 (gxfont.cpp:34-36) = blue 16
        text = GXFONT.read_text(encoding='latin-1')
        self.assertIn('if( !(t_canvas->getColor()&0xffffff) ) t_canvas->setColor( 0x10 );', text)
        vert = (ROOT / 'src/engine/render/shaders/sign_text.vert').read_text()
        self.assertIn('float3(0.0f, 0.0f, 16.0f / 255.0f)', vert)
        frag = (ROOT / 'src/engine/render/shaders/sign_text.frag').read_text()
        self.assertIn('lerp(fogColor, vcolor.rgb, fogFactor), vcolor.a * coverage', frag)

    def test_fog_factor_is_linear(self):
        self.assertEqual(sp.fog_factor(0.5, 1.0, 2.8), 1.0)
        self.assertAlmostEqual(sp.fog_factor(1.9, 1.0, 2.8), 0.5)
        self.assertEqual(sp.fog_factor(3.0, 1.0, 2.8), 0.0)
        self.assertAlmostEqual(sp.fog_factor(2.4, 0.0, 4.8), 0.5)


class TestDepthBiasAndTextureFlags(unittest.TestCase):
    def test_bias_constant_and_formula(self):
        src = (ROOT / 'src/engine/render/scene_renderer.cpp').read_text()
        self.assertIn('constexpr float kSignDepthBias = 2.0f * 9.5367431640625e-07f;', src)
        self.assertEqual(9.5367431640625e-07, 2.0 ** -20)
        self.assertEqual(sp.SIGN_DEPTH_BIAS, 2.0 ** -19)
        mat = (ROOT / 'src/core/mat4.h').read_text()
        self.assertIn('r.m[c * 4 + 2] -= bias * a.m[c * 4 + 3];', mat)

    def test_biased_depth_is_closer_by_exactly_the_bias(self):
        for z, w in ((0.002, 0.0021), (1.0, 3.0), (5.0, 10.0), (9.9, 10.0)):
            self.assertAlmostEqual(z / w - sp.biased_depth(z, w), sp.SIGN_DEPTH_BIAS, places=12)

    def test_sign_texture_flags_in_the_game_layer(self):
        text = (ROOT / 'src/game/floor_sign.h').read_text()
        self.assertIn('constexpr std::uint16_t kSignTextureFlags = 1 | 8;', text)

    @unittest.skipUnless(HAVE_REF, 'the reference snapshot is not here')
    def test_atlas_chain_is_capped_at_the_bleed_free_level(self):
        # D-162: the sign font's atlas has a chain deeper than its bleed-free depth; the upload stops at level 3 and the
        # sign draw samples it trilinear, so no level that mixes neighbouring glyphs is reachable.
        chars = ''.join(chr(c) for c in range(32, 123))
        data = fonts.convert(SIGN_FONT.read_bytes(), 128, 'gfx/pretext.ttf', chars)['data']
        mips, bleed = data[2], data[3]
        self.assertEqual(bleed, fonts.BLEED_FREE_LEVELS)
        self.assertEqual(bleed, 3)
        self.assertGreater(mips - 1, bleed, 'the chain must be deeper than the bleed-free depth for the cap to matter')
        font_cpp = (ROOT / 'src/engine/render/font.cpp').read_text()
        self.assertIn('view.bleedFreeMips < view.mipCount - 1u', font_cpp)
        self.assertNotRegex(font_cpp, r'glGenerateMipmap\(')
        self.assertIn('static_cast<GLint>(lastLevel), GL_ALPHA', font_cpp)
        renderer = (ROOT / 'src/engine/render/scene_renderer.cpp').read_text()
        draw = renderer[renderer.index('void SceneRenderer::Impl::DrawCanvasText'):]
        draw = draw[:draw.index('glDrawArrays')]
        self.assertIn('GL_TEXTURE_MIN_FILTER, font->view.mipCount > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR', draw)

    def test_original_canvas_has_no_mipmaps(self):
        # CreateTexture(512, 512) in game.bb:2098 passes no flags (default 0 -> no MIPMAP bit 8)
        text = GAME_BB.read_bytes().decode('cp1252').replace('\r', '') if GAME_BB.is_file() else ''
        if text:
            self.assertRegex(text, r'FloorNumberTexture\(floornum\) ?= ?CreateTexture\(512, ?512\)')


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestLogoCheck(unittest.TestCase):
    """The shared logo (M4 step 4.2, D-140, DEVIATION(D-123); approved by the owner on 2026-12-03). The logos of scp.jpg and
    scpdone.jpg are NOT pixel-identical above the label rectangle (D-138 measured that and left both images in), but they differ
    by JPEG noise only and the owner accepts it: with both label lines covered by the converter one logo ships for both screens
    and both languages, the English scp.jpg in game.pak. These tests keep the facts that justify it (a different picture would
    fail them) and check that the pipeline ships exactly that one image."""

    def test_logos_differ_by_jpeg_noise_only(self):
        for lang, max_peak in (('en', 10), ('ru', 15)):
            r = logo_report.compare(lang)
            self.assertTrue(r['sizes_equal'])
            self.assertEqual(r['size'], (640, 480))
            self.assertGreater(r['differing'], 0, lang)                  # not identical, and the owner accepted that
            self.assertEqual(r['max_difference'], max_peak, lang)         # noise, not a different picture
            self.assertGreater(r['psnr_db'], 45.0, lang)                  # far below the DXT1 error (about 38.7 dB)
            self.assertGreaterEqual(r['first_row'], 160, lang)            # the black rows above the logo are identical
            self.assertLess(r['last_row'], logo_report.COVER_TOP, lang)

    def test_the_russian_player_sees_the_english_logo_within_noise(self):
        r = logo_report.compare_shipped('ru')
        self.assertLessEqual(r['max_difference'], 17)
        self.assertGreater(r['psnr_db'], 45.0)                             # 47.7 dB measured
        self.assertLess(r['last_row'], logo_report.COVER_TOP)
        self.assertEqual(logo_report.compare_shipped('en')['differing'], 0)  # the shipped file against itself

    def test_the_shipped_logo_is_the_largest_file(self):
        sizes = logo_report.file_sizes()
        self.assertEqual(max(sizes, key=sizes.get), ('en', 'scp.jpg'))

    def test_both_label_lines_are_covered_by_one_rectangle(self):
        from assets import textures
        for base in ('gfx/scpdone.jpg', 'gfx/scp.jpg'):
            size, rect = textures.PROMPT_COVERS[base]
            self.assertEqual((size, rect), ((640, 480), (56, 344, 584, 416)), base)
            self.assertEqual(rect[1], logo_report.COVER_TOP)

    def test_the_pipeline_ships_one_logo(self):
        from assets import plan
        items, report = plan.build_plan()
        logos = [(it.pack, it.path, it.overlay) for it in items if it.path in ('gfx/scp.jpg', 'gfx/scpdone.jpg')]
        self.assertEqual(logos, [('game', 'gfx/scp.jpg', False)])
        self.assertIn('GFX/scpdone.jpg', report['excluded'])
        self.assertIn('GFX/scp.jpg', report['overlay_unused'])
        self.assertIn('GFX/scpdone.jpg', report['overlay_unused'])


if __name__ == '__main__':
    unittest.main()
