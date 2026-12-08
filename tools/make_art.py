#!/usr/bin/env python3
"""Regenerate the placeholder LiveArea/bubble artwork in sce_sys/.

Placeholders only (dark stairwell motif, DejaVu fonts); replace with real artwork before release.
Requires Pillow (pip install pillow); builds do not.

Layout matches the "a5" LiveArea style used by template.xml (screen coordinates; background
840x500 placed at 60,44): gate 280x158 at 580,149 (top right); frame7 screenshots 360x210 at
540,330 (directly under the gate); frames 1-6 are 480x68 rows at x=60, y=132/200/268/336/404/472.
The logo spans frames 1-2 as two 480x68 images, split between the title and the subtitle so no
glyph crosses the seam; frame3 stays empty as a spacer; frames 4-6 carry text.
The background is flat black on the left (text column) with a stairwell behind the gate and
screenshots on the right, so text and the opaque logo images blend in without a visible box.
Screenshots are 280x158 placeholders (the Start gate's size, centred under it so both line up)
until real captures exist. LiveArea text uses margin-left="24"; the logo is indented by the
same LEFT_MARGIN so logo and text share one left edge.

Output is opaque 8-bit palette PNG, the format LiveArea expects.

sce_sys/pic0.png (the system's boot image) is NOT made here since M6 step 6.6 (D-154): it is the original's scplogo.png
and comes from tools/make_boot_image.py.
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
INK = (8, 8, 8)              # flat background of the text column and logos
LEFT_MARGIN = 24             # must match margin-left of the texts in template.xml
TITLE = (236, 236, 230)
ACCENT = (200, 180, 138)
NOTE = (130, 126, 118)


def font(size, bold=True):
    names = ('DejaVuSansCondensed-Bold.ttf', 'DejaVuSans-Bold.ttf') if bold else ('DejaVuSansCondensed.ttf', 'DejaVuSans.ttf')
    for name in names:
        try:
            return ImageFont.truetype(name, size)  # DejaVu covers Latin and Cyrillic
        except OSError:
            continue
    raise SystemExit('DejaVu fonts not found (Ubuntu: sudo apt install fonts-dejavu-core)')


def stairwell(size, lamp=(0.12, 0.05)):
    """Stair steps descending into darkness, lit by one dim lamp."""
    w, h = size
    im = Image.new('RGB', size, (6, 6, 6))
    d = ImageDraw.Draw(im)
    steps = 9
    step_w, step_h = w / (steps + 2), h / (steps + 3)
    for i in range(steps):
        shade = max(8, 74 - i * 8)
        x0 = w * 0.08 + i * step_w
        y0 = h * 0.12 + i * step_h
        d.rectangle((x0, y0, x0 + step_w * 1.05, h), fill=(shade, shade, shade - 2))
        d.line((x0, y0, x0 + step_w * 1.05, y0), fill=(shade + 18, shade + 18, shade + 14), width=max(1, h // 180))
    glow = Image.new('L', size, 0)
    r = min(w, h) * 0.45
    cx, cy = w * lamp[0], h * lamp[1]
    ImageDraw.Draw(glow).ellipse((cx - r, cy - r, cx + r, cy + r), fill=90)
    glow = glow.filter(ImageFilter.GaussianBlur(r / 2.5))
    im = Image.composite(Image.new('RGB', size, (120, 104, 78)), im, glow)
    fade = Image.linear_gradient('L').resize(size)  # darker towards the bottom
    return Image.composite(Image.new('RGB', size, (0, 0, 0)), im, fade.point(lambda v: int(v * 0.85)))


def save(im, rel):
    if im.mode == 'RGBA':
        # Transparent art (the logo rows): 8-bit palette whose tRNS chunk carries one alpha per entry, so the
        # anti-aliased letters keep soft edges and everything around them is fully transparent (D-158).
        pal = im.quantize(colors=128, method=Image.Quantize.FASTOCTREE)
    else:
        pal = im.convert('RGB').quantize(colors=128, method=Image.Quantize.MEDIANCUT)
    pal.save(ROOT / rel, optimize=True)
    print(f'wrote {rel} {im.size[0]}x{im.size[1]}')


def title_block(im, x, y, title_px, subtitle, anchor_x='l'):
    d = ImageDraw.Draw(im)
    d.text((x, y), 'SCP-087-B', font=font(title_px), fill=TITLE, anchor=anchor_x + 's')
    d.text((x, y + int(title_px * 0.42)), subtitle, font=font(int(title_px * 0.32)), fill=ACCENT, anchor=anchor_x + 's')


def livearea_background():
    """840x500. Flat left column; stairwell on the right behind the gate and screenshots."""
    w, h = 840, 500
    im = Image.new('RGB', (w, h), INK)
    art_w, fade_w = 380, 110
    art = stairwell((art_w, h), lamp=(0.55, 0.04))
    mask = Image.new('L', (art_w, h), 255)
    md = ImageDraw.Draw(mask)
    for x in range(fade_w):  # opacity ramps 0 -> 1 so the art melts into the column
        md.line((x, 0, x, h), fill=int(255 * x / fade_w))
    im.paste(art, (w - art_w, 0), mask)
    return im


def fit(text, max_w, start, bold=True):
    """Largest font size (from start down) at which text fits max_w pixels."""
    d = ImageDraw.Draw(Image.new('RGB', (1, 1)))
    size = start
    while size > 8 and d.textlength(text, font=font(size, bold)) > max_w:
        size -= 1
    return font(size, bold)


def logo_parts(subtitle):
    """Two 480x68 images for LiveArea frames 1 and 2: title on top, subtitle below.

    Split between the lines on purpose: if the console leaves a gap between frames, no letter
    is cut. Both parts are transparent outside the letters (D-158: an opaque frame image showed as a black box
    when the LiveArea page bounces and scales the frames) and are indented by LEFT_MARGIN, aligned with the
    text rows below."""
    w, h = 480, 68
    usable = w - LEFT_MARGIN - 8
    top = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(top).text((LEFT_MARGIN - 3, 64), 'SCP-087-B', font=fit('SCP-087-B', usable, 78), fill=TITLE, anchor='ls')
    bottom = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(bottom).text((LEFT_MARGIN, 34), subtitle, font=fit(subtitle, usable, 28), fill=ACCENT, anchor='ls')
    return top, bottom


def screenshot_placeholder(n):
    """280x158, the Start gate's size: centred in frame7 it lines up with the gate above."""
    im = Image.new('RGB', (280, 158), (24, 24, 24))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 279, 157), outline=NOTE, width=2)
    d.text((140, 79), f'<screenshot_{n}>', font=font(20, bold=False), fill=TITLE, anchor='mm')
    return im


def icon():
    im = stairwell((128, 128))
    d = ImageDraw.Draw(im)
    d.text((64, 70), '087-B', font=font(34), fill=TITLE, anchor='mm')
    d.text((64, 100), 'SCP', font=font(16), fill=ACCENT, anchor='mm')
    return im


def startup():
    im = stairwell((280, 158))
    title_block(im, 266, 92, 44, 'EXTENDED EDITION', anchor_x='r')
    return im


ALL = ('pic0', 'bg', 'startup', 'logos', 'screenshots')


if __name__ == '__main__':
    # python3 tools/make_art.py [part ...]: regenerate only the named parts (default: logos, the only part still made
    # here; the others are kept for reference). pic0.png is made by make_boot_image.py, icon0.png by make_icon.py, the
    # screenshots come from the game (tools/art_sources/screenshots/, D-158); bg.png and startup.png are kept as shipped.
    import sys
    parts = sys.argv[1:] or ['logos']
    unknown = sorted(set(parts) - set(ALL))
    if unknown:
        raise SystemExit(f'unknown part(s) {unknown}; choose from {ALL}')
    if 'pic0' in parts:
        save(pic0(), 'sce_sys/pic0.png')
    if 'bg' in parts:
        save(livearea_background(), 'sce_sys/livearea/contents/bg.png')
    if 'startup' in parts:
        save(startup(), 'sce_sys/livearea/contents/startup.png')
    if 'logos' in parts:
        for lang, subtitle in (('en', 'EXTENDED EDITION'), ('ru', 'РАСШИРЕННОЕ ИЗДАНИЕ')):
            top, bottom = logo_parts(subtitle)
            save(top, f'sce_sys/livearea/contents/logo_{lang}_1.png')
            save(bottom, f'sce_sys/livearea/contents/logo_{lang}_2.png')
    if 'screenshots' in parts:
        for n in range(3):
            save(screenshot_placeholder(n), f'sce_sys/livearea/contents/screenshot_{n}.png')
