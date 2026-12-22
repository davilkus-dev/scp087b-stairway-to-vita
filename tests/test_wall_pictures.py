"""The walls' relief on the port's screenshots and icon (D-158, D-188; tools/render_wall_relief.py).

The flat renders are kept beside the pictures made from them. The pictures are about as bright as the flat ones, what stands
in front of a wall is not touched, the shipped LiveArea files and the icon are what the tools make of the pictures, and
the script still makes the committed floor-13 shot (the menu's picture: tests/test_menu_background.py).
"""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

import make_icon  # noqa: E402
import make_screenshots  # noqa: E402
import render_wall_relief as relief  # noqa: E402
from PIL import Image, ImageChops, ImageStat  # noqa: E402

SHOTS = [name for name in relief.PICTURES if name != 'menu']
# boxes well inside a monster or the sign (left, top, right, bottom): no wall there
IN_FRONT = {'shot_0_scp173': (560, 380, 640, 500), 'shot_2_descent': (425, 175, 460, 240),
            'shot_3_floor13': (460, 130, 700, 365), 'shot_4_wanderer': (345, 330, 385, 440)}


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
        self.assertLessEqual(max(high for _, high in difference.getextrema()), 1)


class TestSignDigits(unittest.TestCase):
    def test_only_the_digits_are_redrawn(self):
        committed = picture(relief.PICTURES[relief.SIGN_SHOT].out)
        made = relief.replace_sign_digits(relief.REPLACED_FONT)     # the same font: the digits are drawn again
        left, top, right, bottom = ImageChops.difference(committed, made).getbbox()
        self.assertTrue(500 < left < right < 660 and 180 < top < bottom < 300, (left, top, right, bottom))
        self.assertAlmostEqual(mean(made.crop((520, 190, 640, 280))) / mean(committed.crop((520, 190, 640, 280))), 1.0,
                               delta=0.03)


if __name__ == '__main__':
    unittest.main()
