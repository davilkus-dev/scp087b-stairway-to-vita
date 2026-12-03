"""Pictures for D-123 / D-137 (M3 step 3.5): the covered ``scpdone.jpg`` and the button-symbol options.

Not a test; run it by hand (standard library + Pillow, writes only into ``build/d123/``)::

    python3 tests/d123_report.py

Outputs (PNG, 1:1 unless the name says x3):

* ``scpdone_<lang>_before.png`` / ``_after.png`` / ``_diff.png``: the original 640 x 480 picture, the
  picture the converter stores (the prompt rectangle black) and the pixels that changed;
* ``scpdone_<lang>_screen.png``: the converted picture centred on the Vita screen (960 x 544) with the
  Vita prompt drawn by the baked HUD font, where the game draws it (``prompt_screen_position``);
* ``symbols_x3.png``: the four options of D-137 for the button symbol, with the real baked atlas.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from PIL import Image  # noqa: E402

from assets import fonts, textures  # noqa: E402
import font_reader  # noqa: E402

GAME = ROOT / 'reference/original/scp087b-ee-v4.1/GFX/scpdone.jpg'
OVERLAY = ROOT / 'reference/original/scp087b-ee-v4.1-ru-overlay/GFX/scpdone.jpg'
LIBERATION = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'
OUT = ROOT / 'build/d123'
CROSS, CIRCLE = '', ''

# The strings (assets/strings/*.txt use the same words; {enter} is replaced by the symbol).
PROMPTS = {'en': 'Press {enter} to continue', 'ru': 'Нажмите {enter}, '
           'чтобы продолжить'}


def prompt_screen_position():
    """Where the game draws the prompt: ``Text(GraphicsWidth()/2, GraphicsHeight()/2+140, s, True, True)``;
    the original line sat at image y 362-398, centre 380, and the 640 x 480 image is centred on 544
    (top at 32), so 380 + 32 = 412 = 272 + 140."""
    return 960 // 2, 544 // 2 + 140


def hud_font(extra=''):
    """The baked HUD font; ``extra`` adds characters to the atlas (the preview of option A needs U+00D7
    and U+25CB, which the shipped atlas does not hold)."""
    data = LIBERATION.read_bytes()
    chars = ''.join(sorted(set(fonts.char_set('gfx/courier.ttf', {})) | set(extra), key=ord))
    blob = fonts.convert(data, 18, 'gfx/courier.ttf', chars)
    return font_reader.read_entry(blob['data'], (blob['width'], blob['height']))


def draw_text(canvas, font, text, x, y, centre, colour=(255, 255, 255)):
    """Composite ``text`` (a str) onto the RGB Pillow image ``canvas`` as the engine does."""
    cov, box = font_reader.render(font, text, x, y, centre, centre, canvas.width, canvas.height)
    if box is None:
        return
    px = canvas.load()
    for yy in range(box[1], box[3]):
        for xx in range(box[0], box[2]):
            a = cov[yy * canvas.width + xx]
            if a:
                r, g, b = px[xx, yy]
                px[xx, yy] = tuple((c * a + o * (255 - a)) // 255 for c, o in zip(colour, (r, g, b)))


def scpdone_pictures(font):
    OUT.mkdir(parents=True, exist_ok=True)
    for lang, path in (('en', GAME), ('ru', OVERLAY)):
        before = Image.open(path).convert('RGB')
        decoded = textures.decode(path)
        covered = textures.cover_prompt(decoded, 'gfx/scpdone.jpg')
        after = Image.frombytes('RGBA', covered[1:3], covered[0]).convert('RGB')
        before.save(OUT / f'scpdone_{lang}_before.png')
        after.save(OUT / f'scpdone_{lang}_after.png')
        diff = Image.new('RGB', before.size, (0, 0, 0))
        bp, ap, dp = before.load(), after.load(), diff.load()
        for y in range(before.height):
            for x in range(before.width):
                if bp[x, y] != ap[x, y]:
                    dp[x, y] = (255, 255, 255)
        diff.save(OUT / f'scpdone_{lang}_diff.png')
        screen = Image.new('RGB', (960, 544), (0, 0, 0))
        screen.paste(after, ((960 - 640) // 2, (544 - 480) // 2))
        cx, cy = prompt_screen_position()
        draw_text(screen, font, PROMPTS[lang].replace('{enter}', CROSS), cx, cy, True)
        screen.save(OUT / f'scpdone_{lang}_screen.png')


def symbols_picture(font):
    """Four options for the symbol in 'Press <symbol> to continue' (3x, nearest): A glyphs of Liberation
    Mono (U+00D7 for Cross, U+25CB for Circle: the font has no cross symbol), B generated symbols baked into
    the atlas (recommended), C words, D coloured symbols (blue cross, pink circle: needs a colour run)."""
    lines = []
    for label, cross, circle, tint in (
            ('A  font glyphs (x, o)', '×', '○', None),
            ('B  generated symbols (recommended)', CROSS, CIRCLE, None),
            ('C  words', 'Cross', 'Circle', None),
            ('D  coloured symbols', CROSS, CIRCLE, ((110, 160, 255), (255, 110, 150)))):
        lines.append((label, cross, circle, tint))
    row_h = 22
    canvas = Image.new("RGB", (340, 8 + len(lines) * 3 * row_h), (0, 0, 0))
    y = 6
    for label, cross, circle, tint in lines:
        draw_text(canvas, font, label, 6, y, False, (140, 140, 140))
        y += row_h
        for glyph, colour in ((cross, tint[0] if tint else (255, 255, 255)),
                              (circle, tint[1] if tint else (255, 255, 255))):
            text = PROMPTS['en'].replace('{enter}', glyph)
            if tint:       # the colour run: the line in white, the symbol in its colour
                head, _, tail = PROMPTS['en'].partition('{enter}')
                x = 6 + 20
                draw_text(canvas, font, head, x, y, False)
                x += font.string_width(head)
                draw_text(canvas, font, glyph, x, y, False, colour)
                x += font.string_width(glyph)
                draw_text(canvas, font, tail, x, y, False)
            else:
                draw_text(canvas, font, text, 6 + 20, y, False)
            y += row_h
        y += 0
    canvas.resize((canvas.width * 3, canvas.height * 3), Image.Resampling.NEAREST).save(OUT / 'symbols_x3.png')


def main():
    font = hud_font()
    scpdone_pictures(font)
    symbols_picture(hud_font('\u00d7\u25cb'))
    print(f'wrote {sorted(p.name for p in OUT.iterdir())} to {OUT}')


if __name__ == '__main__':
    main()
