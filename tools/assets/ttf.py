"""Minimal TrueType table reader and the GDI font metrics the font converter needs (D-103).

Standard library only. Pillow rasterises the glyph bitmaps (D-121); everything that decides where
text lands is computed here from the font's own tables, the way GDI does, because Blitz3D takes
its font metrics from GDI (``gxgraphics.cpp:233-359``, see docs/ASSETS.md "Fonts").

What GDI does with a TrueType font at ``CreateFont(height > 0, ...)`` and what this module
reproduces (the source of each step is in docs/ASSETS.md; steps 2 and 4 are the part that could
not be checked against a real Windows here and are marked ASSUMPTION there):

1. ``height > 0`` is a *cell height*: the font mapper looks for the em size (ppem) whose cell
   (ascent + descent) is the requested height.
2. Ascent and descent at a ppem come from the ``VDMX`` table when it has a record for that ppem,
   else from ``OS/2 usWinAscent`` / ``usWinDescent`` scaled and rounded up to whole pixels.
3. ``tmHeight = ascent + descent`` is what Blitz's ``FontHeight()`` returns (``gxfont.cpp:55``).
   ``tmInternalLeading = tmHeight - ppem``.
4. Advances: the ``hdmx`` table when it has a record for that ppem, else the ``hmtx`` advance
   scaled linearly and rounded to nearest (halves up). Pretext's ``LTSH`` table says its glyphs
   scale linearly from ppem 25 up, so at ppem 100 the linear rule is the hinted result.
5. ABC widths: A = floor(xMin scaled), B = ceil(xMax scaled) - A, C = advance - A - B, which is
   what ``GetCharABCWidths`` reports for an outline font.
"""
import struct

__all__ = ['TTF', 'TTFError', 'GdiFont', 'gdi_font']


class TTFError(ValueError):
    pass


def _ceil_div(a, b):
    return -((-a) // b)


class TTF:
    """Tables of a TrueType (``glyf``) font file, read-only."""

    def __init__(self, data):
        data = bytes(data)
        if len(data) < 12 or data[:4] not in (b'\x00\x01\x00\x00', b'true'):
            raise TTFError('not a TrueType (glyf) font file')
        count = struct.unpack_from('>H', data, 4)[0]
        self.data = data
        self.tables = {}
        for i in range(count):
            tag, _, off, ln = struct.unpack_from('>4sIII', data, 12 + 16 * i)
            if off + ln > len(data):
                raise TTFError(f'table {tag!r} lies outside the file')
            self.tables[tag.decode('latin-1')] = (off, ln)
        for need in ('head', 'hhea', 'maxp', 'hmtx', 'cmap', 'loca', 'glyf', 'OS/2'):
            if need not in self.tables:
                raise TTFError(f'font has no {need} table')
        head = self.table('head')
        self.units_per_em = struct.unpack_from('>H', head, 18)[0]
        self.index_to_loc = struct.unpack_from('>h', head, 50)[0]
        hhea = self.table('hhea')
        self.hhea_ascent, self.hhea_descent, self.hhea_line_gap = struct.unpack_from('>hhh', hhea, 4)
        self.num_hmetrics = struct.unpack_from('>H', hhea, 34)[0]
        self.num_glyphs = struct.unpack_from('>H', self.table('maxp'), 4)[0]
        os2 = self.table('OS/2')
        self.os2_version = struct.unpack_from('>H', os2, 0)[0]
        self.typo_line_gap = struct.unpack_from('>h', os2, 72)[0]
        self.win_ascent, self.win_descent = struct.unpack_from('>HH', os2, 74)
        self.first_char, self.last_char = struct.unpack_from('>HH', os2, 64)
        if not self.units_per_em or not (self.win_ascent + self.win_descent):
            raise TTFError('font has no usable unitsPerEm / usWin metrics')
        self._cmap = self._read_cmap()
        self._vdmx = self._read_vdmx() if 'VDMX' in self.tables else {}
        self._hdmx = self._read_hdmx() if 'hdmx' in self.tables else {}
        self._ltsh = list(self.table('LTSH')[4:]) if 'LTSH' in self.tables else []
        self._loca = self._read_loca()

    def table(self, tag):
        off, ln = self.tables[tag]
        return self.data[off:off + ln]

    # -- cmap -------------------------------------------------------------------------------
    def _read_cmap(self):
        cm = self.table('cmap')
        n = struct.unpack_from('>H', cm, 2)[0]
        subs = [struct.unpack_from('>HHI', cm, 4 + 8 * i) for i in range(n)]
        # Unicode BMP: platform 3 encoding 1 (Windows), or platform 0. Windows picks (3, 1).
        pick = [s for s in subs if (s[0], s[1]) == (3, 1)] or [s for s in subs if s[0] == 0]
        if not pick:
            raise TTFError('font has no Unicode cmap')
        off = pick[0][2]
        fmt = struct.unpack_from('>H', cm, off)[0]
        if fmt != 4:
            raise TTFError(f'cmap format {fmt} not supported (the game fonts use format 4)')
        segx2 = struct.unpack_from('>H', cm, off + 6)[0]
        seg = segx2 // 2
        ends = struct.unpack_from(f'>{seg}H', cm, off + 14)
        starts = struct.unpack_from(f'>{seg}H', cm, off + 16 + segx2)
        deltas = struct.unpack_from(f'>{seg}h', cm, off + 16 + 2 * segx2)
        ro_pos = off + 16 + 3 * segx2
        ranges = struct.unpack_from(f'>{seg}H', cm, ro_pos)
        out = {}
        for i in range(seg):
            for c in range(starts[i], ends[i] + 1):
                if c == 0xFFFF:
                    continue
                if ranges[i] == 0:
                    g = (c + deltas[i]) & 0xFFFF
                else:
                    p = ro_pos + 2 * i + ranges[i] + 2 * (c - starts[i])
                    g = struct.unpack_from('>H', cm, p)[0]
                    if g:
                        g = (g + deltas[i]) & 0xFFFF
                if g:
                    out[c] = g
        return out

    def glyph_index(self, code):
        """Glyph id for a Unicode code point (0 = the font has no glyph)."""
        return self._cmap.get(code, 0)

    def has_char(self, code):
        return code in self._cmap

    # -- hmtx / glyf ------------------------------------------------------------------------
    def advance_units(self, gid):
        hm = self.table('hmtx')
        i = min(gid, self.num_hmetrics - 1)
        return struct.unpack_from('>H', hm, 4 * i)[0]

    def _read_loca(self):
        loca = self.table('loca')
        if self.index_to_loc == 0:
            return [2 * v for v in struct.unpack(f'>{len(loca) // 2}H', loca)]
        return list(struct.unpack(f'>{len(loca) // 4}I', loca))

    def glyph_bounds(self, gid):
        """(xMin, yMin, xMax, yMax) in font units from the glyph header, None for an empty glyph."""
        a, b = self._loca[gid], self._loca[gid + 1]
        if b <= a:
            return None
        off = self.tables['glyf'][0] + a
        return struct.unpack_from('>hhhh', self.data, off + 2)

    # -- VDMX / hdmx / LTSH -------------------------------------------------------------------
    def _read_vdmx(self):
        """{ppem: (yMax, yMin)} of the ratio group that matches square pixels (GDI at 96 dpi)."""
        v = self.table('VDMX')
        _, n_recs, n_ratios = struct.unpack_from('>HHH', v, 0)
        chosen = None
        for i in range(n_ratios):
            _charset, x_ratio, y_start, y_end = struct.unpack_from('>BBBB', v, 6 + 4 * i)
            off = struct.unpack_from('>H', v, 6 + 4 * n_ratios + 2 * i)[0]
            if x_ratio == 0 and y_start == 0 and y_end == 0:      # default record
                chosen = chosen if chosen is not None else off
                continue
            if y_end == 0:
                y_end = y_start
            # the device aspect ratio is 1:1: x_ratio * 1 must lie in [y_start, y_end]
            if y_start <= x_ratio <= y_end:
                chosen = off
                break
        if chosen is None:
            return {}
        recs = struct.unpack_from('>H', v, chosen)[0]
        out = {}
        for i in range(recs):
            ppem, ymax, ymin = struct.unpack_from('>Hhh', v, chosen + 4 + 6 * i)
            out[ppem] = (ymax, ymin)
        return out

    def _read_hdmx(self):
        h = self.table('hdmx')
        _, n_rec, size = struct.unpack_from('>HhI', h, 0)
        out = {}
        for i in range(n_rec):
            rec = h[8 + i * size:8 + (i + 1) * size]
            out[rec[0]] = list(rec[2:2 + self.num_glyphs])
        return out

    def hdmx_ppems(self):
        return sorted(self._hdmx)

    def vdmx_ppems(self):
        return sorted(self._vdmx)

    def ltsh_linear_from(self):
        """Largest linear threshold in the LTSH table (0 when the table is absent)."""
        return max(self._ltsh) if self._ltsh else 0


class GdiFont:
    """What GDI reports for one font at one em size (see the module docstring)."""

    def __init__(self, ttf, requested_height, ppem, ascent, descent, source):
        self.ttf = ttf
        self.requested_height = requested_height
        self.ppem = ppem
        self.ascent, self.descent = ascent, descent
        self.height = ascent + descent                  # tmHeight == Blitz FontHeight()
        self.internal_leading = self.height - ppem      # tmInternalLeading
        # tmExternalLeading: Blitz never reads it; hhea.lineGap is what the OS reports.
        self.external_leading = max(0, ttf.hhea_line_gap)
        self.vertical_source = source                   # 'VDMX' or 'win metrics'

    def advance(self, code):
        """GDI advance of one character in pixels (``GetTextExtentPoint32``)."""
        t = self.ttf
        gid = t.glyph_index(code)
        hd = t._hdmx.get(self.ppem)
        if hd is not None:
            return hd[gid]
        a = t.advance_units(gid)
        return (a * self.ppem + t.units_per_em // 2) // t.units_per_em

    def abc(self, code):
        """(A, B, C) of ``GetCharABCWidths``: left bearing, black width, right bearing."""
        t = self.ttf
        gid = t.glyph_index(code)
        adv = self.advance(code)
        bounds = t.glyph_bounds(gid)
        if bounds is None:
            return 0, 0, adv
        xmin, _, xmax, _ = bounds
        left = (xmin * self.ppem) // t.units_per_em                     # floor
        right = _ceil_div(xmax * self.ppem, t.units_per_em)             # ceil
        return left, right - left, adv - right

    def blitz_width(self, code):
        """(width, shift) of one character in Blitz's font strip: the width Blitz stores and uses
        as its advance, and how far the glyph is drawn to the right inside its cell
        (``gxgraphics.cpp:290-310``, ``:331``)."""
        a, _, c = self.abc(code)
        w, shift = self.advance(code), 0
        if a < 0:
            shift = -a
            w += shift
        if c < 0:
            w += -c
        return w, shift


def _cell_at(ttf, ppem):
    """(ascent, descent, source) at one ppem."""
    rec = ttf._vdmx.get(ppem)
    if rec is not None:
        return rec[0], -rec[1], 'VDMX'
    up = ttf.units_per_em
    return (_ceil_div(ttf.win_ascent * ppem, up), _ceil_div(ttf.win_descent * ppem, up),
            'win metrics')


def gdi_font(ttf, height):
    """The font GDI makes for ``CreateFont(height, ...)`` with ``height > 0`` (cell height).

    The mapper's choice is the largest ppem whose cell height does not exceed ``height``; the
    converter requires it to be equal (both game fonts reach their height exactly), because a
    font that cannot would need a rule the repository cannot show (D-015: no guessing).
    """
    if height <= 0:
        raise TTFError('LoadFont heights <= 0 (em height) are not used by the game')
    best = None
    for ppem in range(1, 4 * height + 1):
        a, d, src = _cell_at(ttf, ppem)
        if a + d <= height:
            best = (ppem, a, d, src)
    if best is None or best[1] + best[2] != height:
        raise TTFError(f'no em size gives a GDI cell height of exactly {height}')
    return GdiFont(ttf, height, *best)
