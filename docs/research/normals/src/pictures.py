#!/usr/bin/env python3
"""The side-by-side pictures of img/ from the renders of shots.js:  python3 pictures.py WORK

Every panel is the 960 x 544 render, pixel for pixel. The PNGs are stored with a 256-colour palette to keep them small
(the largest and mean error against the full-colour render are printed).
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageStat

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / 'img'
NAMES = {'head1': 'head-on, 1 unit', 'head04': 'head-on, 0.4 units', 'graze': 'along the wall', 'corner': 'corner',
         'stairs': 'stair flight, looking down', 'area2': 'second area wall', 'far': 'far view, 2.2 units'}
MODES = {'off': 'no relief', 'was': 'WAS (today)', 'subtle': 'NOW: subtle', 'medium': 'NOW: medium (recommended)',
         'strong': 'NOW: strong'}


def panel(shots, view, mode, gain=1):
    image = Image.open(shots / f'{view}_{mode}.png').convert('RGB')
    if gain != 1:
        image = image.point(lambda p: min(255, p * gain))
    draw = ImageDraw.Draw(image)
    font = ImageFont.load_default(20)
    text = f'{MODES[mode]}  |  {NAMES[view]}' + (f'  |  BRIGHTENED x{gain}, FOR STUDY ONLY' if gain != 1 else '')
    box = draw.textbbox((10, 8), text, font=font)
    draw.rectangle((box[0] - 6, box[1] - 4, box[2] + 6, box[3] + 4), fill=(0, 0, 0))
    draw.text((10, 8), text, font=font, fill=(255, 207, 92))
    return image


def save(name, rows):
    sheet = Image.new('RGB', (960 * len(rows[0]), 544 * len(rows)))
    for y, row in enumerate(rows):
        for x, image in enumerate(row):
            sheet.paste(image, (960 * x, 544 * y))
    small = sheet.quantize(256, method=Image.Quantize.MAXCOVERAGE, dither=Image.Dither.NONE)
    small.save(OUT / f'{name}.png', optimize=True)
    diff = ImageChops.difference(sheet, small.convert('RGB'))
    print(f'{name}.png {(OUT / (name + ".png")).stat().st_size // 1024} KiB, palette error max '
          f'{max(e[1] for e in diff.getextrema())}, mean {sum(ImageStat.Stat(diff).mean) / 3:.2f}')


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    shots = Path(sys.argv[1]) / 'shots'
    OUT.mkdir(exist_ok=True)
    for view in NAMES:
        save(f'{view}_was_now', [[panel(shots, view, 'was'), panel(shots, view, 'medium')]])
    save('head1_was_now_brightened', [[panel(shots, 'head1', 'was', 3), panel(shots, 'head1', 'medium', 3)]])
    for view in ('head1', 'area2'):
        save(f'{view}_candidates', [[panel(shots, view, 'was'), panel(shots, view, 'subtle')],
                                    [panel(shots, view, 'medium'), panel(shots, view, 'strong')]])


if __name__ == '__main__':
    main()
