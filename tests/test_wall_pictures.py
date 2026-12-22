"""The walls' relief on the port's screenshots and icon (D-158, D-188; tools/render_wall_relief.py).

The flat renders are kept beside the pictures made from them. The pictures are about as bright as the flat ones, what stands
in front of a wall is not touched (but for the sign's digits, redrawn in the port's sign font), the shipped LiveArea files and the icon are what the tools make of the pictures, and
the script still makes the committed floor-13 shot (the menu's picture: tests/test_menu_background.py).
"""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

import font_reader  # noqa: E402
import signs_port  # noqa: E402
import make_icon  # noqa: E402
import make_screenshots  # noqa: E402
import render_wall_relief as relief  # noqa: E402
from assets import fonts  # noqa: E402
from PIL import Image, ImageChops, ImageStat  # noqa: E402

SHOTS = [name for name in relief.PICTURES if name != 'menu']
# boxes well inside a monster (left, top, right, bottom): no wall there
IN_FRONT = {'shot_0_scp173': (560, 380, 640, 500), 'shot_2_descent': (425, 175, 460, 240),
            'shot_4_wanderer': (345, 330, 385, 440)}
SIGN_FACE = (460, 130, 700, 365)        # inside the floor sign of shot_3_floor13
SIGN_DIGITS = (515, 190, 650, 290)


def picture(path):
    return Image.open(path).convert('RGB')


def mean(image):
    return ImageStat.Stat(image.convert('L')).mean[0]


class TestPictures(unittest.TestCase):
    def test_every_picture_has_its_flat_render_and_the_relief(self):
        for name in SHOTS:
            p = relief.PICTURES[name]
            flat, made = picture(p.flat), picture(p.out)
            self.assertEqual((flat.size, made.size), ((960, 544), (960, 544)), name)
            self.assertIsNotNone(ImageChops.difference(flat, made).getbbox(), name)
            self.assertAlmostEqual(mean(made) / mean(flat), 1.0, delta=0.02, msg=name)

    def test_nothing_in_front_of_a_wall_changes(self):
        for name, box in IN_FRONT.items():
            p = relief.PICTURES[name]
            self.assertIsNone(ImageChops.difference(picture(p.flat).crop(box), picture(p.out).crop(box)).getbbox(), name)

    def test_shipped_files_are_the_tools_output(self):
        # Fails after a change of a picture: run tools/make_screenshots.py and tools/make_icon.py again.
        for n in range(len(make_screenshots.CROPS)):
            (source,) = sorted(make_screenshots.SOURCES.glob(f'shot_{n}_*.png'))
            shipped = picture(make_screenshots.TARGET / f'screenshot_{n}.png')
            self.assertIsNone(ImageChops.difference(shipped, make_screenshots.build(source, n).convert('RGB')).getbbox(), n)
        self.assertIsNone(ImageChops.difference(picture(make_icon.TARGET), make_icon.build().convert('RGB')).getbbox())

    def test_the_script_makes_the_floor_13_shot(self):
        # Fails after a change of brickwall.jpg's values or of the light: run tools/render_wall_relief.py again.
        committed = picture(relief.PICTURES['shot_3_floor13'].out)
        difference = ImageChops.difference(committed, relief.render('shot_3_floor13'))
        # Pillow's FreeType draws the edges of the "13" a little differently from version to version (10.2.0 on the CI against 13.0.0:
        # 7 pixels, up to 11 steps): only there a few pixels may differ, everywhere else one step of rounding.
        digits = difference.crop(SIGN_DIGITS)
        difference.paste((0, 0, 0), SIGN_DIGITS)
        self.assertLessEqual(max(high for _, high in difference.getextrema()), 1)
        self.assertLessEqual(max(high for _, high in digits.getextrema()), 16)
        self.assertLessEqual(sum(max(pixel) > 1 for pixel in zip(*(band.tobytes() for band in digits.split()))), 30)


class TestSignDigits(unittest.TestCase):
    def test_the_digits_are_where_and_as_large_as_in_the_game(self):
        # the font entry as the pipeline bakes it, laid out by the sign twin of tests/test_signs.py
        entry = fonts.convert(relief.SIGN_FONT.read_bytes(), 128, 'gfx/pretext.ttf', '13 ')
        font = font_reader.read_entry(entry['data'], (entry['width'], entry['height']))
        rects = [(g['x'], g['y'], g['x'] + g['w'], g['y'] + g['h']) for g in signs_port.layout_sign_text(font, '13')]
        union = (min(r[0] for r in rects), min(r[1] for r in rects), max(r[2] for r in rects), max(r[3] for r in rects))
        self.assertEqual(relief.game_digits(relief.SIGN_FONT).getbbox(), union)

    def test_only_the_digits_change_on_the_sign(self):
        p = relief.PICTURES['shot_3_floor13']
        self.assertEqual(p.sign_font, ROOT / 'tools/font_sources/floor_173/Floor173.ttf')
        self.assertTrue(p.sign_font.is_file())
        left, top, right, bottom = ImageChops.difference(picture(p.flat).crop(SIGN_FACE),
                                                         picture(p.out).crop(SIGN_FACE)).getbbox()
        x, y = SIGN_FACE[:2]
        self.assertTrue(SIGN_DIGITS[0] < left + x and right + x < SIGN_DIGITS[2], (left + x, right + x))
        self.assertTrue(SIGN_DIGITS[1] < top + y and bottom + y < SIGN_DIGITS[3], (top + y, bottom + y))
        # where neither picture has ink, the repainted sign is the old one (under 1.5 grey steps on average)
        old, new = (picture(path).crop(SIGN_DIGITS).convert('L').tobytes() for path in (p.flat, p.out))
        bare = [abs(a - b) for a, b in zip(old, new) if a > 45 and b > 45]
        self.assertGreater(len(bare), 8000)
        self.assertLess(sum(bare) / len(bare), 1.5)


if __name__ == '__main__':
    unittest.main()
