"""D-193: the signs use the port's own font; nothing of the original's font file is in a pack."""
import hashlib
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import make_sign_font  # noqa: E402
from assets import cache, cli, fonts, pack, plan, ttf  # noqa: E402

KEY = 'gfx/pretext.ttf'
ORIGINAL = ROOT / 'reference/original/scp087b-ee-v4.1/GFX/Pretext.TTF'
NEW = ROOT / 'tools/font_sources/floor_173/Floor173.ttf'

GLYPHS_SHA256 = '8c6855c88e6c11b1279157074b0188ee22cb96aaa14a80120faa654fbe7aea76'


def bitmaps(path):
    """{code: (w, h, pixels)} at LoadFont height 128, inked glyphs only."""
    data = path.read_bytes()
    glyphs = fonts.rasterise(data, ttf.gdi_font(ttf.TTF(data), 128), range(32, 127), True)
    return {g.code: (g.w, g.h, g.pixels) for g in glyphs if g.w}


class TestFontFile(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = NEW.read_bytes()
        cls.font = ttf.TTF(cls.data)

    def test_the_script_writes_the_committed_file(self):
        self.assertEqual(make_sign_font.build_font(), self.data)

    def test_the_glyphs_are_the_ones_the_owner_accepted(self):
        # round 2, 2026-12-22: outlines and widths; a change needs a new look by the owner
        shapes = b''.join(self.font.table(t) for t in ('glyf', 'loca', 'hmtx'))
        self.assertEqual(hashlib.sha256(shapes).hexdigest(), GLYPHS_SHA256)

    def test_tables_and_checksums(self):
        for tag, (off, ln) in self.font.tables.items():
            at = next(12 + 16 * i for i in range(len(self.font.tables)) if self.data[12 + 16 * i:16 + 16 * i] == tag.encode())
            body = bytearray(self.data[off:off + ln])
            if tag == 'head':
                body[8:12] = bytes(4)
            self.assertEqual(struct.unpack_from('>I', self.data, at + 4)[0], make_sign_font.checksum(bytes(body)), tag)
        self.assertEqual(make_sign_font.checksum(self.data), 0xB1B0AFBA)

    def test_names(self):
        names = self.font.table('name').decode('latin-1').replace('\0', '')
        for text in ('Floor 173', 'Floor173-Regular', 'Copyright 2026 Davilkus Games', 'SIL Open Font License, Version 1.1'):
            self.assertIn(text, names)
        for text in ('Stairwell', 'Pretext', 'enStep', 'SELLARS'):
            self.assertNotIn(text.lower(), names.lower())
        self.assertIn('SIL OPEN FONT LICENSE Version 1.1', (NEW.parent / 'OFL.txt').read_text(encoding='utf-8'))

    def test_every_character_has_ink_inside_the_cell(self):
        for code in range(33, 127):
            x0, y0, x1, y1 = self.font.glyph_bounds(self.font.glyph_index(code))
            self.assertTrue(x0 < x1 and -self.font.win_descent <= y0 < y1 <= self.font.win_ascent, chr(code))

    def test_no_two_characters_look_the_same(self):
        self.assertEqual(len(set(bitmaps(NEW).values())), 94)


@unittest.skipUnless(ORIGINAL.is_file(), 'reference/original not present')
class TestNothingOfTheOriginalShips(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.items, cls.report = plan.build_plan()

    def test_the_new_font_ships_under_the_old_name(self):
        item, = [i for i in self.items if i.path == KEY]
        self.assertEqual((item.pack, Path(item.source), item.overlay), ('game', NEW, False))

    def test_no_item_reads_the_original_file(self):
        digest = cache.file_sha256(ORIGINAL)
        self.assertEqual([i.path for i in self.items if cache.file_sha256(i.source) == digest], [])
        for folder in ('assets', 'sce_sys', 'tools'):
            self.assertEqual([str(p) for p in (ROOT / folder).rglob('*') if p.is_file() and cache.file_sha256(p) == digest], [])

    def test_no_glyph_of_the_original_is_in_the_packed_entry(self):
        item, = [i for i in self.items if i.path == KEY]
        entry, = fonts.convert_file(cli._font_job(item, self.report))
        with tempfile.TemporaryDirectory() as tmp:
            packed = Path(tmp) / 'game.pak'
            pack.write_pack(packed, 'game', [(entry['path'], pack.TYPE_FONT, entry['data'], len(entry['data']), entry['width'], entry['height'])])
            _, entries = pack.read_pack(packed)
        self.assertEqual(entries[0]['name'] if 'name' in entries[0] else entries[0]['path'], KEY + '.f128')
        data = entries[0]['data']
        count, atlas_at = struct.unpack_from('<H', data, 8)[0], struct.unpack_from('<I', data, 36)[0]
        packed_glyphs = {}
        for i in range(count):
            code, x, y, w, h = struct.unpack_from('<5H', data, 48 + 16 * i)
            if w:
                packed_glyphs[code] = (w, h, b''.join(data[atlas_at + (y + r) * 1024 + x:atlas_at + (y + r) * 1024 + x + w] for r in range(h)))
        new, old = bitmaps(NEW), bitmaps(ORIGINAL)
        self.assertEqual(packed_glyphs, {c: g for c, g in new.items() if c <= 122})
        self.assertEqual(set(packed_glyphs.values()) & set(old.values()), set())

    def test_the_font_is_in_the_cache_key(self):
        inputs = {Path(p) for _, p in cache.input_files(plan.GAME_DIR, plan.OVERLAY_DIR)}
        self.assertIn(NEW, inputs)


if __name__ == '__main__':
    unittest.main()
