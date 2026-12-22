"""Baked bitmap fonts (D-103, D-131): ``LoadFont`` of a TTF -> A8 glyph atlas + Blitz metrics.

Blitz3D does not draw TrueType text at run time. ``gxGraphics::loadFont`` asks GDI to render
every character of the font once, into a strip, and ``gxFont::render`` later copies the cells
(``gxruntime/gxgraphics.cpp:233-359``, ``gxfont.cpp``). This module reproduces that:

* the *metrics* (em size for the requested cell height, ascent, descent, per-character width
  with Blitz's negative-bearing widening) come from the font's own tables through ``ttf.py``,
  the way GDI computes them (docs/ASSETS.md "Fonts" gives file:line for every rule);
* the *glyph bitmaps* come from Pillow/FreeType (D-121: glyph rasterising only). Their shapes may
  differ from GDI's by a pixel here and there (D-126); their position is a free choice of the
  asset, the metrics are not;
* atlas packing, mip chain and file format are our own code, so the output does not depend on
  Pillow's layout.

Only the fonts the ported game draws are baked (the sign font and the HUD font); which
characters each atlas holds is derived from the ``Text`` calls of ``game.bb`` (``derive``).
"""
import re
import struct
import sys
from collections import namedtuple
from pathlib import Path

from . import paths, resize, ttf

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from asset_inventory import STRING, strip_comment  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ENTRY_VERSION = 1
HEADER_SIZE = 48
GLYPH_SIZE = 16
MAX_ATLAS = 1024
BLEED_FREE_LEVELS = 3         # mip levels 0..3 are free of neighbour bleed (a constant of the format: for
                              # the sign font at 128, M=4 needs 1,010,688 px of cells and the packer cannot fit them
                              # into 1024 x 1024; M=3 needs 645,888 px)
DEFAULT_CHAR = 32             # converter's choice, see docs/ASSETS.md (no text of the game reaches it)

# The HUD font. The original asks for GFX\Courier.ttf, a file it never shipped (so Windows used
# a system font). D-103 (owner, 2026-12-01): bake Liberation Mono instead.
# DEVIATION(D-131): the substitute's metrics are its own (em 15 for cell height 18), antialiased.
LIBERATION_MONO = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'
SUBSTITUTES = {'gfx/courier.ttf': (LIBERATION_MONO, 'Liberation Mono Regular 2.1.5 (SIL OFL 1.1), '
                                   'tools/font_sources/liberation_mono/ (D-103)')}

# The sign font. The original's GFX/Pretext.TTF may not be shipped (docs/LICENCE_REPORT.md): the port bakes its own font, drawn by
# tools/make_sign_font.py with the same metrics, under the original's entry name, so the game code does not know.
# DEVIATION(D-193): the glyph shapes of the signs, "PAUSED" and "YOU DIED" are the port's own.
STAIRWELL_TYPE = ROOT / 'tools/font_sources/stairwell_type/StairwellType.ttf'
PORT_REPLACED = {'gfx/pretext.ttf': (STAIRWELL_TYPE, 'port: Stairwell Type 1.000 (Davilkus Games, SIL OFL 1.1), '
                                     'tools/font_sources/stairwell_type/ (D-193)')}

# Fonts the game loads with LoadFont that are not baked. game.bb:39 MenuFont2 is used by the
# launcher only, and the launcher is not ported (D-104). ('verdana' is a system font without a
# file, so it never appears as a file reference.)
NOT_BAKED = {('gfx/courier.ttf', 16): 'game.bb:39 MenuFont2 (launcher only, D-104)'}

# Baked characters per font file, besides what the Text calls need. The sign font: ASCII 33-122 is
# what the random sign text draws (game.bb:2094, 2837) plus the space. Courier:
# printable ASCII.
BASE_CHARS = {'gfx/pretext.ttf': range(32, 123), 'gfx/courier.ttf': range(32, 127), 'gfx/menu.ttf': range(32, 127)}

# M3 step 3.5 (D-123 option A, D-137): the HUD font also bakes the Russian alphabet (the prompts of the
# Russian build, ``assets/strings/ru.txt``) and two generated button symbols at Private Use Area
# code points, so one atlas and one draw path serve the whole text. Text is UTF-8 at run time; the
# original's ASCII glyphs are unchanged (their metrics are the same bytes, tests/test_fonts.py).
# Liberation Mono has every Russian letter (checked by the tests) but no cross symbol.
CYRILLIC = ''.join(chr(c) for c in [0x401] + list(range(0x410, 0x450)) + [0x451])   # Ё, А-я, ё
ICON_CROSS = 0xE000      # the Cross button symbol (the enter button of the default Western setting)
ICON_CIRCLE = 0xE001     # the Circle button symbol (the enter button when the system uses Circle)
ICON_START = 0xE002      # the Start button symbol (M3 step 3.6, D-138: pause and restart prompts, D-105)
ICON_CODES = (ICON_CROSS, ICON_CIRCLE, ICON_START)   # the HUD font's symbols: unchanged by M6 step 6.1
ICON_SIZE = 10           # Cross and Circle: ink is ICON_SIZE x ICON_SIZE pixels, sitting on the baseline
ICON_ADVANCE = 12        # pen advance: one pixel of space each side of the ink (the glyphs of the font
                         # are 9 px advance with their own bearings)
START_WIDTH, START_HEIGHT = 14, 8   # Start: the Vita's small rounded bar, outline, on the baseline
START_ADVANCE = 16                  # the same one pixel of space each side

# M6 step 6.1 (D-148 item 3, D-150): the menu font also bakes the other button symbols, generated the same way, one
# colour, Private Use Area code points after the three above. The HUD font keeps its three.
ICON_TRIANGLE = 0xE003   # the Triangle button
ICON_SQUARE = 0xE004     # the Square button
ICON_SELECT = 0xE005     # the Select button
ICON_L = 0xE006          # the L shoulder button
ICON_R = 0xE007          # the R shoulder button
ICON_DPAD = 0xE008       # the D-pad
ICON_STICK = 0xE009      # an analogue stick
MENU_ICON_CODES = ICON_CODES + (ICON_TRIANGLE, ICON_SQUARE, ICON_SELECT, ICON_L, ICON_R, ICON_DPAD, ICON_STICK)
ICON_NAMES = {ICON_CROSS: 'cross', ICON_CIRCLE: 'circle', ICON_START: 'start', ICON_TRIANGLE: 'triangle',
              ICON_SQUARE: 'square', ICON_SELECT: 'select', ICON_L: 'l', ICON_R: 'r', ICON_DPAD: 'dpad',
              ICON_STICK: 'stick'}
# The ink of a symbol is relative to the font's cell height: ICON_INK_PERCENT of it (the HUD font's 18 gives the 10
# pixels above, the menu font's 32 gives 18, its 20 gives 11).
ICON_INK_PERCENT = 55

# The menu font (M6 step 6.1, D-148 item 2, D-150): Liberation Mono, which is already in the repository for the HUD font
# (D-103), baked at two sizes (Blitz cell heights, D-131 item 2) for the menus: the large one for titles and items, the
# small one for hints, values and the button-prompt row. Latin, Cyrillic, a few typographic characters and every
# button symbol. It is the port's own font, not one the original loads: it lives in menu.pak (plan section 14, the menu
# set), under the name ``gfx/menu.ttf`` (``gfx/menu.ttf.f30``, ``gfx/menu.ttf.f24``).
MENU_FONT = 'gfx/menu.ttf'
MENU_SIZES = (30, 24)
MENU_PUNCTUATION = '…—–«»№•°×’'   # ... em/en dash << >> No bullet deg x '
PORT_FONTS = {MENU_FONT: (LIBERATION_MONO, 'Liberation Mono Regular 2.1.5 (SIL OFL 1.1), '
                          'tools/font_sources/liberation_mono/ (D-103, D-148 item 2)')}
EXTRA_CHARS = {'gfx/courier.ttf': CYRILLIC + ''.join(chr(c) for c in ICON_CODES),
               MENU_FONT: CYRILLIC + MENU_PUNCTUATION + ''.join(chr(c) for c in MENU_ICON_CODES)}
ALL_ICON_CODES = MENU_ICON_CODES
# The sign font is drawn with font smoothing off (gxgraphics.cpp:250-253): 1-bit coverage, with a mip
# chain because the sign texture it replaces was mipmapped. Liberation Mono is antialiased
# (D-103) and has no mips (2D text).
ALIASED = {'gfx/pretext.ttf': True, 'gfx/courier.ttf': False, 'gfx/menu.ttf': False}

FontUse = namedtuple('FontUse', 'file size where')
# file: original on-disk spelling ('GFX/Courier.ttf'), size: LoadFont height, where: call site


class FontError(ValueError):
    pass


def port_font_uses():
    """{normalised path: [FontUse]} of the fonts the port itself bakes (the menu font at its two sizes). The
    original's own ``LoadFont`` calls are ``collect``'s."""
    return {MENU_FONT: [FontUse('menu font', size, f'port: menu font {size} (D-148 item 2)') for size in MENU_SIZES]}


def default_size():
    """``LoadFont``'s height when the call gives none (bbgraphics.cpp:1292)."""
    return 12


_LOADFONT = re.compile(r'\bLoadFont\s*\(\s*"([^"]*)"\s*(?:,\s*(\d+))?', re.I)


def collect(inventory):
    """Return {normalised path: [FontUse]} for every font file ``game.bb`` loads, minus the
    ones that are not baked. A font file this module has no rule for stops the build (D-015)."""
    game_dir = Path(inventory['game_dir'])
    found = {}
    for ref in inventory['references']:
        if ref['loader'] != 'LoadFont' or ref['source'] != 'game.bb':
            continue
        line = strip_comment(game_dir.joinpath('source', ref['source']).read_bytes().decode(
            'cp1252').splitlines()[ref['line'] - 1])
        m = _LOADFONT.search(line)
        if not m:
            raise FontError(f"game.bb:{ref['line']}: cannot read the LoadFont call")
        key = paths.normalise(m.group(1))
        size = int(m.group(2)) if m.group(2) else default_size()
        if (key, size) in NOT_BAKED:
            continue
        if key not in BASE_CHARS:
            raise FontError(f"game.bb:{ref['line']}: font {m.group(1)} has no baking rule")
        use = FontUse(ref['path'], size, f"game.bb:{ref['line']} LoadFont")
        if use not in found.setdefault(key, []):
            found[key].append(use)
    return found


# ---------------------------------------------------------------------------------------------
# Which characters: derived from game.bb
# ---------------------------------------------------------------------------------------------
_ASSIGN = re.compile(r'\b(\w+)\s*=\s*LoadFont\s*\(\s*"([^"]*)"', re.I)
_SETFONT = re.compile(r'\bSetFont\s+(\w+)', re.I)
_TEXT = re.compile(r'\bText\b', re.I)
_NUMBER_LIT = re.compile(r'\bnumber\s*=\s*"([^"]*)"', re.I)
_NUMBER_EXPR = re.compile(r'\bnumber\s*=\s*[^"\s]', re.I)
_CHRRAND = re.compile(r'\bChr\s*\(\s*Rand\s*\(\s*(\d+)\s*,\s*(\d+)\s*\)\s*\)', re.I)
SIGN_FUNCTIONS = ('createfloor', 'drawfloormarkers')     # Text(256,256,number,True,True)


def _function_name(line):
    low = line.strip().lower()
    if not low.startswith('function '):
        return None
    return re.split(r'[.(%$\s]', low.split(None, 1)[1])[0]


def derive(game_dir):
    """Characters ``game.bb`` can draw with each font file, from the source. Returns
    {normalised font path: (set of chars, notes)}.

    * ``Text`` string literals belong to the font of the nearest preceding ``SetFont`` that is
      still in scope (a ``SetFont`` lasts to the end of its block; the game sets the font right
      before the calls that use it). A function starts with the font the main loop ends every pass
      with, which is the last top-level ``SetFont`` before the first function (game.bb:1303).
    * The floor sign text (``Text(256,256,number,True,True)`` in ``CreateFloor`` and
      ``DrawFloorMarkers``) is the ``number = "..."`` literals, the digits of ``floornum+1`` and
      ``Rand(1200,2400)``, and ``Chr(Rand(33,122))``. It is drawn with the font that is set when
      the function runs: ``DrawFloorMarkers`` sets it itself, ``CreateFloor`` is called after
      ``SetFont font`` (game.bb:2539), so its font is the one in effect at its call sites.
    """
    text = Path(game_dir).joinpath('source/game.bb').read_bytes().decode('cp1252')
    lines = [strip_comment(r) for r in text.splitlines()]
    var_file = {}
    for line in lines:
        m = _ASSIGN.search(line)
        if m and '.' in m.group(2):
            var_file[m.group(1).lower()] = paths.normalise(m.group(2))
    # The font in effect at each line. A SetFont lasts to the end of the block it is written in
    # (the source is indented with tabs): the one at game.bb:4011 sits in a one-shot block of
    # UpdateFloors, and every pass of the main loop ends with SetFont font1 (game.bb:1303), so
    # the credits drawn at game.bb:4336 and 4348 use font1, not the font set at 4011.
    first_function = next((i for i, line in enumerate(lines) if _function_name(line)), len(lines))
    main_font = None                   # the font every pass of the main loop ends with
    for line in lines[:first_function]:
        m = _SETFONT.search(line)
        if m and len(line) - len(line.lstrip(' \t')) <= 1:
            main_font = m.group(1).lower()
    cur_at, fn_at, fn = [], [], None
    own_font = {}                      # function -> it contains a SetFont of its own
    scopes = []                        # [(indent, font variable)], innermost last
    for line in lines:
        if line.strip():
            indent = len(line) - len(line.lstrip(' \t'))
            while scopes and scopes[-1][0] > indent:
                scopes.pop()
        f = _function_name(line)
        if f:
            fn = f
            scopes = [(0, main_font)] if main_font else []   # a function starts with the caller's font
        if line.strip().lower().startswith('end function'):
            fn = None
        m = _SETFONT.search(line)
        if m:
            if scopes and scopes[-1][0] == indent:
                scopes.pop()
            scopes.append((indent, m.group(1).lower()))
            if fn:
                own_font[fn] = True
        cur_at.append(scopes[-1][1] if scopes else None)
        fn_at.append(fn)
    call_fonts = {f: set() for f in SIGN_FUNCTIONS}
    for no, line in enumerate(lines):
        for f in SIGN_FUNCTIONS:
            if fn_at[no] != f and re.search(r'\b' + f + r'\s*\(', line, re.I):
                call_fonts[f].add(cur_at[no])
    chars, notes = {}, {}

    def add(font, s, why):
        key = var_file.get(font)
        if key is None:
            return
        chars.setdefault(key, set()).update(s)
        notes.setdefault(key, set()).add(why)

    for no, line in enumerate(lines):
        fn = fn_at[no]
        if fn in SIGN_FUNCTIONS:
            fonts = {cur_at[no]} if own_font.get(fn) else call_fonts[fn]
            for font in fonts:
                for lit in _NUMBER_LIT.findall(line):
                    add(font, lit, 'sign text literals')
                for a, b in _CHRRAND.findall(line):
                    add(font, (chr(c) for c in range(int(a), int(b) + 1)),
                        'random sign characters')
                if _NUMBER_EXPR.search(line):
                    add(font, '0123456789', 'sign floor numbers')
        if cur_at[no] is None:
            continue
        bare = STRING.sub('""', line)
        if _TEXT.search(bare):
            lits = STRING.findall(line)
            if lits:
                add(cur_at[no], ''.join(lits), 'Text literals')
            if '+' in bare:
                add(cur_at[no], '0123456789.-', 'numbers appended to Text strings')
    return {k: (chars[k], sorted(notes[k])) for k in chars}


def char_set(key, derived):
    """The characters baked for font ``key``: the base range plus what the source needs. A
    character outside printable ASCII (or not in the base range) stops the build."""
    # DEVIATION(D-131): only the characters the game draws are baked, not tmFirstChar..tmLastChar.
    base = set(chr(c) for c in BASE_CHARS[key])
    need = derived.get(key, (set(), []))[0]
    extra = {c for c in need if c not in base}
    if extra:
        raise FontError(f'{key}: game.bb draws {sorted(extra)!r}, which the baked range '
                        f'{min(base)!r}-{max(base)!r} does not contain')
    return sorted(base | need | set(EXTRA_CHARS.get(key, '')), key=ord)


def ranges(codes):
    """[32, 33, 34, 40] -> '32-34,40'."""
    codes, out, i = sorted(codes), [], 0
    while i < len(codes):
        j = i
        while j + 1 < len(codes) and codes[j + 1] == codes[j] + 1:
            j += 1
        out.append(str(codes[i]) if i == j else f'{codes[i]}-{codes[j]}')
        i = j + 1
    return ','.join(out)


# ---------------------------------------------------------------------------------------------
# Glyph bitmaps (Pillow: glyph rasterising only)
# ---------------------------------------------------------------------------------------------
Glyph = namedtuple('Glyph', 'code advance xoff yoff w h pixels ink_left ink_top')
# advance: Blitz's width of the character; xoff, yoff: ink's top-left from the pen position at
# the top of the line (Text's x, y); pixels: w*h bytes, 0..255 coverage


def icon_ink(cell):
    """The ink size u of a square symbol for a font whose cell is ``cell`` pixels high (ICON_INK_PERCENT of it): the
    HUD font's cell 18 gives 10, the menu font's 32 gives 18 and its 20 gives 11."""
    return (cell * ICON_INK_PERCENT + 50) // 100


def icon_shape(code, cell=18):
    """(ink width, ink height, advance) of a generated symbol in a font with cell height ``cell``. The advance leaves
    max(2, u // 6) pixels of space around the ink, one on each side for the HUD font."""
    u = icon_ink(cell)
    gap = max(2, u // 6)
    if code in (ICON_CROSS, ICON_CIRCLE, ICON_TRIANGLE, ICON_SQUARE, ICON_DPAD, ICON_STICK):
        return u, u, u + gap
    if code in (ICON_START, ICON_SELECT):
        width, height = u * 14 // 10, u * 8 // 10               # 14 x 8 for u = 10: the Vita's small rounded bar
        return width, height, width + gap
    if code in (ICON_L, ICON_R):
        width, height = u * 16 // 10, u * 9 // 10                # a shoulder button: wide and flat
        return width, height, width + gap
    raise FontError(f'no generated symbol for U+{code:04X}')


def _ring_points(cx, cy, radius, start_deg, end_deg, steps=24):
    import math
    return [(cx + radius * math.cos(math.radians(start_deg + (end_deg - start_deg) * i / steps)),
             cy + radius * math.sin(math.radians(start_deg + (end_deg - start_deg) * i / steps)))
            for i in range(steps + 1)]


def _shoulder_letter(draw, code, width, height, scale):
    """Knocks the letter L or R out of a filled shoulder button (coverage 0)."""
    cx, cy = width / 2, height / 2
    letter_h, letter_w = height * 0.56, height * 0.36
    thick = max(scale, int(height * 0.13))
    left, right = cx - letter_w / 2, cx + letter_w / 2
    top, bottom = cy - letter_h / 2, cy + letter_h / 2
    if code == ICON_L:
        draw.line([(left, top), (left, bottom), (right, bottom)], fill=0, width=thick, joint='curve')
    else:
        bowl = letter_h * 0.52
        radius = bowl / 2
        points = [(left, bottom), (left, top), (right - radius, top)]
        points += _ring_points(right - radius, top + radius, radius, -90, 90)
        points += [(left, top + bowl)]
        draw.line(points, fill=0, width=thick, joint='curve')
        draw.line([(left + letter_w * 0.35, top + bowl), (right, bottom)], fill=0, width=thick)


def icon_pixels(code, cell=18, scale=16, menu_style=False):
    """Coverage (width * height bytes, 0..255) of a button symbol, drawn at ``scale`` times the size and averaged down
    (area average, antialiased like the fonts). Cross: two diagonal strokes; Circle: a ring; Triangle: a triangle
    outline; Square: a square outline; Start and Select: a rounded bar outline (``menu_style`` adds the mark inside:
    a right-pointing triangle for Start, two bars for Select); L and R: a filled shoulder button with the letter cut
    out; D-pad: the outline of a plus; stick: a ring with a dot. The stroke is ``max(2, (u + 2) // 5)`` pixels wide,
    2 for the HUD font. Cross, Circle and the HUD font's Start are the symbols of M3 and have not changed."""
    from PIL import Image, ImageDraw
    width, height, _ = icon_shape(code, cell)
    u = icon_ink(cell)
    big_w, big_h = width * scale, height * scale
    im = Image.new('L', (big_w, big_h), 0)
    draw = ImageDraw.Draw(im)
    stroke = max(2, (u + 2) // 5) * scale
    half = stroke // 2
    if code == ICON_START or code == ICON_SELECT:
        draw.rounded_rectangle([0, 0, big_w - 1, big_h - 1], radius=big_h // 2, outline=255, width=stroke)
        if menu_style:
            cx, cy = big_w / 2, big_h / 2
            if code == ICON_START:
                th = big_h * 0.40
                tw = th * 0.9
                draw.polygon([(cx - tw / 2 + tw * 0.12, cy - th / 2), (cx - tw / 2 + tw * 0.12, cy + th / 2),
                              (cx + tw / 2 + tw * 0.12, cy)], fill=255)
            else:
                bar_w, bar_t = big_w * 0.32, max(scale, big_h * 0.11)
                for dy in (-bar_t * 1.1, bar_t * 1.1):
                    draw.rectangle([cx - bar_w / 2, cy + dy - bar_t / 2, cx + bar_w / 2, cy + dy + bar_t / 2],
                                   fill=255)
    elif code == ICON_CROSS:
        inset = 12 * scale * u // 100                 # 1.2 pixels at u = 10
        far = big_w - 1 - inset                       # pixel centres: symmetric about (big - 1) / 2
        draw.line([(inset, inset), (far, far)], fill=255, width=stroke)
        draw.line([(far, inset), (inset, far)], fill=255, width=stroke)
    elif code == ICON_CIRCLE:
        draw.ellipse([0, 0, big_w - 1, big_h - 1], outline=255, width=stroke)
    elif code == ICON_SQUARE:
        draw.rectangle([0, 0, big_w - 1, big_h - 1], outline=255, width=stroke)
    elif code == ICON_TRIANGLE:
        apex = (big_w / 2, half + stroke * 0.35)
        points = [apex, (half, big_h - 1 - half), (big_w - 1 - half, big_h - 1 - half), apex]
        draw.line(points, fill=255, width=stroke, joint='curve')
    elif code == ICON_DPAD:
        a, b = big_w / 3, big_w * 2 / 3
        outline = [(a, half), (b, half), (b, a), (big_w - 1 - half, a), (big_w - 1 - half, b), (b, b),
                   (b, big_h - 1 - half), (a, big_h - 1 - half), (a, b), (half, b), (half, a), (a, a), (a, half)]
        draw.line(outline, fill=255, width=stroke, joint='curve')
    elif code == ICON_STICK:
        draw.ellipse([0, 0, big_w - 1, big_h - 1], outline=255, width=stroke)
        dot = big_w * 0.15
        draw.ellipse([big_w / 2 - dot, big_h / 2 - dot, big_w / 2 + dot, big_h / 2 + dot], fill=255)
    elif code in (ICON_L, ICON_R):
        draw.rounded_rectangle([0, 0, big_w - 1, big_h - 1], radius=big_h // 3, fill=255)
        _shoulder_letter(draw, code, big_w, big_h, scale)
    if menu_style:
        # PIL's thick diagonal lines differ by a supersampled pixel between the two sides: the symbols that are
        # symmetric by design are made exactly so (union with their mirror image), in the menu font only; the HUD font's
        # symbols of M3 stay as they are (their digests are pinned by tests/test_fonts.py)
        from PIL import ImageChops, ImageOps
        if code in (ICON_CROSS, ICON_CIRCLE, ICON_SQUARE, ICON_DPAD, ICON_STICK, ICON_TRIANGLE, ICON_SELECT):
            im = ImageChops.lighter(im, ImageOps.mirror(im))
        if code in (ICON_CROSS, ICON_CIRCLE, ICON_SQUARE, ICON_DPAD, ICON_STICK):
            im = ImageChops.lighter(im, ImageOps.flip(im))
    return im.resize((width, height), Image.Resampling.BOX).tobytes()


def icon_glyph(code, gdi, menu_style=False):
    """A generated symbol as a glyph: ink centred in its advance. The HUD font's symbols sit on the baseline (as in
    M3); in ``menu_style`` the flat ones (bars, shoulder buttons) are centred on the height of the square symbols."""
    width, height, advance = icon_shape(code, gdi.height)
    pixels = icon_pixels(code, gdi.height, menu_style=menu_style)
    below = (icon_ink(gdi.height) - height) // 2 if menu_style else 0
    return Glyph(code, advance, (advance - width) // 2, gdi.ascent - height - below, width, height, pixels, 0, 0)


def rasterise(font_bytes, gdi, codes, aliased, menu_style=False):
    """Glyph bitmaps of ``codes`` at ``gdi.ppem``. The bitmap is cropped to its ink; where it is
    drawn follows Blitz: the pen advances by the Blitz width, the glyph origin sits ``shift``
    pixels right of the pen (``gxgraphics.cpp:331``) and the baseline ``ascent`` below the top.

    DEVIATION(D-131): the bitmaps are FreeType's, not GDI's, and the ink is not clipped to the
    Blitz cell (``ExtTextOut`` with ``ETO_CLIPPED``, ``gxgraphics.cpp:330-331``): the few
    glyphs that hang one pixel over keep that column. The metrics do not depend on the bitmaps."""
    import io
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype(io.BytesIO(font_bytes), gdi.ppem,
                              layout_engine=ImageFont.Layout.BASIC)
    side = 4 * gdi.ppem + 64
    ox, oy = 2 * gdi.ppem, 2 * gdi.ppem + 32
    out = []
    for code in codes:
        if code in ALL_ICON_CODES:
            out.append(icon_glyph(code, gdi, menu_style))
            continue
        width, shift = gdi.blitz_width(code)
        im = Image.new('L', (side, side), 0)
        draw = ImageDraw.Draw(im)
        draw.fontmode = '1' if aliased else 'L'
        draw.text((ox, oy), chr(code), font=font, fill=255, anchor='ls')
        box = im.getbbox()
        if box is None:
            out.append(Glyph(code, width, 0, 0, 0, 0, b'', 0, 0))
            continue
        left, top, right, bottom = box[0] - ox, box[1] - oy, box[2] - ox, box[3] - oy
        pixels = im.crop(box).tobytes()
        out.append(Glyph(code, width, shift + left, gdi.ascent + top, right - left, bottom - top,
                         pixels, left, top))
    return out


# ---------------------------------------------------------------------------------------------
# Atlas
# ---------------------------------------------------------------------------------------------
def _round_up(n, a):
    return (n + a - 1) // a * a


def pack_cells(cells, align, max_size=MAX_ATLAS):
    """Shelf-pack (code, cell_w, cell_h) cells, every size a multiple of ``align``.

    Deterministic: cells sorted by (height desc, width desc, code); the narrowest power-of-two
    atlas width in {128..max_size} with the smallest power-of-two area wins. Returns
    ({code: (x, y)}, atlas_w, atlas_h) or None when nothing up to ``max_size`` square fits.
    """
    order = sorted(cells, key=lambda c: (-c[2], -c[1], c[0]))
    best = None
    width = 128
    while width <= max_size:
        if all(c[1] <= width for c in order):
            pos, x, y, row = {}, 0, 0, 0
            for code, cw, ch in order:
                if x + cw > width:
                    x, y = 0, y + row
                    row = 0
                pos[code] = (x, y)
                x += cw
                row = max(row, ch)
            height = resize.next_pot(max(1, y + row))
            if height <= max_size and (best is None or width * height < best[1] * best[2]):
                best = (pos, width, height)
        width *= 2
    return best


def build_atlas(glyphs, bleed_levels, pad):
    """Place the glyph bitmaps. With ``bleed_levels`` M > 0 every cell is a multiple of 2^M in
    size and position and holds the ink at a 2^M margin on every side; ``pad`` is the margin
    otherwise. Returns (placement {code: (x, y)}, w, h, M) where (x, y) is the ink's corner."""
    inked = [g for g in glyphs if g.w and g.h]
    if not inked:
        raise FontError('font has no inked glyph')
    for m in range(bleed_levels, -1, -1):
        align = 1 << m
        margin = align if bleed_levels else pad
        cells = [(g.code, _round_up(g.w + 2 * margin, align), _round_up(g.h + 2 * margin, align))
                 for g in inked]
        packed = pack_cells(cells, align)
        if packed:
            pos, w, h = packed
            return {c: (x + margin, y + margin) for c, (x, y) in pos.items()}, w, h, \
                (m if bleed_levels else 0)
    raise FontError(f'glyphs do not fit a {MAX_ATLAS}x{MAX_ATLAS} atlas')


def compose(glyphs, placement, w, h):
    """Level 0 of the atlas (A8, row-major, top row first)."""
    atlas = bytearray(w * h)
    for g in glyphs:
        if not (g.w and g.h):
            continue
        x, y = placement[g.code]
        for row in range(g.h):
            atlas[(y + row) * w + x:(y + row) * w + x + g.w] = g.pixels[row * g.w:(row + 1) * g.w]
    return bytes(atlas)


def mip_chain(level0, w, h):
    """Full chain down to 1x1, the way Blitz builds mips (``ddutil.cpp:155-235``): the floor of
    the mean of the 2x2 stored values (same rule as the textures, ``resize.py``)."""
    levels = [(level0, w, h)]
    while w > 1 or h > 1:
        if w == 1 or h == 1:
            level0 = resize._pairs_plane(level0, 0)
        else:
            level0 = resize._halve_plane(level0, w, h, 0)
        w, h = max(1, w // 2), max(1, h // 2)
        levels.append((level0, w, h))
    return levels


# ---------------------------------------------------------------------------------------------
# Entry
# ---------------------------------------------------------------------------------------------
_HEADER = struct.Struct('<BBBBHHHHhhhhhHHHHHIIII')      # 48 bytes
_GLYPH = struct.Struct('<HHHHHhhH')                       # 16 bytes
assert _HEADER.size == HEADER_SIZE and _GLYPH.size == GLYPH_SIZE
FLAG_ANTIALIASED = 1


def build_entry(gdi, glyphs, placement, atlas_w, atlas_h, levels, bleed, aliased):
    """Serialise the entry (layout: docs/ASSETS.md "Fonts")."""
    glyphs = sorted(glyphs, key=lambda g: g.code)
    glyph_off = HEADER_SIZE
    atlas_off = _round_up(glyph_off + GLYPH_SIZE * len(glyphs), 16)
    atlas = b''.join(lv[0] for lv in levels)
    head = _HEADER.pack(
        ENTRY_VERSION, 0 if aliased else FLAG_ANTIALIASED, len(levels), bleed, atlas_w, atlas_h,
        len(glyphs), gdi.ppem, gdi.height, gdi.ascent, gdi.descent, gdi.internal_leading,
        gdi.external_leading, DEFAULT_CHAR, glyphs[0].code, glyphs[-1].code, GLYPH_SIZE, 0,
        glyph_off, atlas_off, len(atlas), 0)
    body = bytearray()
    for g in glyphs:
        x, y = placement.get(g.code, (0, 0))
        body += _GLYPH.pack(g.code, x, y, g.w, g.h, g.xoff, g.yoff, g.advance)
    return bytes(head + body + b'\0' * (atlas_off - HEADER_SIZE - len(body)) + atlas)


def convert(font_bytes, size, key, chars):
    """Convert one font at one ``LoadFont`` height. Returns a dict: data, meta (atlas w, h) and
    the numbers the manifest records."""
    face = ttf.TTF(font_bytes)
    gdi = ttf.gdi_font(face, size)
    codes = [ord(c) for c in chars]
    missing = [chr(c) for c in codes if c not in ALL_ICON_CODES and not face.has_char(c)]
    if missing:
        raise FontError(f'{key}: the font has no glyph for {missing!r}')
    aliased = ALIASED[key]
    glyphs = rasterise(font_bytes, gdi, codes, aliased, menu_style=key in PORT_FONTS)
    mips = aliased                            # the sign font: mip chain; Liberation Mono: none
    # DEVIATION(D-131): the sign font's atlas is free of neighbour bleed to mip level 3 only.
    placement, w, h, bleed = build_atlas(glyphs, BLEED_FREE_LEVELS if mips else 0, 1)
    level0 = compose(glyphs, placement, w, h)
    levels = mip_chain(level0, w, h) if mips else [(level0, w, h)]
    data = build_entry(gdi, glyphs, placement, w, h, levels, bleed, aliased)
    beyond = [g for g in glyphs if g.w and (g.xoff < 0 or g.xoff + g.w > g.advance or g.yoff < 0
                                           or g.yoff + g.h > gdi.height)]
    return {'data': data, 'width': w, 'height': h,
            'stats': {'load_height': size, 'ppem': gdi.ppem, 'cell_height': gdi.height,
                      'ascent': gdi.ascent, 'descent': gdi.descent,
                      'internal_leading': gdi.internal_leading,
                      'external_leading': gdi.external_leading,
                      'vertical_metrics_from': gdi.vertical_source,
                      'glyphs': len(glyphs), 'chars': ranges(codes),
                      'atlas_width': w, 'atlas_height': h, 'mips': len(levels),
                      'bleed_free_mips': bleed, 'antialiased': not aliased,
                      'max_advance': max(g.advance for g in glyphs),
                      'ink_beyond_blitz_cell': len(beyond),
                      'widened_by_negative_bearing':
                          sum(1 for c in codes
                              if c not in ALL_ICON_CODES and gdi.blitz_width(c)[0] != gdi.advance(c))}}


def entry_path(key, size):
    """Packed name: ``gfx/pretext.ttf.f128`` (normalised font path, ``.f``, LoadFont height)."""
    return f'{key}.f{size}'


def convert_file(job):
    """Picklable job: (source path, key, [(size, chars)]) -> [result dict per size]."""
    source, key, wanted = job
    data = Path(source).read_bytes()
    out = []
    for size, chars in wanted:
        r = convert(data, size, key, chars)
        r['path'] = entry_path(key, size)
        r['size'] = size
        out.append(r)
    return out
