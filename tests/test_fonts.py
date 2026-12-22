"""Tests of the font converter (M2 step 6): GDI metrics, text rules, atlas, entry format.

The hand-checkable numbers below were worked out from the font tables (see the comments); the
reader and the renderer in ``font_reader.py`` are written separately from the converter.
"""
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, fonts, plan, ttf  # noqa: E402
import font_reader  # noqa: E402

PRETEXT = ROOT / 'reference/original/scp087b-ee-v4.1/GFX/Pretext.TTF'
# The original's file is read here for its metrics only: the new font must have the same ones.
LIBERATION = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'
SIGN_FONT = ROOT / 'tools/font_sources/stairwell_type/StairwellType.ttf'     # what ships in its place (D-193)
HAVE_REF = PRETEXT.is_file()


def pretext_chars():
    return ''.join(chr(c) for c in range(32, 123))


def liberation_chars():
    """The HUD font's ASCII range alone: what the atlas held before M3 step 3.5."""
    return ''.join(chr(c) for c in range(32, 127))


def hud_chars():
    """What the HUD font bakes now: ASCII, the Russian alphabet and the two generated button symbols."""
    return ''.join(fonts.char_set('gfx/courier.ttf', {}))


# SHA-256 of the 10 x 10 coverage of the Cross and Circle symbols, taken before the generator was generalised for Start
# (M3 step 3.6); the symbols must not change.
CROSS_CIRCLE_DIGESTS = {
    0xE000: 'e17f4104bfdedb709517a1fb4d7411c970cc52e7f6ef68ca9ce7f1219669ed9f',
    0xE001: '1b8d744755b766349d59949d3cb527052c10bc4fc92f46c7a8cb3c931baf844e',
}


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestGdiMetrics(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.pre = ttf.TTF(PRETEXT.read_bytes())
        cls.mono = ttf.TTF(LIBERATION.read_bytes())
        cls.sign = ttf.TTF(SIGN_FONT.read_bytes())

    def test_tables(self):
        p, m = self.pre, self.mono
        self.assertEqual((p.units_per_em, p.win_ascent, p.win_descent), (1000, 1034, 233))
        self.assertEqual((m.units_per_em, m.win_ascent, m.win_descent), (2048, 1705, 615))
        self.assertEqual(p._vdmx[100], (104, -24))
        self.assertEqual(p.hdmx_ppems(), list(range(9, 25)))      # no record at ppem 100
        self.assertEqual(p.ltsh_linear_from(), 25)                  # linear above ppem 25
        self.assertEqual((m.vdmx_ppems(), m.hdmx_ppems()), ([], []))
        self.assertTrue(all(p.has_char(c) for c in range(32, 123)))
        self.assertTrue(all(m.has_char(c) for c in range(32, 127)))
        self.assertEqual(p.advance_units(p.glyph_index(ord('1'))), 855)
        self.assertEqual(p.glyph_bounds(p.glyph_index(ord(' '))), None)

    def test_cell_height_to_em_pretext(self):
        # CreateFont(128): the VDMX table has exactly one ppem with cell height 128 (the cell of
        # ppem 99 is 127, of 101 is 129): em 100, ascent 104, descent 24.
        g = ttf.gdi_font(self.pre, 128)
        self.assertEqual((g.ppem, g.ascent, g.descent, g.height, g.internal_leading),
                         (100, 104, 24, 128, 28))
        self.assertEqual(g.vertical_source, 'VDMX')
        self.assertEqual([sum(ttf._cell_at(self.pre, p)[:2]) for p in (99, 100, 101)],
                         [127, 128, 129])
        # Without VDMX the rule gives the same numbers: ceil(1034 * 100 / 1000) = 104,
        # ceil(233 * 100 / 1000) = 24.
        self.assertEqual((-(-1034 * 100 // 1000), -(-233 * 100 // 1000)), (104, 24))

    def test_vdmx_rows_are_the_ceilings_of_the_win_metrics(self):
        # the evidence for rule 2 of docs/ASSETS.md "What GDI reports": every VDMX row of
        # Pretext is ceil(winAscent * ppem / upem) and ceil(winDescent * ppem / upem)
        p = self.pre
        self.assertEqual(len(p._vdmx), 248)
        for ppem, (ymax, ymin) in p._vdmx.items():
            self.assertEqual((ymax, -ymin), (-(-p.win_ascent * ppem // p.units_per_em),
                                             -(-p.win_descent * ppem // p.units_per_em)), ppem)

    def test_cell_height_to_em_liberation(self):
        # CreateFont(18): no VDMX, so ceil(1705 * p / 2048) + ceil(615 * p / 2048): ppem 14 gives
        # 12 + 5 = 17, ppem 15 gives 13 + 5 = 18, ppem 16 gives 14 + 5 = 19.
        g = ttf.gdi_font(self.mono, 18)
        self.assertEqual((g.ppem, g.ascent, g.descent, g.height, g.internal_leading),
                         (15, 13, 5, 18, 3))
        self.assertEqual(g.vertical_source, 'win metrics')
        self.assertEqual([sum(ttf._cell_at(self.mono, p)[:2]) for p in (14, 15, 16)],
                         [17, 18, 19])
        self.assertEqual(g.external_leading, 0)

    def test_a_height_no_em_size_reaches_stops_the_build(self):
        with self.assertRaises(ttf.TTFError):
            ttf.gdi_font(self.mono, 16)          # cells jump from 15 (ppem 13) to 17 (ppem 14)
        with self.assertRaises(ttf.TTFError):
            ttf.gdi_font(self.mono, -18)         # em heights are not used by the game

    def test_advances_and_abc(self):
        g = ttf.gdi_font(self.pre, 128)
        # hmtx 855 units at ppem 100 = 85.5 px: halves round up -> 86 (Pillow's FreeType agrees)
        self.assertEqual(g.advance(ord('1')), 86)
        self.assertEqual(g.advance(ord('P')), 66)        # 664 units -> 66.4
        self.assertEqual(g.advance(ord(' ')), 38)        # 381 units -> 38.1
        # 'q': advance 555 -> 56; xMin -30 -> -3.0 (floor -3), xMax 548 -> 54.8 (ceil 55):
        # A = -3, B = 55 + 3 = 58, C = 56 - 55 = 1.
        self.assertEqual(g.abc(ord('q')), (-3, 58, 1))
        # '@': advance 389 -> 39; xMin -33 -> floor(-3.3) = -4, xMax 424 -> ceil(42.4) = 43:
        # A = -4, C = 39 - 43 = -4: Blitz widens the cell by 4 + 4 and draws it 4 to the right.
        self.assertEqual(g.abc(ord('@')), (-4, 47, -4))
        self.assertEqual(g.blitz_width(ord('@')), (47, 4))
        self.assertEqual(g.blitz_width(ord('q')), (59, 3))       # C >= 0: only the left widening
        self.assertEqual(g.blitz_width(ord('1')), (86, 0))       # positive bearings: unchanged
        self.assertEqual(g.abc(ord(' ')), (0, 0, 38))

    def test_string_widths_pretext(self):
        g = ttf.gdi_font(self.pre, 128)

        def width(s):
            return sum(g.blitz_width(ord(c))[0] for c in s)
        # "123": three digits of 86 (the digits' bearings are positive on one side only, 0 has
        # A -2 and C -1 and is 89 wide).
        self.assertEqual(width('123'), 258)
        self.assertEqual(width('152'), 258)
        self.assertEqual(width('0'), 89)
        self.assertEqual(width('PAUSED'), 412)
        self.assertEqual(width('YOU DIED'), 516)
        self.assertEqual(width('q@Zb'), 59 + 47 + 64 + 66)       # a random sign string, 236
        self.assertEqual(width(' '), 38)
        self.assertEqual(width('Created by JackFastGame'), 1551)

    def test_the_sign_font_has_the_metrics_of_the_font_it_replaces(self):
        # D-193: every text of the game sits where it did. The cell without a VDMX table is the ceilings of the win metrics.
        p, s = self.pre, self.sign
        self.assertEqual((s.units_per_em, s.win_ascent, s.win_descent), (p.units_per_em, p.win_ascent, p.win_descent))
        g, n = ttf.gdi_font(p, 128), ttf.gdi_font(s, 128)
        self.assertEqual((n.ppem, n.ascent, n.descent, n.height, n.internal_leading), (g.ppem, g.ascent, g.descent, g.height, g.internal_leading))
        self.assertEqual(n.vertical_source, 'win metrics')
        for c in range(32, 127):
            self.assertTrue(s.has_char(c), chr(c))
            self.assertEqual(s.advance_units(s.glyph_index(c)), p.advance_units(p.glyph_index(c)), chr(c))
            self.assertEqual(n.blitz_width(c), g.blitz_width(c), chr(c))       # the width and the shift inside the cell

    def test_string_widths_liberation(self):
        g = ttf.gdi_font(self.mono, 18)
        # 1229 units * 15 / 2048 = 9.0 px for every character
        self.assertEqual({g.advance(c) for c in range(32, 127)}, {9})
        self.assertEqual(sum(g.blitz_width(ord(c))[0] for c in 'Press ESC to continue'), 21 * 9)
        self.assertEqual(sum(g.blitz_width(ord(c))[0] for c in '123'), 27)
        # '%' (xMax 1230 > advance 1229) and '_' (xMin -5, xMax 1233) hang over their cell
        self.assertEqual(g.blitz_width(ord('%')), (10, 0))
        self.assertEqual(g.blitz_width(ord('_')), (11, 1))

    def test_pillow_agrees_with_the_advances_it_is_not_trusted_for(self):
        # Pillow's own layout is not the authority, but FreeType's hinted advances equal ours
        # for every baked character: a sanity check of the rounding rule.
        import io
        from PIL import ImageFont
        for path, height in ((PRETEXT, 128), (SIGN_FONT, 128), (LIBERATION, 18)):
            data = path.read_bytes()
            g = ttf.gdi_font(ttf.TTF(data), height)
            pf = ImageFont.truetype(io.BytesIO(data), g.ppem, layout_engine=ImageFont.Layout.BASIC)
            for c in range(32, 123):
                self.assertEqual(pf.getlength(chr(c)), g.advance(c), (path.name, chr(c)))


class TestTextRules(unittest.TestCase):
    def test_text_centring_arithmetic(self):
        # bbText (bbgraphics.cpp:596-601): x -= width / 2, y -= height / 2 with C++ int division
        self.assertEqual(font_reader.text_origin(258, 128, 256, 256, True, True), (127, 192))
        self.assertEqual(font_reader.text_origin(27, 18, 100, 50, True, True), (87, 41))   # 13, 9
        self.assertEqual(font_reader.text_origin(27, 18, 100, 50, True, False), (87, 50))
        self.assertEqual(font_reader.text_origin(27, 18, 100, 50, False, True), (100, 41))
        self.assertEqual(font_reader.text_origin(27, 18, 100, 50, False, False), (100, 50))
        self.assertEqual(font_reader.text_origin(1, 1, 7, 7, True, True), (7, 7))           # 1 / 2 = 0
        self.assertEqual(font_reader.text_origin(0, 128, 5, 5, True, True), (5, -59))
        self.assertEqual(font_reader.text_origin(258, 128, 5, 5, True, True), (-124, -59))
        for w in range(0, 600):                     # non-negative widths: truncation == floor
            self.assertEqual(font_reader.text_origin(w, 0, 0, 0, True, False)[0], -int(w / 2))


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestConvertedFonts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.pre_blob = fonts.convert(SIGN_FONT.read_bytes(), 128, 'gfx/pretext.ttf', pretext_chars())
        cls.mono_blob = fonts.convert(LIBERATION.read_bytes(), 18, 'gfx/courier.ttf', hud_chars())
        cls.pre = font_reader.read_entry(cls.pre_blob['data'], (1024, 1024))
        cls.mono = font_reader.read_entry(cls.mono_blob['data'],
                                          (cls.mono_blob['width'], cls.mono_blob['height']))

    def test_header_and_metrics(self):
        p, m = self.pre, self.mono
        self.assertEqual((p.ppem, p.cell_height, p.ascent, p.descent, p.internal_leading),
                         (100, 128, 104, 24, 28))
        self.assertEqual((m.ppem, m.cell_height, m.ascent, m.descent, m.internal_leading),
                         (15, 18, 13, 5, 3))
        self.assertEqual((p.glyph_count, p.atlas_w, p.atlas_h, p.mips, p.antialiased),
                         (91, 1024, 1024, 11, False))
        self.assertEqual((m.glyph_count, m.mips, m.antialiased), (95 + 69, 1, True))   # + 66 Russian, 3 symbols
        self.assertEqual((p.first_char, p.last_char, p.default_char), (32, 122, 32))
        self.assertEqual((m.first_char, m.last_char, m.default_char), (32, 0xE002, 32))

    def test_widths_and_font_height_through_the_reader(self):
        p, m = self.pre, self.mono
        self.assertEqual([p.string_width(s) for s in ('PAUSED', 'YOU DIED', '123')],
                         [412, 516, 258])
        self.assertEqual(p.font_height(), 128)
        self.assertEqual(m.string_width('Press ESC to continue'), 189)
        self.assertEqual(m.font_height(), 18)
        # a character that is not baked is drawn as the default character (gxfont.cpp:41-43)
        self.assertEqual(p.string_width('é{'), 2 * p.glyph(' ').advance)

    def test_layout_of_152_on_the_sign(self):
        p = self.pre
        placed = font_reader.layout(p, '152', 256, 256, True, True)
        pens = [dx - g.xoff for _, dx, _, g in placed]
        self.assertEqual(pens, [127, 127 + 86, 127 + 172])
        self.assertTrue(all(dy - g.yoff == 192 for _, _, dy, g in placed))
        canvas, box = font_reader.render(p, '152', 256, 256, True, True, 512, 512)
        x0, y0, x1, y1 = box
        # the ink lies inside the string's line box and the string is centred on the sign
        self.assertTrue(127 <= x0 and x1 <= 127 + 258 and 192 <= y0 and y1 <= 192 + 128)
        self.assertLess(abs((x0 + x1) / 2 - 256), 8)
        self.assertLess(abs((y0 + y1) / 2 - 256), 8)
        self.assertTrue(any(canvas))

    def test_sign_font_is_one_bit_coverage(self):
        data, _, _ = self.pre.levels[0]
        self.assertEqual(set(data), {0, 255})
        mid = self.pre.levels[1][0]
        self.assertTrue(any(v not in (0, 255) for v in mid))       # the box filter makes grey
        self.assertTrue(any(v not in (0, 255) for v in self.mono.levels[0][0]))   # antialiased

    def test_mips_are_the_floor_of_the_2x2_mean(self):
        # independent rebuild of every level of the 1024 x 1024 atlas (square: always 2 x 2)
        data, w, h = self.pre.levels[0]
        for level in range(1, self.pre.mips):
            w2, h2 = max(1, w // 2), max(1, h // 2)
            want = bytes(
                (data[2 * y * w + 2 * x] + data[2 * y * w + 2 * x + 1]
                 + data[(2 * y + 1) * w + 2 * x] + data[(2 * y + 1) * w + 2 * x + 1]) // 4
                for y in range(h2) for x in range(w2))
            self.assertEqual(self.pre.levels[level][0], want, f'level {level}')
            data, w, h = self.pre.levels[level]
        self.assertEqual((w, h, self.pre.levels[-1][0]), (1, 1, bytes([data[0]])))

    def test_mip_chain_of_a_non_square_atlas(self):
        # 4 x 2 -> 2 x 1 (a 1-high level averages pairs) -> 1 x 1
        chain = fonts.mip_chain(bytes([0, 255, 255, 255, 255, 0, 0, 3]), 4, 2)
        self.assertEqual([(lw, lh) for _, lw, lh in chain], [(4, 2), (2, 1), (1, 1)])
        self.assertEqual(chain[1][0], bytes([(0 + 255 + 255 + 0) // 4, (255 + 255 + 0 + 3) // 4]))
        self.assertEqual(chain[2][0], bytes([(chain[1][0][0] + chain[1][0][1]) // 2]))

    def test_atlas_cells_do_not_overlap(self):
        for font, margin in ((self.pre, 1 << self.pre.bleed_free_mips), (self.mono, 1)):
            rects = [(g.x - margin, g.y - margin, g.x + g.w + margin, g.y + g.h + margin)
                     for g in font.glyphs.values() if g.w]
            for x0, y0, x1, y1 in rects:
                self.assertTrue(x0 >= 0 and y0 >= 0 and x1 <= font.atlas_w and y1 <= font.atlas_h)
            for i, a in enumerate(rects):
                for b in rects[i + 1:]:
                    self.assertFalse(a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3])
            self.assertTrue(all(g.x >= 0 and g.y >= 0 for g in font.glyphs.values()))

    def test_padding_keeps_neighbours_out_of_every_safe_mip_level(self):
        self.assertEqual(self.pre.bleed_free_mips, 3)
        self.assertEqual(bleed_violations(self.pre, self.pre.bleed_free_mips), [])
        # the check can see a violation: one more level than the converter guarantees fails
        self.assertTrue(bleed_violations(self.pre, 6))

    def test_every_glyph_bitmap_is_in_the_atlas_as_rasterised(self):
        data = SIGN_FONT.read_bytes()
        gdi = ttf.gdi_font(ttf.TTF(data), 128)
        glyphs = fonts.rasterise(data, gdi, [ord(c) for c in pretext_chars()], True)
        level0, aw, _ = self.pre.levels[0]
        for g in glyphs:
            e = self.pre.glyphs[g.code]
            self.assertEqual((e.w, e.h, e.xoff, e.yoff, e.advance), (g.w, g.h, g.xoff, g.yoff,
                                                                    g.advance), chr(g.code))
            for row in range(g.h):
                self.assertEqual(level0[(e.y + row) * aw + e.x:(e.y + row) * aw + e.x + g.w],
                                 g.pixels[row * g.w:(row + 1) * g.w])
        self.assertEqual(self.pre.glyphs[32].w, 0)                  # the space has an advance only
        self.assertEqual(self.pre.glyphs[32].advance, 38)

    def test_one_more_bleed_free_level_would_not_fit_1024(self):
        data = SIGN_FONT.read_bytes()
        glyphs = [g for g in fonts.rasterise(data, ttf.gdi_font(ttf.TTF(data), 128),
                                             range(32, 123), True) if g.w]
        for m, area, fits in ((3, 645888, True), (4, 1010688, False)):
            a = 1 << m
            cells = [(g.code, fonts._round_up(g.w + 2 * a, a), fonts._round_up(g.h + 2 * a, a))
                     for g in glyphs]
            self.assertEqual(sum(w * h for _, w, h in cells), area)
            self.assertEqual(fonts.pack_cells(cells, a) is not None, fits)

    def test_determinism(self):
        again = fonts.convert(SIGN_FONT.read_bytes(), 128, 'gfx/pretext.ttf', pretext_chars())
        self.assertEqual(again['data'], self.pre_blob['data'])
        again = fonts.convert(LIBERATION.read_bytes(), 18, 'gfx/courier.ttf', hud_chars())
        self.assertEqual(again['data'], self.mono_blob['data'])

    def test_same_output_for_any_number_of_jobs(self):
        items, report = plan.build_plan()
        one = cli._convert_fonts(items, report, 1)
        two = cli._convert_fonts(items, report, 2)
        self.assertEqual(sorted(p for _, p in one), ['gfx/courier.ttf', 'gfx/menu.ttf', 'gfx/pretext.ttf'])   # M6: + menu
        for key in one:
            self.assertEqual([r['data'] for r in one[key]], [r['data'] for r in two[key]])
        self.assertEqual(one[('game', 'gfx/pretext.ttf')][0]['data'], self.pre_blob['data'])
        self.assertEqual(one[('game', 'gfx/courier.ttf')][0]['data'], self.mono_blob['data'])


class TestEntryFormat(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # A small, quick entry of each kind from the Liberation file (aliased + mips under the
        # sign font's rules, antialiased without mips under the HUD font's).
        cls.data = LIBERATION.read_bytes()
        cls.sign = fonts.convert(cls.data, 18, 'gfx/pretext.ttf', 'AB1 ')
        cls.hud = fonts.convert(cls.data, 18, 'gfx/courier.ttf', 'AB1 ')

    def test_header_round_trip(self):
        for r, aliased in ((self.sign, True), (self.hud, False)):
            blob = r['data']
            f = font_reader.read_entry(blob, (r['width'], r['height']))
            s = r['stats']
            self.assertEqual((f.ppem, f.cell_height, f.ascent, f.descent, f.internal_leading,
                              f.external_leading), (15, 18, 13, 5, 3, 0))
            self.assertEqual((f.glyph_count, f.atlas_w, f.atlas_h, f.mips, f.bleed_free_mips,
                              f.antialiased), (4, s['atlas_width'], s['atlas_height'], s['mips'],
                                               s['bleed_free_mips'], not aliased))
            self.assertEqual(sorted(f.glyphs), [32, 49, 65, 66])
            self.assertEqual((f.first_char, f.last_char, f.default_char), (32, 66, 32))
            raw = struct.unpack_from('<BBBBHHHHhhhhhHHHHHIIII', blob, 0)
            self.assertEqual((raw[0], raw[16], raw[18], raw[19]), (1, 16, 48, f.atlas_offset))
            self.assertEqual(f.atlas_offset, 48 + 16 * 4)               # 112, already 16-aligned
            self.assertEqual(len(blob), f.atlas_offset + sum(len(d) for d, _, _ in f.levels))
        self.assertEqual(self.sign['stats']['mips'], 8)                  # 128 x 128 ... 1 x 1
        self.assertEqual(self.hud['stats']['mips'], 1)

    def test_reader_rejects_damage(self):
        blob = bytearray(self.hud['data'])
        meta = (self.hud['width'], self.hud['height'])
        font_reader.read_entry(bytes(blob), meta)

        def patched(offset, fmt, value):
            b = bytearray(blob)
            struct.pack_into('<' + fmt, b, offset, value)
            return bytes(b)
        bad = {
            'truncated': bytes(blob[:-1]), 'long': bytes(blob) + b'\0',
            'version': patched(0, 'B', 2), 'flags': patched(1, 'B', 3),
            'atlas width not a power of two': patched(4, 'H', 100),
            'atlas too wide': patched(4, 'H', 2048),
            'mip count': patched(2, 'B', 3), 'glyph count': patched(8, 'H', 9),
            'height': patched(12, 'h', 30), 'record size': patched(28, 'H', 20),
            'glyph table position': patched(32, 'I', 64), 'atlas size': patched(40, 'I', 7),
            'glyph out of the atlas': patched(48 + 4, 'H', 4000),
            'codes out of order': patched(48, 'H', 90),
            'zero advance': patched(48 + 14, 'H', 0),
            'ink above the line': patched(48 + 16 + 12, 'h', -3),
        }
        for what, b in bad.items():
            with self.assertRaises(font_reader.FontFormatError, msg=what):
                font_reader.read_entry(b, meta)
        with self.assertRaises(font_reader.FontFormatError):
            font_reader.read_entry(bytes(blob), (1, 1))

    def test_a_missing_glyph_stops_the_build(self):
        with self.assertRaises(fonts.FontError):
            fonts.convert(self.data, 18, 'gfx/courier.ttf', '\N{CJK UNIFIED IDEOGRAPH-4E2D}')

    def test_pack_cells(self):
        cells = [(c, 24 + 8 * (c % 5), 16 + 8 * (c % 7)) for c in range(60)]
        packed = fonts.pack_cells(cells, 8)
        pos, w, h = packed
        self.assertEqual(packed, fonts.pack_cells(list(reversed(cells)), 8))   # order-independent
        self.assertTrue(w <= 1024 and h <= 1024 and w & (w - 1) == 0 and h & (h - 1) == 0)
        for i, (c, cw, ch) in enumerate(cells):
            x, y = pos[c]
            self.assertTrue(x % 8 == 0 and y % 8 == 0 and x + cw <= w and y + ch <= h)
            for c2, cw2, ch2 in cells[i + 1:]:
                x2, y2 = pos[c2]
                self.assertFalse(x < x2 + cw2 and x2 < x + cw and y < y2 + ch2 and y2 < y + ch)
        self.assertIsNone(fonts.pack_cells([(1, 1200, 8)], 8))
        self.assertIsNone(fonts.pack_cells([(c, 128, 128) for c in range(80)], 8))   # 80 > 64


def bleed_violations(font, levels):
    """Glyphs whose bilinear footprint at some mip level 0..``levels`` reaches ink that belongs
    to another glyph: the texels within one texel of the ink's texel box must be zero unless
    they lie in the glyph's own texel box (the texels a quad's samples can touch)."""
    bad = []
    for level in range(min(levels, font.mips - 1) + 1):
        data, w, h = font.levels[level]
        for g in font.glyphs.values():
            if not g.w:
                continue
            tx0, ty0 = g.x >> level, g.y >> level
            tx1, ty1 = (g.x + g.w - 1) >> level, (g.y + g.h - 1) >> level
            for ty in range(max(0, ty0 - 1), min(h, ty1 + 2)):
                for tx in range(max(0, tx0 - 1), min(w, tx1 + 2)):
                    own = tx0 <= tx <= tx1 and ty0 <= ty <= ty1
                    if not own and data[ty * w + tx]:
                        bad.append((chr(g.code), level, tx, ty))
    return bad


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestDerivation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.items, cls.report = plan.build_plan()

    def test_pretext_set_from_the_sign_code(self):
        chars, notes = self.report['font_chars']['gfx/pretext.ttf']
        self.assertEqual(sorted(ord(c) for c in chars), list(range(32, 123)))
        self.assertIn('random sign characters', notes)           # Chr(Rand(33,122))
        self.assertIn('sign text literals', notes)
        self.assertEqual(fonts.char_set('gfx/pretext.ttf', self.report['font_chars']),
                         list(pretext_chars()))
        # every literal of the texts drawn with the sign font is in the set
        for s in ('PAUSED', 'YOU DIED', 'Created by JackFastGame', 'Thank you for playing',
                  '!', '662', 'LEFT', 'D AT ', 'stop', 'CA T ON', 'pro l m', 'b hin  y  ', ' ',
                  'ifrfk', 'pr  l m'):
            self.assertTrue(set(s) <= set(pretext_chars()), s)

    def test_courier_set_from_the_text_calls(self):
        chars, _ = self.report['font_chars']['gfx/courier.ttf']
        for s in ('Press ESC to continue', 'Press SPACEBAR to quit', 'Press ESC to restart',
                  'Press +/- to change mouse sensitivity', "Can't pause on this floor",
                  'Sensitivity: 0123456789.',
                  # the ending credits (game.bb:4336, 4348) are drawn with font1: the SetFont font
                  # at game.bb:4011 is in a one-shot block, and every pass ends with SetFont font1
                  'Created by JackFastGame', 'Thank you for playing'):
            self.assertTrue(set(s) <= chars, s)
        self.assertTrue(all(32 <= ord(c) <= 126 for c in chars))
        self.assertEqual(fonts.char_set('gfx/courier.ttf', self.report['font_chars']), list(hud_chars()))

    def test_uses_and_the_unbaked_launcher_font(self):
        uses = self.report['font_uses']
        self.assertEqual({k: [(u.size, u.where) for u in v] for k, v in uses.items()},
                         {'gfx/courier.ttf': [(18, 'game.bb:392 LoadFont')],
                          'gfx/pretext.ttf': [(128, 'game.bb:393 LoadFont')]})   # 16 at :39 skipped

    def test_the_substitute_is_registered_and_the_original_stays_missing(self):
        item = next(i for i in self.items if i.path == 'gfx/courier.ttf')
        self.assertEqual((item.pack, item.source, item.original, item.overlay),
                         ('game', LIBERATION, 'GFX/Courier.ttf', False))
        self.assertIn('Liberation Mono', self.report['substituted']['GFX\\Courier.ttf'])


class TestDerivationRules(unittest.TestCase):
    def make(self, bb, files=('GFX/f.ttf',)):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        game = Path(t.name)
        (game / 'source').mkdir()
        (game / 'source/game.bb').write_bytes(bb.encode('cp1252'))
        for f in files:
            (game / f).parent.mkdir(parents=True, exist_ok=True)
            (game / f).write_bytes(b'x')
        return game

    def test_default_size_and_launcher_skip(self):
        import asset_inventory
        game = self.make('a = LoadFont("GFX\\f.ttf")\r\nb = LoadFont("GFX\\Courier.ttf",16)\r\n'
                         'c = LoadFont("GFX\\Courier.ttf",18) ; LoadFont("GFX\\f.ttf",99)\r\n',
                         ('GFX/f.ttf',))
        # 'f.ttf' has no baking rule: stops (D-015); with a rule: size 12 is the LoadFont default
        with self.assertRaises(fonts.FontError):
            fonts.collect(asset_inventory.analyse(game))
        game = self.make('b = LoadFont("GFX\\Courier.ttf",16)\r\nc = LoadFont("GFX\\Courier.ttf")\r\n'
                         'd = LoadFont("GFX\\Courier.ttf",18)\r\n')
        got = fonts.collect(asset_inventory.analyse(game))
        self.assertEqual([(u.size, u.where) for u in got['gfx/courier.ttf']],
                         [(12, 'game.bb:2 LoadFont'), (18, 'game.bb:3 LoadFont')])

    def test_a_character_the_range_lacks_stops_the_build(self):
        game = self.make('hud = LoadFont("GFX\\Courier.ttf",18)\r\nSetFont hud\r\n'
                         'Text 1,1,"caf\xe9"\r\n', ('GFX/Courier.ttf',))
        derived = fonts.derive(game)
        self.assertEqual(derived['gfx/courier.ttf'][0], set('caf\xe9'))
        with self.assertRaises(fonts.FontError):
            fonts.char_set('gfx/courier.ttf', derived)

    def test_text_is_attributed_to_the_font_set_before_it(self):
        game = self.make('big = LoadFont("GFX\\Pretext.ttf",128)\r\nhud = LoadFont("GFX\\Courier.ttf",18)\r\n'
                         'SetFont big\r\nText 1,1,"XYZ"\r\nSetFont hud\r\nText 1,1,"abc"\r\n'
                         'Text 2,2,"n: " + Int(a)\r\n', ('GFX/Pretext.ttf', 'GFX/Courier.ttf'))
        d = fonts.derive(game)
        self.assertEqual(d['gfx/pretext.ttf'][0], set('XYZ'))
        self.assertEqual(d['gfx/courier.ttf'][0], set('abcn: 0123456789.-'))

    def test_a_set_font_lasts_to_the_end_of_its_block_and_functions_start_with_the_main_loop_font(self):
        game = self.make(
            'big = LoadFont("GFX\\Pretext.ttf",128)\r\nhud = LoadFont("GFX\\Courier.ttf",18)\r\n'
            'While q\r\n\tSetFont hud\r\nWend\r\n'
            'Function Credits()\r\n\tIf t = 1 Then\r\n\t\tSetFont big\r\n\t\tText 1,1,"AAA"\r\n'
            '\tEndIf\r\n\tText 2,2,"BBB"\r\nEnd Function\r\n', ('GFX/Pretext.ttf', 'GFX/Courier.ttf'))
        d = fonts.derive(game)
        self.assertEqual(d['gfx/pretext.ttf'][0], set('AAA'))     # inside the block
        self.assertEqual(d['gfx/courier.ttf'][0], set('BBB'))     # after it: the main loop's font

    def test_the_sign_functions_use_the_font_set_where_they_are_called(self):
        game = self.make(
            'big = LoadFont("GFX\\Pretext.ttf",128)\r\nhud = LoadFont("GFX\\Courier.ttf",18)\r\n'
            'SetFont hud\r\n'
            'Function CreateFloor(n)\r\n number$ = ""\r\n number = "LEFT"\r\n'
            ' number = number + Chr(Rand(48,52))\r\n Text(256,256,number,True,True)\r\nEnd Function\r\n'
            'SetFont big\r\nCreateFloor(3)\r\n', ('GFX/Pretext.ttf', 'GFX/Courier.ttf'))
        d = fonts.derive(game)
        self.assertEqual(d['gfx/pretext.ttf'][0], set('LEFT01234') | set('0123456789'))
        self.assertNotIn('LEFT', ''.join(d.get('gfx/courier.ttf', (set(),))[0]))


if __name__ == '__main__':
    unittest.main()


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestHudFontExtension(unittest.TestCase):
    """M3 step 3.5 (D-123, D-137): Cyrillic and the button symbols join the HUD atlas; the ASCII glyphs of
    D-131 must not change."""

    @classmethod
    def setUpClass(cls):
        data = LIBERATION.read_bytes()
        cls.face = ttf.TTF(data)
        old = fonts.convert(data, 18, 'gfx/courier.ttf', liberation_chars())
        new = fonts.convert(data, 18, 'gfx/courier.ttf', hud_chars())
        cls.old = font_reader.read_entry(old['data'], (old['width'], old['height']))
        cls.new = font_reader.read_entry(new['data'], (new['width'], new['height']))

    @staticmethod
    def ink(font, code):
        g = font.glyphs[code]
        data, aw, _ = font.levels[0]
        return bytes(data[(g.y + r) * aw + g.x + c] for r in range(g.h) for c in range(g.w))

    def test_ascii_metrics_and_bitmaps_are_unchanged(self):
        o, n = self.old, self.new
        for field in ('ppem', 'cell_height', 'ascent', 'descent', 'internal_leading', 'external_leading',
                      'default_char', 'antialiased', 'mips'):
            self.assertEqual(getattr(o, field), getattr(n, field), field)
        for code in range(32, 127):
            a, b = o.glyphs[code], n.glyphs[code]
            self.assertEqual((a.w, a.h, a.xoff, a.yoff, a.advance), (b.w, b.h, b.xoff, b.yoff, b.advance),
                             chr(code))
            self.assertEqual(self.ink(o, code), self.ink(n, code), chr(code))
        text = "Can't pause on this floor Press SPACEBAR to quit 0123456789.-"
        self.assertEqual(o.string_width(text), n.string_width(text))

    def test_liberation_mono_covers_every_russian_letter(self):
        letters = [0x401] + list(range(0x410, 0x450)) + [0x451]
        self.assertEqual(len(letters), 66)
        self.assertTrue(all(self.face.has_char(c) for c in letters))
        self.assertEqual(fonts.CYRILLIC, ''.join(map(chr, letters)))
        for c in letters:
            g = self.new.glyphs[c]
            self.assertGreater(g.w * g.h, 0, hex(c))
            # monospace 9, except where Blitz widens the cell for a glyph that hangs over it (D-131 item 2: '%'
            # is 10 and '_' 11 in ASCII; here Л and ъ are 10)
            self.assertEqual(g.advance, 10 if c in (0x41B, 0x44A) else 9, hex(c))
            self.assertTrue(0 <= g.yoff and g.yoff + g.h <= 18, hex(c))

    def test_symbols_are_generated_not_taken_from_the_font(self):
        self.assertFalse(self.face.has_char(fonts.ICON_CROSS) or self.face.has_char(fonts.ICON_CIRCLE))
        self.assertFalse(self.face.has_char(0x2715))       # no cross symbol in the font: why they are drawn
        self.assertEqual(fonts.ICON_CODES, (fonts.ICON_CROSS, fonts.ICON_CIRCLE, fonts.ICON_START))
        self.assertFalse(self.face.has_char(fonts.ICON_START))
        for code in fonts.ICON_CODES[:2]:
            g = self.new.glyphs[code]
            self.assertEqual((g.w, g.h, g.advance), (10, 10, 12))
            self.assertEqual(g.yoff + g.h, 13)             # sits on the baseline (ascent 13)
            self.assertEqual(g.xoff, 1)                    # one pixel of space each side
        cross, circle = self.ink(self.new, fonts.ICON_CROSS), self.ink(self.new, fonts.ICON_CIRCLE)
        for pixels in (cross, circle):
            rows = [pixels[r * 10:(r + 1) * 10] for r in range(10)]
            self.assertEqual(rows, [row[::-1] for row in rows])                    # mirror symmetric
            self.assertEqual(rows, rows[::-1])                                     # and upside down
        self.assertEqual(circle[4 * 10 + 4:4 * 10 + 6], b'\x00\x00')              # a ring: empty middle
        self.assertGreater(max(circle), 200)
        self.assertGreater(cross[4 * 10 + 4], 100)                                 # a cross: ink in the middle

    def test_start_symbol(self):
        # M3 step 3.6 (D-138): the Start button, a rounded bar 14 x 8 on the baseline, advance 16.
        g = self.new.glyphs[fonts.ICON_START]
        self.assertEqual((g.w, g.h, g.advance, g.xoff), (14, 8, 16, 1))
        self.assertEqual(g.yoff + g.h, 13)
        pixels = self.ink(self.new, fonts.ICON_START)
        rows = [pixels[r * 14:(r + 1) * 14] for r in range(8)]
        self.assertEqual(rows, [row[::-1] for row in rows])                        # mirror symmetric
        self.assertEqual(rows, rows[::-1])                                         # and upside down
        self.assertEqual(rows[3][5:9], b'\x00\x00\x00\x00')                        # an outline: empty middle
        self.assertGreater(max(pixels), 200)
        self.assertEqual(rows[0][0], 0)                                            # rounded: the corner is empty
        self.assertGreater(rows[0][7], 200)                                        # and the top edge is inked

    def test_cross_and_circle_are_unchanged_by_the_start_symbol(self):
        # the generator was generalised for Start: Cross and Circle must come out as before (D-137 item 14)
        import hashlib
        digest = {c: hashlib.sha256(self.ink(self.new, c)).hexdigest() for c in (fonts.ICON_CROSS, fonts.ICON_CIRCLE)}
        self.assertEqual(digest, CROSS_CIRCLE_DIGESTS)

    def test_widths_with_a_symbol_and_russian(self):
        n = self.new
        self.assertEqual(n.string_width('Press \ue000 to quit'), 6 * 9 + 12 + 8 * 9)           # 138
        self.assertEqual(n.string_width('\u041d\u0430\u0436\u043c\u0438\u0442\u0435'), 7 * 9)  # Нажмите

    def test_no_character_outside_the_table_changes_the_default(self):
        self.assertEqual(self.new.glyph('\u4e2d').code, 32)      # still the default character, as Blitz does


@unittest.skipUnless(HAVE_REF, 'reference/original not present')
class TestMenuFont(unittest.TestCase):
    """M6 step 6.1 (D-148 items 2 and 3, D-150): the menu font (Liberation Mono at two sizes, Latin and Cyrillic) and
    the generated button symbols; the HUD font and its three symbols do not change."""

    @classmethod
    def setUpClass(cls):
        cls.data = LIBERATION.read_bytes()
        cls.chars = ''.join(fonts.char_set(fonts.MENU_FONT, {}))
        cls.fonts = {}
        for size in fonts.MENU_SIZES:
            blob = fonts.convert(cls.data, size, fonts.MENU_FONT, cls.chars)
            cls.fonts[size] = font_reader.read_entry(blob['data'], (blob['width'], blob['height']))

    @staticmethod
    def ink(font, code):
        g = font.glyphs[code]
        data, aw, _ = font.levels[0]
        return bytes(data[(g.y + r) * aw + g.x + c] for r in range(g.h) for c in range(g.w))

    def rows(self, size, code):
        g = self.fonts[size].glyphs[code]
        pixels = self.ink(self.fonts[size], code)
        return [pixels[r * g.w:(r + 1) * g.w] for r in range(g.h)]

    def test_two_sizes_in_the_menu_pack(self):
        self.assertEqual(fonts.MENU_SIZES, (30, 24))
        items, report = plan.build_plan()
        item = next(i for i in items if i.path == fonts.MENU_FONT)
        self.assertEqual((item.pack, item.source, item.overlay), ('menu', LIBERATION, False))
        self.assertEqual(sorted((u.size for u in report['port_font_uses'][fonts.MENU_FONT])), [24, 30])
        self.assertNotIn(fonts.MENU_FONT, report['font_uses'])             # the game's own LoadFont list is unchanged
        self.assertNotIn('GFX\\menu.ttf', report['substituted'])             # no substitute: nothing to replace
        self.assertEqual(fonts.entry_path(fonts.MENU_FONT, 30), 'gfx/menu.ttf.f30')
        self.assertEqual(fonts.entry_path(fonts.MENU_FONT, 24), 'gfx/menu.ttf.f24')

    def test_characters(self):
        codes = {ord(c) for c in self.chars}
        self.assertTrue(set(range(32, 127)) <= codes)                                  # ASCII
        self.assertTrue(set([0x401] + list(range(0x410, 0x450)) + [0x451]) <= codes)    # Cyrillic
        self.assertTrue(set(fonts.MENU_ICON_CODES) <= codes)
        self.assertEqual(len(self.chars), len(codes))
        for size, font in self.fonts.items():
            self.assertEqual(set(font.glyphs), codes, size)

    def test_every_glyph_fits_the_line_and_the_cell_is_the_blitz_size(self):
        # the loader rejects a glyph that leaves its line (src/engine/assets/font_entry.cpp); read_entry applies the
        # same rule. 21 and 22 were not usable: the breve of the Cyrillic Y leaves the line by a pixel there.
        for size, font in self.fonts.items():
            self.assertEqual(font.cell_height, size)
            self.assertFalse(font.antialiased is False)
            self.assertEqual(font.mips, 1)
            for code, g in font.glyphs.items():
                if g.h:
                    self.assertTrue(0 <= g.yoff and g.yoff + g.h <= size, (size, hex(code)))

    def test_monospace_advance(self):
        for size, advance in ((30, 16), (24, 12)):
            font = self.fonts[size]
            for ch in 'Aa0 .Wi' + '\u0414\u044f\u0401':
                self.assertEqual(font.glyph(ch).advance, advance, (size, ch))

    def test_symbols_follow_the_cell_height(self):
        # the ink of a square symbol is 55 % of the cell: 17 at 30, 13 at 24 (and 10 at the HUD font's 18)
        self.assertEqual([fonts.icon_ink(c) for c in (18, 24, 30)], [10, 13, 17])
        for size, ink in ((30, 17), (24, 13)):
            font = self.fonts[size]
            for code in (fonts.ICON_CROSS, fonts.ICON_CIRCLE, fonts.ICON_TRIANGLE, fonts.ICON_SQUARE,
                         fonts.ICON_DPAD, fonts.ICON_STICK):
                g = font.glyphs[code]
                self.assertEqual((g.w, g.h), (ink, ink), (size, hex(code)))
                self.assertEqual(g.yoff + g.h, font.ascent, (size, hex(code)))       # on the baseline
                self.assertEqual(g.xoff, (g.advance - g.w) // 2)
            for code in (fonts.ICON_START, fonts.ICON_SELECT):
                g = font.glyphs[code]
                self.assertEqual((g.w, g.h), (ink * 14 // 10, ink * 8 // 10), (size, hex(code)))
            for code in (fonts.ICON_L, fonts.ICON_R):
                g = font.glyphs[code]
                self.assertEqual((g.w, g.h), (ink * 16 // 10, ink * 9 // 10), (size, hex(code)))

    def assertMirrored(self, rows, mirrored, label):
        # the menu font's symmetric symbols are made exactly symmetric (icon_pixels, menu_style): PIL's thick diagonal
        # lines alone differ by a supersampled pixel between the two sides
        self.assertEqual(rows, mirrored, label)

    def test_symbols_are_inked_distinct_and_symmetric(self):
        for size, font in self.fonts.items():
            seen = {}
            for code in fonts.MENU_ICON_CODES:
                g = font.glyphs[code]
                self.assertGreater(g.w * g.h, 0)
                pixels = self.ink(font, code)
                self.assertGreater(max(pixels), 200, (size, hex(code)))
                self.assertGreater(sum(1 for v in pixels if v == 0), 0, (size, hex(code)))   # not a solid block
                key = (g.w, g.h, pixels)
                self.assertNotIn(key, seen, (size, hex(code), hex(seen.get(key, 0))))
                seen[key] = code
                self.assertLessEqual(g.xoff + g.w, g.advance)
                self.assertGreaterEqual(g.advance - g.w, 2)                              # space around the ink
            for code in (fonts.ICON_CROSS, fonts.ICON_CIRCLE, fonts.ICON_SQUARE, fonts.ICON_DPAD, fonts.ICON_STICK):
                rows = self.rows(size, code)
                self.assertMirrored(rows, [r[::-1] for r in rows], (size, hex(code)))      # mirror symmetric
                self.assertMirrored(rows, rows[::-1], (size, hex(code)))                    # and upside down
            for code in (fonts.ICON_TRIANGLE, fonts.ICON_SELECT):
                rows = self.rows(size, code)
                self.assertMirrored(rows, [r[::-1] for r in rows], (size, hex(code)))      # left and right
            for code in (fonts.ICON_START, fonts.ICON_SELECT):                              # an outline: empty ring
                rows = self.rows(size, code)
                self.assertEqual(rows[0][0], 0)                                             # rounded corner
                self.assertGreater(rows[0][len(rows[0]) // 2], 200)                         # top edge inked
            self.assertEqual(self.rows(size, fonts.ICON_CIRCLE)[len(self.rows(size, fonts.ICON_CIRCLE)) // 2][
                len(self.rows(size, fonts.ICON_CIRCLE)[0]) // 2], 0)                       # a ring: empty middle

    def test_menu_marks(self):
        # Start carries a triangle and Select two bars in the menu font (menu_style); the HUD font's Start is the plain
        # outline of M3. At the big size the middle of the bar is inked by the mark.
        big = self.fonts[30]
        start_rows = self.rows(30, fonts.ICON_START)
        mid = start_rows[len(start_rows) // 2]
        self.assertGreater(max(mid[len(mid) // 2 - 3:len(mid) // 2 + 3]), 100)
        plain = fonts.icon_pixels(fonts.ICON_START, 18)
        self.assertEqual(len(plain), 14 * 8)
        self.assertNotEqual(fonts.icon_pixels(fonts.ICON_START, 18, menu_style=True), plain)

    def test_hud_symbols_are_unchanged(self):
        import hashlib
        self.assertEqual(fonts.ICON_CODES, (fonts.ICON_CROSS, fonts.ICON_CIRCLE, fonts.ICON_START))
        self.assertEqual(fonts.MENU_ICON_CODES[:3], fonts.ICON_CODES)         # E000 Cross, E001 Circle, E002 Start stay
        self.assertEqual((fonts.ICON_CROSS, fonts.ICON_CIRCLE, fonts.ICON_START), (0xE000, 0xE001, 0xE002))
        digest = {c: hashlib.sha256(fonts.icon_pixels(c, 18)).hexdigest() for c in (fonts.ICON_CROSS, fonts.ICON_CIRCLE)}
        self.assertEqual(digest, CROSS_CIRCLE_DIGESTS)
        hud = fonts.convert(self.data, 18, 'gfx/courier.ttf', hud_chars())
        font = font_reader.read_entry(hud['data'], (hud['width'], hud['height']))
        self.assertEqual(sorted(c for c in font.glyphs if 0xE000 <= c <= 0xF8FF), [0xE000, 0xE001, 0xE002])
        self.assertEqual((hud['width'], hud['height'], len(font.glyphs)), (128, 256, 164))

    def test_codes_have_names_and_no_font_glyph(self):
        face = ttf.TTF(self.data)
        for code in fonts.MENU_ICON_CODES:
            self.assertIn(code, fonts.ICON_NAMES)
            self.assertFalse(face.has_char(code))
        self.assertEqual(len(set(fonts.ICON_NAMES.values())), len(fonts.MENU_ICON_CODES))
        self.assertEqual(sorted(fonts.MENU_ICON_CODES), list(range(0xE000, 0xE00A)))
