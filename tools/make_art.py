#!/usr/bin/env python3
"""Regenerate the placeholder LiveArea/bubble artwork in sce_sys/.

Placeholders only (dark stairwell motif, DejaVu fonts); replace with real artwork before release.
Requires Pillow (pip install pillow); builds do not.

Layout matches the "psmobile" LiveArea style used by template.xml (screen coordinates,
background placed at 60,44): frame1 logo 446x154 at 94,130; frame2 credits 446x109 at 94,294;
frame3 link 196x58 at 94,425; frame4 one line 772x30 at 94,510; gate 280x158 at 580,199.
frame1 also cycles through screenshot_0..2.png (272x154, placeholders until real captures exist).
The background keeps the left text column flat black so text and logos read cleanly and the
opaque logo images blend in without a visible box.

Output is opaque 8-bit palette PNG, the format LiveArea expects.
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
INK = (8, 8, 8)              # flat background of the text column and logos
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
    im.convert('RGB').quantize(colors=128, method=Image.Quantize.MEDIANCUT).save(ROOT / rel, optimize=True)
    print(f'wrote {rel} {im.size[0]}x{im.size[1]}')


def title_block(im, x, y, title_px, subtitle, anchor_x='l'):
    d = ImageDraw.Draw(im)
    d.text((x, y), 'SCP-087-B', font=font(title_px), fill=TITLE, anchor=anchor_x + 's')
    d.text((x, y + int(title_px * 0.42)), subtitle, font=font(int(title_px * 0.32)), fill=ACCENT, anchor=anchor_x + 's')


def livearea_background():
    """840x500. Left column flat; stairwell on the right, behind the gate."""
    w, h = 840, 500
    im = Image.new('RGB', (w, h), INK)
    art_w, fade_w = 380, 110
    art = stairwell((art_w, h), lamp=(0.35, 0.06))
    # Opacity ramps from 0 to 1 over the first fade_w pixels so the art melts into the column.
    mask = Image.new('L', (art_w, h), 255)
    md = ImageDraw.Draw(mask)
    for x in range(fade_w):
        md.line((x, 0, x, h), fill=int(255 * x / fade_w))
    im.paste(art, (w - art_w, 0), mask)
    return im


def logo(subtitle):
    """440x150 logo for LiveArea frame1, on the same flat colour as the background column."""
    im = Image.new('RGB', (440, 150), INK)
    title_block(im, 6, 88, 72, subtitle)
    return im


def screenshot_placeholder(n):
    """272x154 (16:9-ish, fits LiveArea frame1) placeholder for a real gameplay capture."""
    im = Image.new('RGB', (272, 154), (24, 24, 24))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 271, 153), outline=NOTE, width=2)
    d.text((136, 77), f'<screenshot_{n}>', font=font(20, bold=False), fill=TITLE, anchor='mm')
    return im


def icon():
    im = stairwell((128, 128))
    d = ImageDraw.Draw(im)
    d.text((64, 70), '087-B', font=font(34), fill=TITLE, anchor='mm')
    d.text((64, 100), 'SCP', font=font(16), fill=ACCENT, anchor='mm')
    return im


def pic0():
    im = stairwell((960, 544))
    title_block(im, 900, 290, 120, 'EXTENDED EDITION', anchor_x='r')
    ImageDraw.Draw(im).text((900, 505), 'PS VITA PORT BY DAVILKUS GAMES', font=font(18, bold=False), fill=NOTE, anchor='rs')
    return im


def startup():
    im = stairwell((280, 158))
    title_block(im, 266, 92, 44, 'EXTENDED EDITION', anchor_x='r')
    return im


if __name__ == '__main__':
    save(icon(), 'sce_sys/icon0.png')
    save(pic0(), 'sce_sys/pic0.png')
    save(livearea_background(), 'sce_sys/livearea/contents/bg.png')
    save(startup(), 'sce_sys/livearea/contents/startup.png')
    save(logo('EXTENDED EDITION'), 'sce_sys/livearea/contents/logo_en.png')
    save(logo('РАСШИРЕННОЕ ИЗДАНИЕ'), 'sce_sys/livearea/contents/logo_ru.png')
    for n in range(3):
        save(screenshot_placeholder(n), f'sce_sys/livearea/contents/screenshot_{n}.png')
