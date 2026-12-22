"""The comparison pictures and the overlap table of D-193 (old sign font against the port's own).

    python3 docs/research/sign_font/make_pictures.py

Writes the pictures and overlap.md next to this file. Needs Pillow, reference/ and a clone whose
history holds commit 064f297: round 1 of our font is read from there (it was called Stairwell Type then, hence the path). The original's
font is only read here, to be compared with; nothing of it reaches the new font or a pack.
"""
import io
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests')]
from assets import fonts, ttf  # noqa: E402
import font_reader  # noqa: E402

GFX = ROOT / 'reference/original/scp087b-ee-v4.1/GFX'
OLD, NEW = GFX / 'Pretext.TTF', ROOT / 'tools/font_sources/floor_173/Floor173.ttf'
YARDSTICK = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Bold.ttf'
KEY = 'gfx/pretext.ttf'
ROUND_1 = '064f2977c6095453eef299b240eb66a51a781157'      # the commit with the first round's font
LABEL = ImageFont.truetype(str(ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'), 16)
CHARS = ''.join(map(chr, range(32, 123)))


def round_1():
    name = 'tools/font_sources/stairwell_type/StairwellType.ttf'
    return subprocess.run(['git', 'show', f'{ROUND_1}:{name}'], cwd=ROOT, capture_output=True, check=True).stdout


def baked(data):
    made = fonts.convert(data, 128, KEY, CHARS)
    return font_reader.read_entry(made['data'], (made['width'], made['height']))


def text_mask(font, text, x, y, centre, size):
    canvas, _ = font_reader.render(font, text, x, y, centre, centre, *size)
    return Image.frombytes('L', size, bytes(canvas))


def signs(old, new):
    """The sign texture with its text, one canvas texel per pixel, darkened as in the stairwell."""
    plate = Image.open(GFX / 'sign.jpg').convert('RGB').resize((512, 512))
    texts = ['1', '7', '50', '126', '173', 'r#Z8', 'G?kw', '3Qe$']
    out = Image.new('RGB', (4 * 380, 4 * 240 + 4 * 24), (12, 12, 12))
    draw = ImageDraw.Draw(out)
    for i, text in enumerate(texts):
        x, y = (i % 2) * 760, (i // 2) * 264
        for j, (font, label) in enumerate(((old, 'old'), (new, 'new'))):
            sign = plate.copy()
            sign.paste((0, 0, 16), (0, 0), text_mask(font, text, 256, 256, True, (512, 512)))
            sign = sign.point(lambda v: int(v * 0.42)).crop((70, 140, 442, 372))
            out.paste(sign, (x + j * 376, y + 24))
            draw.text((x + j * 376 + 4, y + 3), label, font=LABEL, fill=(150, 150, 150))
    out.save(HERE / 'signs.png')


def distance(old, new):
    """Whole signs at reading distance and from farther off, dark (box-filtered like the atlas' mip levels)."""
    plate = Image.open(GFX / 'sign.jpg').convert('RGB').resize((512, 512))
    out = Image.new('RGB', (6 * 200, 2 * 200 + 2 * 100), (0, 0, 0))
    for i, text in enumerate(('1', '38', '60', '86', '126', '173')):
        for j, font in enumerate((old, new)):
            sign = plate.copy()
            sign.paste((0, 0, 16), (0, 0), text_mask(font, text, 256, 256, True, (512, 512)))
            sign = sign.point(lambda v: int(v * 0.3))
            out.paste(sign.resize((192, 192), Image.Resampling.BOX), (i * 200 + 4, j * 200 + 4))
            out.paste(sign.resize((80, 80), Image.Resampling.BOX), (i * 200 + 60, 400 + j * 100 + 10))
    out.save(HERE / 'signs_distance.png')


def full_screen(old, new, text, x, y, name, shadow):
    """Old above new, each 960 x 544, the text at 1:1 where the game draws it, on a dark blurred wall."""
    wall = Image.open(GFX / 'brickwall.jpg').convert('RGB').resize((960, 960)).crop((0, 200, 960, 744))
    wall = wall.filter(ImageFilter.GaussianBlur(7)).point(lambda v: int(v * 0.22))
    out = Image.new('RGB', (960, 2 * 544 + 8), (90, 90, 90))
    for j, font in enumerate((old, new)):
        screen = wall.copy()
        if shadow:
            screen.paste((10, 10, 10), (0, 0), text_mask(font, text, x - 3, y + 3, False, (960, 544)))
        screen.paste((190, 190, 190), (0, 0), text_mask(font, text, x, y, False, (960, 544)))
        out.paste(screen, (0, j * 552))
    out.save(HERE / name)


def glyph_masks(data, codes):
    """{code: 1-bit ink in the Blitz cell, as drawn from the pen position}, 200 x 200."""
    gdi = ttf.gdi_font(ttf.TTF(data), 128)
    out = {}
    for g in fonts.rasterise(data, gdi, codes, True):
        im = Image.new('L', (200, 200))
        if g.w:
            im.paste(Image.frombytes('L', (g.w, g.h), g.pixels), (40 + g.xoff, 40 + g.yoff))
        out[g.code] = im
    return out


def characters(old, new):
    """Every character, old above new."""
    codes = list(range(33, 127))
    per_row, cw = 12, 104
    rows = -(-len(codes) // per_row)
    out = Image.new('L', (per_row * cw, rows * 250), 205)
    draw = ImageDraw.Draw(out)
    for i, code in enumerate(codes):
        x, y = (i % per_row) * cw, (i // per_row) * 250
        for j, masks in enumerate((old, new)):
            out.paste(0, (x + 6, y + j * 116), masks[code].crop((36, 40, 36 + 96, 40 + 122)))
    for r in range(1, rows):
        draw.line((0, r * 250 - 6, out.width, r * 250 - 6), fill=150)
    out.save(HERE / 'characters.png')


def rounds(old, first, new):
    """Three rows per character: the original, round 1, round 2."""
    codes, per_row, cw, rh = list(range(33, 127)), 14, 100, 344
    out = Image.new('L', (60 + per_row * cw, -(-len(codes) // per_row) * rh), 205)
    draw = ImageDraw.Draw(out)
    for i, code in enumerate(codes):
        x, y = 60 + (i % per_row) * cw, (i // per_row) * rh
        for j, masks in enumerate((old, first, new)):
            out.paste(0, (x, y + j * 110), masks[code].crop((36, 44, 36 + 96, 44 + 118)))
    for r in range(-(-len(codes) // per_row)):
        for j, label in enumerate(('old', '1', '2')):
            draw.text((8, r * rh + j * 110 + 48), label, font=LABEL, fill=90)
        draw.line((0, r * rh + rh - 6, out.width, r * rh + rh - 6), fill=150)
    out.save(HERE / 'rounds.png')


def floor_numbers(old, new):
    """Whole signs, dark: old above new at 1:2, and both again at a quarter of that area (farther off)."""
    plate = Image.open(GFX / 'sign.jpg').convert('RGB').resize((512, 512))
    texts = ('10', '20', '30', '50', '80', '90', '100', '103', '130', '173')
    out = Image.new('RGB', (5 * 260, 2 * (2 * 170 + 2 * 90) + 20), (0, 0, 0))
    for i, text in enumerate(texts):
        x, y = (i % 5) * 260, (i // 5) * 540
        for j, font in enumerate((old, new)):
            sign = plate.copy()
            sign.paste((0, 0, 16), (0, 0), text_mask(font, text, 256, 256, True, (512, 512)))
            sign = sign.point(lambda v: int(v * 0.36))
            out.paste(sign.resize((256, 256), Image.Resampling.BOX).crop((0, 45, 256, 211)), (x, y + j * 170))
            out.paste(sign.resize((128, 128), Image.Resampling.BOX).crop((0, 22, 128, 106)), (x + 64, y + 340 + j * 88))
    out.save(HERE / 'floor_numbers.png')


def every_floor(new):
    """0 to 200 on dark signs at a quarter of the size: is every number read at a glance?"""
    plate = Image.open(GFX / 'sign.jpg').convert('RGB').resize((512, 512))
    out = Image.new('RGB', (20 * 72, 11 * 34))
    for i in range(201):
        sign = plate.copy()
        sign.paste((0, 0, 16), (0, 0), text_mask(new, str(i), 256, 256, True, (512, 512)))
        sign = sign.point(lambda v: v // 2).resize((128, 128), Image.Resampling.BOX).crop((28, 48, 98, 80))
        out.paste(sign, (i % 20 * 72, i // 20 * 34))
    out.save(HERE / 'floors_0_200.png')


def digit_pairs(masks):
    """The most alike pairs of figures at a quarter of the size, as (likeness 0..1, pair): correlation of the grey pictures."""
    small = {}
    for d in '0123456789':
        values = list(masks[ord(d)].resize((50, 50), Image.Resampling.BOX).tobytes())
        mean = sum(values) / len(values)
        values = [v - mean for v in values]
        size = sum(v * v for v in values) ** 0.5
        small[d] = [v / size for v in values]
    return sorted(((sum(a * b for a, b in zip(small[p], small[q])), p + q) for p in small for q in small if p < q), reverse=True)


def ink(mask):
    return mask.histogram()[255]


def iou(a, b):
    return ink(ImageChops.darker(a, b)) / max(1, ink(ImageChops.lighter(a, b)))


def yardstick(code, like):
    """Liberation Mono Bold's letter, stretched to the ink box of ``like`` and thickened until it holds about as much ink."""
    box = like.getbbox()
    font = ImageFont.truetype(io.BytesIO(YARDSTICK.read_bytes()), 400)
    big = Image.new('L', (700, 700))
    ImageDraw.Draw(big).text((200, 100), chr(code), font=font, fill=255)
    w, h = box[2] - box[0], box[3] - box[1]
    best = None
    for grow in range(0, 9):
        gw, gh = max(1, w - 2 * grow), max(1, h - 2 * grow)
        im = Image.new('L', like.size)
        im.paste(big.crop(big.getbbox()).resize((gw, gh)).point(lambda v: 255 * (v > 127)), (box[0] + grow, box[1] + grow))
        if grow:
            im = im.filter(ImageFilter.MaxFilter(2 * grow + 1))
        if best is None or abs(ink(im) - ink(like)) < abs(ink(best) - ink(like)):
            best = im
    return best


def overlap(old, first, new):
    rows = []
    for code in range(33, 127):
        mark = yardstick(code, old[code])
        shifted = max(iou(old[code], ImageChops.offset(new[code], dx, dy)) for dx in range(-4, 5, 2) for dy in range(-4, 5, 2))
        rows.append((chr(code), iou(old[code], first[code]), iou(old[code], new[code]), shifted, iou(old[code], mark), iou(new[code], mark)))
    groups = [('A-Z', str.isupper), ('a-z', str.islower), ('0-9', str.isdigit), ('signs', lambda c: not c.isalnum())]
    lines = ['# Overlap of the new sign font with the old one (D-193)', '',
             'Made by `make_pictures.py`. Intersection over union of the 1-bit glyphs at `LoadFont` height 128, both drawn from the same pen position.', '',
             '* **round 1 / old**, **round 2 / old**: Floor 173 against the original; **best shift**: round 2 moved up to 4 pixels to fit best.',
             "* **yardstick / old**: Liberation Mono Bold, stretched to the old glyph's ink box and thickened to about its ink: what an unrelated",
             '  heavy typewriter letter gives in the same box. **yardstick / new**: the same letter against ours.', '',
             '| Group | round 1 / old | round 2 / old | best shift | yardstick / old | yardstick / new |', '|---|---|---|---|---|---|']
    for name, test in groups:
        part = [r for r in rows if test(r[0])]
        lines.append(f'| {name} (mean) | ' + ' | '.join(f'{sum(r[k] for r in part) / len(part):.2f}' for k in range(1, 6)) + ' |')
    lines += ['', '| Glyph | round 1 / old | round 2 / old | best shift | yardstick / old | yardstick / new |', '|---|---|---|---|---|---|']
    for r in rows:
        c = {'|': '&#124;', '`': '&#96;', '*': '\\*', '_': '\\_', '<': '&lt;', '\\': '\\\\'}.get(r[0], r[0])
        lines.append(f'| {c} | ' + ' | '.join(f'{v:.2f}' for v in r[1:]) + ' |')
    above = [f'{r[0]} {r[2]:.2f} ({r[4]:.2f})' for r in sorted(rows, key=lambda r: r[4] - r[2]) if r[2] > r[4] + 0.005]
    lines += ['', '## Above the yardstick', '', 'Round 2 against the original, the yardstick in brackets: ' + ', '.join(above) + '.', '',
              'What they have in common: a solid stem or diagonal in the only place the letter can have it, inside the same ink box, where the yardstick',
              "letter is lighter or cut differently. Where one of them breaks, the place is ours. The D",
              'is the exception: its bowl comes loose at both ends as the original\'s does (that was asked for); its lean, its low weight and its tips are ours.']
    lines += ['', '## Can two figures be confused?', '', 'Likeness (correlation) of the figures at a quarter of the size, the five most alike pairs:', '',
              '| | ' + ' | '.join('12345') + ' |', '|---|---|---|---|---|---|']
    for name, masks in (('old', old), ('round 1', first), ('round 2', new)):
        lines.append(f'| {name} | ' + ' | '.join(f'{b[0]} and {b[1]}: {a:.2f}' for a, b in digit_pairs(masks)[:5]) + ' |')
    (HERE / 'overlap.md').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print('\n'.join(lines[9:15] + lines[-3:]))
    print('above the yardstick:', ' '.join(f'{r[0]} {r[2]:.2f} ({r[4]:.2f})' for r in sorted(rows, key=lambda r: r[4] - r[2]) if r[2] > r[4]))


def main():
    data = OLD.read_bytes(), round_1(), NEW.read_bytes()
    old, new = baked(data[0]), baked(data[2])
    signs(old, new)
    distance(old, new)
    floor_numbers(old, new)
    every_floor(new)
    full_screen(old, new, 'PAUSED', 286, 154, 'paused.png', True)
    full_screen(old, new, 'YOU DIED', 256, 154, 'you_died.png', True)
    codes = list(range(33, 127))
    old, first, new = (glyph_masks(d, codes) for d in data)
    characters(old, new)
    rounds(old, first, new)
    overlap(old, first, new)


if __name__ == '__main__':
    main()
