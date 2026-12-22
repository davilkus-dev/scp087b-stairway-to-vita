"""M3 step 3.5: the 2D rules (centring, handles, colour packing, the 960 x 544 Graphics size, gamma, vignette) against
hand values worked out from game.bb, and the string files of the port (assets/strings)."""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import fonts  # noqa: E402
import draw2d_port as d2  # noqa: E402
import font_reader  # noqa: E402
import loader_port  # noqa: E402

GAME_BB = ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb'
LIBERATION = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'
STRINGS = ROOT / 'assets/strings'


def hud_font():
    data = LIBERATION.read_bytes()
    chars = ''.join(sorted(set(fonts.char_set('gfx/courier.ttf', {})), key=ord))
    blob = fonts.convert(data, 18, 'gfx/courier.ttf', chars)
    return blob, font_reader.read_entry(blob['data'], (blob['width'], blob['height']))


class TestCoordinateRule(unittest.TestCase):
    """The 2D coordinate rule: GraphicsWidth() = 960, GraphicsHeight() = 544, 1 virtual pixel = 1 screen pixel."""

    def test_graphics_size(self):
        self.assertEqual((d2.GRAPHICS_WIDTH, d2.GRAPHICS_HEIGHT), (960, 544))

    def test_centred_image_game_bb_385(self):
        # scp.jpg and scpdone.jpg are 640 x 480: (960/2) - (640/2) = 160, (544/2) - (480/2) = 32
        self.assertEqual(d2.centred_image(640, 480), (160, 32))
        # the intro images the converter made for 960 x 544 are 960 x 540: x 0, y 272 - 270 = 2
        self.assertEqual(d2.centred_image(960, 540), (0, 2))
        # two integer divisions, not one: an odd size is not centred to the half pixel
        self.assertEqual(d2.centred_image(641, 481), (480 - 320, 272 - 240))

    def test_draw_image_handles(self):
        self.assertEqual(d2.image_origin(100, 50), (100, 50))                       # LoadImage: handle (0, 0)
        hx, hy = d2.mid_handle(64, 64)
        self.assertEqual(d2.image_origin(100, 50, hx, hy), (68, 18))                 # MidHandle
        self.assertEqual(d2.mid_handle(65, 33), (32, 16))                            # int division

    def test_text_positions_of_the_original(self):
        w, h = d2.GRAPHICS_WIDTH, d2.GRAPHICS_HEIGHT
        # game.bb:895, 897: PAUSED, shadow and text
        self.assertEqual((w // 2 - 197, h // 2 - 115), (283, 157))
        self.assertEqual((w // 2 - 194, h // 2 - 118), (286, 154))
        # game.bb:5491, 5493: YOU DIED
        self.assertEqual((w // 2 - 227, h // 2 - 115), (253, 157))
        self.assertEqual((w // 2 - 224, h // 2 - 118), (256, 154))
        # game.bb:1846: Can't pause on this floor
        self.assertEqual((w // 2 - 151, h - 150), (329, 394))

    def test_text_centring_matches_the_font_reader(self):
        _, hud = hud_font()
        text = 'Press SPACEBAR to quit'
        width = hud.string_width(text)
        self.assertEqual(width, 22 * 9)                                              # Liberation Mono at 18: 9 px
        self.assertEqual(d2.text_origin(width, hud.cell_height, 480, 272, True, False), (480 - 99, 272))
        for centre in ((False, False), (True, False), (False, True), (True, True)):
            self.assertEqual(d2.text_origin(width, hud.cell_height, 480, 272, *centre),
                             font_reader.text_origin(width, hud.cell_height, 480, 272, *centre))
        # Text(480, 412, s, True, True) of the scpdone prompt: the line is centred on the picture's old prompt line
        w2 = hud.string_width('Press  to continue')
        self.assertEqual(d2.text_origin(w2, hud.cell_height, 480, 412, True, True),
                         (480 - w2 // 2, 412 - hud.cell_height // 2))

    def test_original_quit_line_middle(self):
        """The Vita quit prompt is centred on the middle of the original line: x = -111, 22 characters of 9 px."""
        self.assertEqual(-111 + 22 * 9 // 2, -12)


class TestColour(unittest.TestCase):
    def test_pack(self):
        self.assertEqual(d2.pack_color(10, 10, 10), 0x0A0A0A)                        # Color 10,10,10 (game.bb:894)
        self.assertEqual(d2.unpack_color(d2.pack_color(150, 150, 150)), (150, 150, 150))   # PauseTimer 100..200
        self.assertEqual(d2.unpack_color(d2.pack_color(255, 0, 128)), (255, 0, 128))

    def test_no_range_check(self):
        # Color 0, 300, 0: 300 << 8 = 0x12C00, bit 16 spills into the red byte
        packed = d2.pack_color(0, 300, 0)
        self.assertEqual(packed, 0x12C00)
        self.assertEqual(d2.unpack_color(packed), (1, 0x2C, 0))
        self.assertEqual(d2.unpack_color(d2.pack_color(-1, 0, 0)), (255, 0, 0))     # (-1 << 16) low bytes


class TestFxRules(unittest.TestCase):
    def test_gamma(self):
        self.assertEqual(d2.inverse_gamma(1.0), 1.0)                                 # identity
        self.assertAlmostEqual(d2.inverse_gamma(0.8), 1.25)
        self.assertAlmostEqual(d2.inverse_gamma(1.25), 0.8)
        self.assertEqual(d2.inverse_gamma(0.0), 2.0)                                 # clamped to 0.5
        self.assertEqual(d2.inverse_gamma(9.0), 1.0 / 2.5)                           # clamped to 2.5
        for v in (0.0, 0.25, 0.5, 1.0):
            self.assertEqual(v ** d2.inverse_gamma(1.0), v)                          # pow(rgb, 1) = rgb

    def test_blur_power_presets_of_the_game(self):
        for power in (0.4, 0.7, 0.93, 0.97, 0.95, 0.93 + 250 / 5000.0, 0.7 + 250 / 1000.0):
            self.assertEqual(d2.blur_shader_power(power), power)                     # unchanged
        self.assertEqual(d2.blur_shader_power(1.0), 1.0)                             # game.bb:5487 UpdateBlur(1.00)
        self.assertEqual(d2.blur_shader_power(1234.0), 1.0)                          # OB-006: UpdateBlur(camera handle)
        self.assertEqual(d2.blur_shader_power(-0.5), 0.0)

    def test_vignette_ob003(self):
        self.assertEqual(d2.vignette_scale(0, 0), (1.0, 0.8))                        # the original: undeclared, 0
        self.assertEqual(d2.vignette_scale(), (1.0, 0.8))                            # repaired (D-184): the same at 960 x 544
        self.assertAlmostEqual(d2.VIGNETTE_WIDEN, 1.3235294, places=6)

    @unittest.skipUnless(GAME_BB.is_file(), 'reference/original not present')
    def test_game_bb_lines(self):
        """The line numbers cited in the comments are the lines of the original."""
        lines = game_bb_lines()
        self.assertIn('ScaleSprite(Vignette, Max(GraphicWidth / 1240.0, 1.0)', lines[664])
        self.assertIn('Text (GraphicsWidth () / 2)-197,(GraphicsHeight () / 2)-115,"PAUSED"', lines[895])
        self.assertIn('"YOU DIED"', lines[5491])
        self.assertIn('(GraphicsHeight())-150,"Can\'t pause on this floor"', lines[1846])
        self.assertIn('UpdateBlur(1.00)', lines[5487])
        self.assertIn('"Press SPACEBAR to quit"', lines[906])
        self.assertIn('"Press SPACEBAR to quit"', lines[5502])


def game_bb_lines():
    text = GAME_BB.read_bytes().decode('cp1252').replace('\r', '')
    return {i: line for i, line in enumerate(text.split('\n'), 1)}


class TestUtf8Twin(unittest.TestCase):
    def test_valid_text_decodes_like_python(self):
        for text in ('Press  to continue', 'Нажмите , чтобы продолжить', 'ASCII only', 'é€\U0001F600'):
            self.assertEqual(loader_port.decode_utf8(text.encode()), [ord(c) for c in text])

    def test_invalid_bytes_are_single_characters(self):
        cases = [b'\xe9\x01\xff', b'\x80', b'\xc3', b'\xc0\x80', b'\xe0\x80\x80', b'\xed\xa0\x80',
                 b'\xf4\x90\x80\x80', b'\xf8\x88\x80\x80\x80', b'ab\xe2\x82', b'\xe2\x82\xac\xe2']
        for raw in cases:
            expected = [ord(c) - 0xDC00 if 0xDC80 <= ord(c) <= 0xDCFF else ord(c)
                        for c in raw.decode('utf-8', 'surrogateescape')]
            self.assertEqual(loader_port.decode_utf8(raw), expected, raw)

    def test_fuzz_against_surrogateescape(self):
        import random
        rng = random.Random(87)
        pool = [b'\x41', b'\xc3', b'\xa9', b'\xe2', b'\x82', b'\xac', b'\xf0', b'\x9f', b'\x98', b'\x80', b'\xff', b'\xed',
                b'\xa0', b'\xc2', b'\xf4', b'\x90']
        for _ in range(3000):
            raw = b''.join(rng.choice(pool) for _ in range(rng.randint(0, 12)))
            expected = [ord(c) - 0xDC00 if 0xDC80 <= ord(c) <= 0xDCFF else ord(c)
                        for c in raw.decode('utf-8', 'surrogateescape')]
            self.assertEqual(loader_port.decode_utf8(raw), expected, raw)


class TestStringTable(unittest.TestCase):
    def test_start_placeholder(self):
        data = b'a = Press {start} or {enter}\n'
        self.assertEqual(d2.parse_table(data)['a'], 'Press \ue002 or \ue000')
        self.assertEqual(d2.parse_table(data, d2.SYMBOL_CIRCLE)['a'], 'Press \ue002 or \ue001')    # Start never changes
        with self.assertRaises(d2.StringTableError):
            d2.parse_table(b'a = {Start}\n')

    def test_button_placeholders(self):
        # M6 step 6.1 (D-150): {back} is the other button of the Cross / Circle pair; the others are fixed symbols
        data = b'a = {enter} {back} {cross} {circle} {start} {triangle} {square} {select} {l} {r} {dpad} {stick}\n'
        cross_enter = d2.parse_table(data)['a']
        self.assertEqual(cross_enter, '\ue000 \ue001 \ue000 \ue001 \ue002 \ue003 \ue004 \ue005 \ue006 \ue007 \ue008 \ue009')
        circle_enter = d2.parse_table(data, d2.SYMBOL_CIRCLE)['a']
        self.assertEqual(circle_enter, '\ue001 \ue000 \ue000 \ue001 \ue002 \ue003 \ue004 \ue005 \ue006 \ue007 \ue008 \ue009')
        for bad in (b'a = {back\n', b'a = {L}\n', b'a = {dpad_up}\n', b'a = {{enter}\n', b'a = {}\n'):
            with self.assertRaises(d2.StringTableError, msg=bad):
                d2.parse_table(bad)

    def test_parse_and_enter(self):
        data = b'# comment\n\nprompt.continue = Press {enter} to continue  \r\nx=1\n'
        self.assertEqual(d2.parse_table(data), {'prompt.continue': 'Press  to continue', 'x': '1'})
        self.assertEqual(d2.parse_table(data, d2.SYMBOL_CIRCLE)['prompt.continue'], 'Press  to continue')
        self.assertEqual(d2.parse_table(b'\xef\xbb\xbfa = b\n'), {'a': 'b'})        # BOM skipped

    def test_errors_name_the_line(self):
        for data, status, line in ((b'a = 1\nbroken\n', 'MissingEquals', 2), (b' = 1\n', 'BadKey', 1),
                                   (b'Bad = 1\n', 'BadKey', 1), (b'a = 1\n\na = 2\n', 'DuplicateKey', 3),
                                   (b'a = {nope}\n', 'BadPlaceholder', 1), (b'a = \xff\n', 'NotUtf8', 1)):
            with self.assertRaises(d2.StringTableError) as ctx:
                d2.parse_table(data)
            self.assertEqual((ctx.exception.status, ctx.exception.line), (status, line), data)

    # The keys of M3 to M5 (the HUD font draws them). Later steps add keys (M6: "ui." keys of the menu font; step 6.2 added
    # save.damaged): this list is a floor, not the whole table. tests/test_strings_check.py checks the
    # rest (the same keys in both languages, placeholders, the baked characters of each font).
    HUD_KEYS = {'prompt.continue', 'prompt.quit', 'prompt.resume', 'prompt.restart', 'loading.creating',
                'prompt.sensitivity', 'pause.sensitivity', 'save.damaged'}

    def test_shipped_files(self):
        tables = {}
        for lang in ('en', 'ru'):
            tables[lang] = d2.parse_table((STRINGS / f'{lang}.txt').read_bytes())
        self.assertEqual(set(tables['en']), set(tables['ru']))                        # the same keys in both languages
        self.assertLessEqual(self.HUD_KEYS, set(tables['en']))
        no_symbol = ('loading.creating', 'prompt.sensitivity', 'pause.sensitivity', 'save.damaged')  # labels without a button symbol
        for lang, table in tables.items():
            for key, text in table.items():
                if key not in self.HUD_KEYS:
                    continue
                if key in no_symbol:
                    self.assertEqual([c for c in text if 0xE000 <= ord(c) <= 0xE002], [], lang)
                    continue
                symbol = d2.SYMBOL_START if key in ('prompt.resume', 'prompt.restart') else d2.SYMBOL_CROSS
                self.assertEqual(text.count(symbol), 1, (lang, key))                 # exactly one {enter} or {start}
                self.assertEqual(text.count(d2.SYMBOL_CIRCLE), 0, (lang, key))
        _, hud = hud_font()
        for lang, table in tables.items():
            for key, text in table.items():
                if key not in self.HUD_KEYS:
                    continue
                for ch in text:
                    self.assertIn(ord(ch), hud.glyphs, (lang, key, ch))               # every character is in the atlas

    def test_widths_of_the_prompts(self):
        _, hud = hud_font()
        en = d2.parse_table((STRINGS / 'en.txt').read_bytes())
        ru = d2.parse_table((STRINGS / 'ru.txt').read_bytes())
        self.assertEqual(hud.string_width(en['prompt.continue']), 6 * 9 + 12 + 12 * 9)
        self.assertEqual(hud.string_width(en['prompt.resume']), 6 * 9 + 16 + 12 * 9)       # 178
        self.assertEqual(hud.string_width(en['prompt.restart']), 6 * 9 + 16 + 11 * 9)      # 169
        # they fit where the original lines were (x -111...), centred on the quit line's middle -12: the Russian
        # ones are the widest and stay well inside the 960 px screen and clear of the left half of the PAUSED title
        for key in ('prompt.resume', 'prompt.restart'):
            for table in (en, ru):
                self.assertLess(abs(-12) + hud.string_width(table[key]) // 2, 960 // 2 - 100, key)
        self.assertLess(hud.string_width(ru['prompt.continue']), 960)
        self.assertLess(hud.string_width(ru['prompt.quit']), 640)


if __name__ == '__main__':
    unittest.main()
