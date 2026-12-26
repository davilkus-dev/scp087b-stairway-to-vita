"""The save icon: the committed picture is the one tools/make_save_icon.py draws, and its soft alpha survives the asset pipeline.

The icon lies over the running game, dark or white, so the checks are about what makes it readable there: a transparent rim, a nearly
opaque dark backing, light shapes on it, and a DXT5 entry (the pack's only format with soft alpha) that keeps all three.
"""
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

from assets import dxt, plan, port_images, textures, uses  # noqa: E402
import dxt_decode  # noqa: E402
import loader_port  # noqa: E402
import make_save_icon  # noqa: E402

KEY = 'gfx/save_icon.png'
SIZE = 64


class TestSaveIcon(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from PIL import Image
        cls.spec = port_images.PORT_IMAGES[KEY]
        cls.source = Image.open(ROOT / cls.spec.source).convert('RGBA').tobytes()
        cls.entry = port_images.convert(ROOT / cls.spec.source, KEY)
        cls.head, body = textures.parse_entry(cls.entry['data'])
        cls.body_size = len(body)
        cls.stored = bytes(dxt_decode.decode_level(body, SIZE, SIZE, 'dxt5'))

    def test_the_committed_picture_is_the_scripts(self):
        self.assertEqual(ROOT / self.spec.source, make_save_icon.TARGET)
        self.assertTrue(make_save_icon.check())

    def test_entry_shape(self):
        e = self.entry
        self.assertEqual((e['width'], e['height'], e['mips'], e['path'], e['kind']), (SIZE, SIZE, 1, 'gfx/save_icon.png.img', 'image'))
        self.assertEqual((self.head['format'], self.head['flags']), (dxt.FORMAT_DXT5, textures.IMAGE_FLAG | uses.TEX_ALPHA))
        self.assertEqual(self.body_size, 4096)
        self.assertEqual(plan.pack_type(KEY), 'texture')

    def test_the_loader_accepts_it(self):                                    # the twin of src/engine/assets/texture_entry.cpp
        status, info = loader_port.parse_texture(SimpleNamespace(meta0=SIZE, meta1=SIZE), self.entry['data'])
        self.assertEqual((status, info['image2d'] if info else None), ('Ok', True))

    @unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
    def test_it_ships_in_the_menu_pack(self):                                # resident from the boot to the end, in the menu and in the run
        self.assertEqual([i.pack for i in plan.build_plan()[0] if i.path == KEY], ['menu'])

    def test_the_alpha_survives(self):
        a, b = self.source[3::4], self.stored[3::4]
        self.assertLess(max(abs(p - q) for p, q in zip(a, b)), 24)
        self.assertLess(sum(abs(p - q) for p, q in zip(a, b)) / len(a), 2.0)
        self.assertGreater(len(set(b)), 32)                                  # soft, not a cut-out

    def test_it_reads_on_black_and_on_white(self):
        alpha = lambda x, y: self.stored[(y * SIZE + x) * 4 + 3]
        for i in range(SIZE):                                                # nothing is cut off at the picture's edge
            self.assertLess(max(alpha(i, 0), alpha(i, SIZE - 1), alpha(0, i), alpha(SIZE - 1, i)), 40, i)
        solid = [self.stored[k:k + 3] for k in range(0, len(self.stored), 4) if self.stored[k + 3] > 200]
        self.assertGreater(sum(max(p) < 40 for p in solid), 600)             # the dark backing
        self.assertGreater(sum(min(p) > 120 for p in solid), 250)            # the light shapes


if __name__ == '__main__':
    unittest.main()
