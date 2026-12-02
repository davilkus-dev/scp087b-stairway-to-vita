"""Test-only independent reader and renderer for ``font`` pack entries (docs/ASSETS.md, "Fonts").

It shares no code with ``tools/assets/fonts.py``: the layout is written out again here from the
documentation, so a wrong offset or size in the writer shows up as a failure. It checks what the
engine will rely on (header, sizes, alignment, rectangles, mip chain) and implements the text
rules the engine will use (``gxFont::getWidth``, ``bbText``, ``gxFont::render``) so that tests
can draw a string the way the game will.
"""
import struct
from collections import namedtuple

HEADER_SIZE, GLYPH_SIZE = 48, 16
Glyph = namedtuple('Glyph', 'code x y w h xoff yoff advance')


class FontFormatError(ValueError):
    pass


class Font:
    """A decoded entry. ``levels[k]`` = (bytes, w, h)."""

    def __init__(self, head, glyphs, levels):
        self.__dict__.update(head)
        self.glyphs = glyphs
        self.levels = levels

    def glyph(self, ch):
        """gxFont::charWidth and ::render use the default character for anything the font does
        not have (gxfont.cpp:22-25, 41-43, 63-64)."""
        code = ord(ch) if isinstance(ch, str) else ch
        return self.glyphs.get(code) or self.glyphs[self.default_char]

    def string_width(self, s):
        """``StringWidth`` (bbgraphics.cpp:635, gxfont.cpp:59-67)."""
        return sum(self.glyph(c).advance for c in s)

    def font_height(self):
        """``FontHeight`` / ``StringHeight`` (bbgraphics.cpp:631, 640)."""
        return self.cell_height


def text_origin(font_width, font_height, x, y, centre_x, centre_y):
    """Where ``Text(x, y, s, centre_x, centre_y)`` puts the top-left of the string
    (``bbText``, bbgraphics.cpp:596-601): C++ ``int`` division, which truncates; the widths are
    never negative, so it is a floor."""
    if centre_x:
        x -= font_width // 2
    if centre_y:
        y -= font_height // 2
    return x, y


def layout(font, s, x, y, centre_x=False, centre_y=False):
    """List of (character, destination x, destination y of the glyph's ink corner, glyph) for
    ``Text``: the pen starts at the origin above and advances by each glyph's advance
    (``gxFont::render``, gxfont.cpp:38-46); the ink sits at pen + xoff, line top + yoff."""
    pen, top = text_origin(font.string_width(s), font.cell_height, x, y, centre_x, centre_y)
    out = []
    for ch in s:
        g = font.glyph(ch)
        out.append((ch, pen + g.xoff, top + g.yoff, g))
        pen += g.advance
    return out


def render(font, s, x, y, centre_x, centre_y, width, height, level=0):
    """Draw ``s`` into a ``width`` x ``height`` A8 canvas (bytearray, 0 = nothing) as the engine
    will: one quad per glyph from the atlas, coverage kept (max where quads overlap). Returns the
    canvas and the bounding box (x0, y0, x1, y1) of the inked pixels (None if none)."""
    data, aw, _ = font.levels[level]
    canvas = bytearray(width * height)
    x0 = y0 = 10 ** 9
    x1 = y1 = -10 ** 9
    for _, dx, dy, g in layout(font, s, x, y, centre_x, centre_y):
        for row in range(g.h):
            for col in range(g.w):
                v = data[(g.y + row) * aw + g.x + col]
                px, py = dx + col, dy + row
                if v and 0 <= px < width and 0 <= py < height:
                    canvas[py * width + px] = max(canvas[py * width + px], v)
                    x0, y0, x1, y1 = min(x0, px), min(y0, py), max(x1, px + 1), max(y1, py + 1)
    return canvas, ((x0, y0, x1, y1) if x1 > x0 else None)


def mip_count(w, h):
    n = 1
    while w > 1 or h > 1:
        w, h = max(1, w // 2), max(1, h // 2)
        n += 1
    return n


def read_entry(blob, toc_meta=None):
    """Decode and check one font entry. ``toc_meta`` = (meta0, meta1) from the pack TOC (atlas
    width and height). Raises FontFormatError on anything the engine could not rely on."""
    def fail(msg):
        raise FontFormatError(msg)
    if len(blob) < HEADER_SIZE:
        fail('shorter than the header')
    (version, flags, mips, bleed, atlas_w, atlas_h, count, ppem, cell, ascent, descent, internal,
     external, default_char, first, last, rec_size, reserved0, glyph_off, atlas_off, atlas_size,
     reserved1) = struct.unpack_from('<BBBBHHHHhhhhhHHHHHIIII', blob, 0)
    if version != 1:
        fail(f'version {version}')
    if flags & ~1:
        fail(f'unknown flags {flags:#x}')
    if rec_size != GLYPH_SIZE or reserved0 or reserved1:
        fail('record size or reserved fields')
    if glyph_off != HEADER_SIZE:
        fail('glyph table position')
    if atlas_off % 16 or atlas_off < glyph_off + GLYPH_SIZE * count or atlas_off - (
            glyph_off + GLYPH_SIZE * count) >= 16:
        fail('atlas position or alignment')
    for n, label in ((atlas_w, 'width'), (atlas_h, 'height')):
        if n < 1 or n > 1024 or n & (n - 1):
            fail(f'atlas {label} {n} is not a power of two up to 1024')
    if toc_meta is not None and tuple(toc_meta) != (atlas_w, atlas_h):
        fail(f'TOC meta {toc_meta} != atlas size')
    if mips not in (1, mip_count(atlas_w, atlas_h)):
        fail(f'mip count {mips} is neither 1 nor the full chain')
    sizes, w, h = [], atlas_w, atlas_h
    for _ in range(mips):
        sizes.append((w, h))
        w, h = max(1, w // 2), max(1, h // 2)
    if atlas_size != sum(a * b for a, b in sizes) or atlas_off + atlas_size != len(blob):
        fail('atlas size or entry size')
    if ascent <= 0 or descent < 0 or cell != ascent + descent or internal != cell - ppem:
        fail('vertical metrics are not consistent (height = ascent + descent, leading)')
    if bleed and not (mips > 1 and bleed < mips):
        fail('bleed-free levels without mips')
    glyphs, prev = {}, -1
    for i in range(count):
        g = Glyph(*struct.unpack_from('<HHHHHhhH', blob, glyph_off + GLYPH_SIZE * i))
        if g.code <= prev:
            fail(f'glyph codes not strictly increasing at {g.code}')
        prev = g.code
        if (g.w == 0) != (g.h == 0):
            fail(f'glyph {g.code}: one empty side')
        if g.w == 0 and (g.x, g.y) != (0, 0):
            fail(f'empty glyph {g.code} has a position')
        if g.x + g.w > atlas_w or g.y + g.h > atlas_h:
            fail(f'glyph {g.code} leaves the atlas')
        if g.h and (g.yoff < 0 or g.yoff + g.h > cell):
            fail(f'glyph {g.code} leaves the line vertically')
        if g.advance == 0 or g.advance > 255:
            fail(f'glyph {g.code} advance {g.advance}')
        glyphs[g.code] = g
    if count == 0 or (first, last) != (min(glyphs), max(glyphs)) or default_char not in glyphs:
        fail('first/last/default character')
    levels, pos = [], atlas_off
    for lw, lh in sizes:
        levels.append((blob[pos:pos + lw * lh], lw, lh))
        pos += lw * lh
    head = dict(version=version, antialiased=bool(flags & 1), mips=mips, bleed_free_mips=bleed,
                atlas_w=atlas_w, atlas_h=atlas_h, ppem=ppem, cell_height=cell, ascent=ascent,
                descent=descent, internal_leading=internal, external_leading=external,
                default_char=default_char, first_char=first, last_char=last, glyph_count=count,
                atlas_offset=atlas_off, atlas_size=atlas_size)
    return Font(head, glyphs, levels)
