#!/usr/bin/env python3
"""Regenerate the placeholder LiveArea/bubble artwork in sce_sys/.

Placeholders only: dark stairwell motif plus text, drawn with a system font (DejaVu). Replace
with real artwork before release. Requires Pillow (pip install pillow); builds do not.

Output is opaque, 8-bit palettised PNG (the format LiveArea expects for bg/startup images).
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]


def font(size, bold=True):
    names = ('DejaVuSansCondensed-Bold.ttf', 'DejaVuSans-Bold.ttf') if bold else ('DejaVuSansCondensed.ttf', 'DejaVuSans.ttf')
    for name in names:
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            continue
    return ImageFont.load_default(size=size)


def stairwell(size):
    """Stair steps descending into darkness, lit by one dim lamp at the top."""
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
    gd = ImageDraw.Draw(glow)
    r = min(w, h) * 0.45
    gd.ellipse((w * 0.12 - r, h * 0.05 - r, w * 0.12 + r, h * 0.05 + r), fill=90)
    glow = glow.filter(ImageFilter.GaussianBlur(r / 2.5))
    im = Image.composite(Image.new('RGB', size, (120, 104, 78)), im, glow)
    fade = Image.linear_gradient('L').resize(size)  # darker towards the bottom
    return Image.composite(Image.new('RGB', size, (0, 0, 0)), im, fade.point(lambda v: int(v * 0.85)))


def text_block(im, title, subtitle=None, note=None):
    w, h = im.size
    d = ImageDraw.Draw(im)
    tx = int(w * 0.94)
    ty = int(h * (0.52 if subtitle else 0.5))
    d.text((tx, ty), title, font=font(int(h * 0.16)), fill=(236, 236, 230), anchor='rs')
    if subtitle:
        d.text((tx, ty + int(h * 0.07)), subtitle, font=font(int(h * 0.055)), fill=(170, 160, 140), anchor='rs')
    if note:
        d.text((tx, int(h * 0.93)), note, font=font(max(10, int(h * 0.032)), bold=False), fill=(110, 110, 104), anchor='rs')


def save(im, rel):
    im.quantize(colors=128, method=Image.Quantize.MEDIANCUT).save(ROOT / rel, optimize=True)
    print(f'wrote {rel} {im.size[0]}x{im.size[1]}')


def icon():
    im = stairwell((128, 128))
    d = ImageDraw.Draw(im)
    d.text((64, 70), '087-B', font=font(34), fill=(236, 236, 230), anchor='mm')
    d.text((64, 100), 'SCP', font=font(16), fill=(170, 160, 140), anchor='mm')
    return im


if __name__ == '__main__':
    save(icon(), 'sce_sys/icon0.png')
    for rel, size, note in (
        ('sce_sys/pic0.png', (960, 544), 'PS VITA PORT  -  DEVELOPMENT BUILD'),
        ('sce_sys/livearea/contents/bg.png', (840, 500), 'PS VITA PORT  -  DEVELOPMENT BUILD'),
        ('sce_sys/livearea/contents/startup.png', (280, 158), None),
    ):
        im = stairwell(size)
        text_block(im, 'SCP-087-B', 'EXTENDED EDITION', note)
        save(im, rel)
