#!/usr/bin/env python3
"""Make the home-screen bubble icon sce_sys/icon0.png (M7 step 7.5, D-158).

  * background: tools/art_sources/screenshots/icon_hallway.png, a 960x544 render of this game's brick hallway (the owner's WebGL
    port of the game, the game's own original assets; how it was rendered: tools/art_sources/screenshots/README.md), centre-cropped
    to a square, area-averaged to 128x128 (Pillow's BOX filter, as the asset converter shrinks) and darkened so the emblem reads;
  * on top: the owner's SCP Foundation emblem (tools/art_sources/scp_foundation_emblem.svg, CC BY-SA 3.0) drawn WHITE by the same
    Pillow SVG renderer the boot's credits card uses (tools/assets/port_images.render_svg); its white coverage is the alpha;
  * saved as an 8-bit palette PNG (256 colours, median cut), like the previous icon0.png and every other picture in sce_sys/.

Usage (from the repository root; Pillow needed, builds do not):  python3 tools/make_icon.py [--check]
--check only verifies that sce_sys/icon0.png is a 128x128 palette PNG under 64 KiB and exits 1 if not.
"""
import sys
from pathlib import Path

from PIL import Image, ImageEnhance

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from assets.port_images import render_svg  # noqa: E402  (the one SVG renderer of the repository)

BACKGROUND = ROOT / 'tools/art_sources/screenshots/icon_hallway.png'
EMBLEM = ROOT / 'tools/art_sources/scp_foundation_emblem.svg'
TARGET = ROOT / 'sce_sys/icon0.png'
SIZE = 128
EMBLEM_SIZE = 78         # emblem width in pixels: fits inside the round home-screen bubble with a margin (owner, 2026-12-08)
DARKEN = 0.8             # brightness factor of the hallway under the emblem (the render is already dark)
MAX_BYTES = 64 * 1024    # conservative; the previous icon was a few KB


def build():
    bg = Image.open(BACKGROUND).convert('RGB')
    side = min(bg.size)
    left, top = (bg.width - side) // 2, (bg.height - side) // 2
    bg = bg.crop((left, top, left + side, top + side)).resize((SIZE, SIZE), Image.Resampling.BOX)
    bg = ImageEnhance.Brightness(bg).enhance(DARKEN)
    rgba, w, h = render_svg(EMBLEM, (EMBLEM_SIZE, EMBLEM_SIZE))
    mask = Image.frombytes('RGBA', (w, h), rgba).getchannel('R')   # white coverage of the emblem = its alpha
    white = Image.new('RGB', (w, h), (255, 255, 255))
    offset = ((SIZE - w) // 2, (SIZE - h) // 2)
    bg.paste(white, offset, mask)
    return bg.quantize(colors=256, method=Image.Quantize.MEDIANCUT)


def check():
    im = Image.open(TARGET)
    size = TARGET.stat().st_size
    ok = im.format == 'PNG' and im.size == (SIZE, SIZE) and im.mode == 'P' and size <= MAX_BYTES
    print(f'{TARGET.relative_to(ROOT)}: {im.format} {im.size[0]}x{im.size[1]} mode {im.mode}, {size} bytes: {"ok" if ok else "BAD"}')
    return ok


if __name__ == '__main__':
    if '--check' in sys.argv[1:]:
        sys.exit(0 if check() else 1)
    build().save(TARGET, optimize=True)
    print(f'wrote {TARGET.relative_to(ROOT)}')
    check()
