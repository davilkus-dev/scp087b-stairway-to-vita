#!/usr/bin/env python3
"""Make the LiveArea screenshots sce_sys/livearea/contents/screenshot_0..4.png (M7 step 7.5, D-158).

Sources: tools/art_sources/screenshots/shot_<n>_*.png, 960x544 renders of this game (the owner's WebGL port of the game, the game's
own original assets; how they were rendered: tools/art_sources/screenshots/README.md). Each is cropped to a 280:158 window
around its subject (CROPS; the whole 960x544 frame made the monsters too small to see at 280x158), area-averaged (Pillow's BOX
filter, as the asset converter shrinks) to 280x158, the Start gate's size that frame7 of template.xml shows (D-112), and saved as an
8-bit palette PNG (256 colours, median cut) like every other LiveArea picture.

Usage (from the repository root; Pillow needed, builds do not):  python3 tools/make_screenshots.py
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ROOT / 'tools/art_sources/screenshots'
TARGET = ROOT / 'sce_sys/livearea/contents'
SIZE = (280, 158)
CROPS = {0: (0, 1, 960), 1: (160, 40, 640), 2: (160, 20, 640), 3: (260, 70, 640), 4: (60, 120, 640)}   # left, top, width (280:158)


def build(path, n):
    im = Image.open(path).convert('RGB')
    x, y, w = CROPS[n]
    im = im.crop((x, y, x + w, y + round(w * SIZE[1] / SIZE[0]))).resize(SIZE, Image.Resampling.BOX)
    return im.quantize(colors=256, method=Image.Quantize.MEDIANCUT)


if __name__ == '__main__':
    for n in range(len(CROPS)):
        (source,) = sorted(SOURCES.glob(f'shot_{n}_*.png'))
        rel = f'sce_sys/livearea/contents/screenshot_{n}.png'
        build(source, n).save(ROOT / rel, optimize=True)
        print(f'wrote {rel} from {source.relative_to(ROOT)} ({(ROOT / rel).stat().st_size} bytes)')
