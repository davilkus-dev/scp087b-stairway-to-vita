#!/usr/bin/env python3
"""Render the PS Vita e-manual (the LiveArea "Manual" book) from plain-text sources.

    python3 tools/make_manual.py

Sources: tools/manual/en.txt (default language) and tools/manual/ru.txt (Russian).
Output:  sce_sys/manual/001.png, 002.png, ...       shown for every language without its own set
         sce_sys/manual/08/001.png, ...             shown when the console language is Russian
                                                    (08 = SCE_SYSTEM_PARAM_LANG_RUSSIAN)
Pages are 960x544, opaque 8-bit palette PNG. Requires Pillow; builds do not.

Source format: "# Title" starts a page. A line "@cover" right after the title makes the cover
layout. Blank lines separate blocks. "- text" is a bullet. In a block of several lines, a short
first line is drawn as a subheading. The script fails if any page does not fit.
"""
from pathlib import Path
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
from make_art import ACCENT, INK, NOTE, TITLE, stairwell  # noqa: E402  (shared look)

ROOT = Path(__file__).resolve().parents[1]
FONT_DIR = ROOT / 'tools/font_sources/liberation_mono'  # the approved font (D-103), Latin and Cyrillic


def font(size, bold=True):
    """Liberation Mono from the repository, so the pages do not depend on the host's fonts."""
    name = 'LiberationMono-Bold.ttf' if bold else 'LiberationMono-Regular.ttf'
    return ImageFont.truetype(str(FONT_DIR / name), size)


SOURCES = {'': ROOT / 'tools/manual/en.txt', '08': ROOT / 'tools/manual/ru.txt'}
W, H = 960, 544
MARGIN_X, TOP, BOTTOM = 70, 118, 470          # body area
BODY = (214, 210, 200)


def parse(path):
    pages = []
    for raw in path.read_text(encoding='utf-8').splitlines():
        if raw.startswith('# '):
            pages.append({'title': raw[2:].strip(), 'cover': False, 'lines': []})
        elif raw.strip() == '@cover':
            pages[-1]['cover'] = True
        elif pages:
            pages[-1]['lines'].append(raw.rstrip())
    for p in pages:
        blocks, cur = [], []
        for line in p['lines'] + ['']:
            if line.strip():
                cur.append(line.strip())
            elif cur:
                blocks.append(cur)
                cur = []
        p['blocks'] = blocks
    return pages


def wrap(draw, text, fnt, width):
    words, lines, cur = text.split(), [], ''
    for w in words:
        trial = (cur + ' ' + w).strip()
        if draw.textlength(trial, font=fnt) <= width or not cur:
            cur = trial
        else:
            lines.append(cur)
            cur = w
    if cur:
        lines.append(cur)
    return lines


def layout(draw, blocks, size):
    """Return draw ops [(x, y, text, font, colour)] and the bottom y, for a body font size."""
    body, bold = font(size, bold=False), font(size)
    line_h, gap = int(size * 1.32), int(size * 0.75)
    width = W - 2 * MARGIN_X
    ops, y = [], TOP
    for block in blocks:
        for i, line in enumerate(block):
            if line.startswith('- '):
                indent = int(size * 1.2)
                ops.append((MARGIN_X, y, '•', bold, ACCENT))
                for j, part in enumerate(wrap(draw, line[2:], body, width - indent)):
                    ops.append((MARGIN_X + indent, y, part, body, BODY))
                    y += line_h
            elif i == 0 and len(block) > 1 and len(line) <= 48:
                ops.append((MARGIN_X, y, line, bold, ACCENT))
                y += line_h
            else:
                for part in wrap(draw, line, body, width):
                    ops.append((MARGIN_X, y, part, body, BODY))
                    y += line_h
        y += gap
    return ops, y - gap


def render_page(page, number, total):
    if page['cover']:
        im = stairwell((W, H), lamp=(0.12, 0.05))
        d = ImageDraw.Draw(im)
        title = page['title']
        main, _, sub = title.partition(' ')  # "SCP-087-B" + edition name
        d.text((W - 70, 300), main, font=font(120), fill=TITLE, anchor='rs')
        d.text((W - 70, 345), sub.upper(), font=font(34), fill=ACCENT, anchor='rs')
        y = 440
        for line in (l for b in page['blocks'] for l in b):
            d.text((W - 70, y), line, font=font(22, bold=False), fill=NOTE, anchor='rs')
            y += 32
        return im
    im = Image.new('RGB', (W, H), INK)
    d = ImageDraw.Draw(im)
    d.text((MARGIN_X, 74), page['title'], font=font(36), fill=TITLE, anchor='ls')
    d.line((MARGIN_X, 90, W - MARGIN_X, 90), fill=ACCENT, width=2)
    for size in (24, 23, 22, 21, 20, 19, 18):
        ops, bottom = layout(d, page['blocks'], size)
        if bottom <= BOTTOM:
            break
    else:
        raise SystemExit(f'Page "{page["title"]}" does not fit even at 18 px; shorten the text.')
    for x, y, text, fnt, colour in ops:
        d.text((x, y), text, font=fnt, fill=colour, anchor='la')
    d.text((W - MARGIN_X, H - 34), f'{number} / {total}', font=font(18, bold=False), fill=NOTE, anchor='rs')
    d.text((MARGIN_X, H - 34), 'SCP-087-B', font=font(18), fill=NOTE, anchor='ls')
    return im


def main():
    out_root = ROOT / 'sce_sys/manual'
    for lang, src in SOURCES.items():
        pages = parse(src)
        out = out_root / lang if lang else out_root
        out.mkdir(parents=True, exist_ok=True)
        for old in out.glob('*.png'):
            old.unlink()
        for n, page in enumerate(pages, 1):
            im = render_page(page, n, len(pages))
            path = out / f'{n:03d}.png'
            im.quantize(colors=128, method=Image.Quantize.MEDIANCUT).save(path, optimize=True)
            print(f'wrote {path.relative_to(ROOT)}  ({page["title"]})')


if __name__ == '__main__':
    main()
