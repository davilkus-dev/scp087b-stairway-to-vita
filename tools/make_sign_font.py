"""Draws the port's sign font "Stairwell Type" and writes it as a TrueType file (D-193).

    python3 tools/make_sign_font.py            # writes tools/font_sources/stairwell_type/StairwellType.ttf

Every letter is a skeleton of our own, written below as numbers: pen strokes (x, y, pen radius), nothing is read from another
font. The script then melts it: the pen wobbles, the ink is blurred and cut at a threshold (corners go soft, crotches fill up),
the outline drifts with a slow noise, and gaps and bites, also numbers per letter, break the strokes. The noise has a
fixed seed, so the same script always writes the same bytes. Python standard library only.

What the font shares with the one it replaces is its metrics table (advance widths, side overhangs, ascent, descent, em),
so that every text of the game sits where it did (docs/DECISIONS.md D-193).

Units: 1000 per em, y up, 0 is the baseline. A skeleton's x is a percentage of the glyph's ink width (0 and 100 lie INSET units
inside its edges), so a letter can be drawn without knowing how wide it will be.
"""
import argparse
import math
import random
import struct
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'tools/font_sources/stairwell_type/StairwellType.ttf'
FAMILY = 'Stairwell Type'
VERSION = '1.000'
COPYRIGHT = 'Copyright 2026 Davilkus Games.'
LICENCE = ('This Font Software is licensed under the SIL Open Font License, Version 1.1. '
           'This license is available with a FAQ at: https://openfontlicense.org')
LICENCE_URL = 'https://openfontlicense.org'
SEED = 87

EM, WIN_ASCENT, WIN_DESCENT = 1000, 1034, 233
CAP, XH = 812, 660            # tops of the capitals (and figures) and of the small letters
FOOT = -28                    # the ink stands this far below the baseline
INSET = 60
CONTRAST, THINNING = 1.35, 1.12  # how much thicker than the pen radius 70 the thick strokes get, how much thinner the thin ones
CELL = 5                      # units per cell of the drawing grid
LEFT, BOTTOM, TOP = -200, -330, 1080

# character: (advance width in units, pixels the ink hangs over the left edge, over the right edge, at 100 pixels per em).
# 0 = it does not hang over; the figures 1-9 choose their own place inside the advance (FIGURES).
METRICS = {' ': (381, 0, 0)}
for _item in (
        '!:263,2,2 ":260,1,1 #:300,3,0 $:306,7,2 %:526,1,0 &:464,0,2 \':155,1,0 (:129,4,4 ):168,4,0 *:250,1,0 '
        '+:284,1,5 ,:162,3,1 -:376,2,6 .:140,3,0 /:291,4,2 0:855,2,1 1:855,0,0 2:855,0,0 3:855,0,0 4:855,0,0 5:855,0,0 '
        '6:855,0,0 7:855,0,0 8:855,0,0 9:855,0,0 ::166,3,4 ;:187,3,5 <:340,1,0 =:333,1,0 >:348,0,0 ?:365,1,2 @:389,4,4 '
        'A:612,3,1 B:611,4,5 C:601,3,5 D:628,3,2 E:615,3,1 F:533,3,5 G:604,5,7 H:707,3,0 I:499,3,0 J:530,3,5 K:684,3,2 '
        'L:526,3,5 M:664,3,6 N:674,3,6 O:779,3,0 P:664,3,3 Q:571,2,0 R:783,3,0 S:620,3,8 T:626,3,3 U:654,3,0 V:761,2,2 '
        'W:743,3,1 X:667,3,1 Y:642,3,7 Z:578,3,3 [:175,0,3 \\:249,6,1 ]:174,3,0 ^:269,0,5 _:263,3,5 `:124,1,4 a:754,3,1 '
        'b:585,3,4 c:604,3,2 d:626,2,2 e:627,3,2 f:544,3,7 g:622,5,6 h:653,3,4 i:380,3,1 j:518,3,0 k:673,4,8 l:503,3,2 '
        'm:727,3,0 n:761,3,4 o:590,6,4 p:590,3,3 q:555,3,0 r:702,3,4 s:634,4,3 t:544,3,4 u:672,3,3 v:804,3,4 w:806,3,4 '
        'x:712,3,1 y:665,3,1 z:723,3,2 {:171,2,12 |:145,0,0 }:158,10,5 ~:358,0,0').split(' '):
    METRICS[_item[0]] = tuple(int(v) for v in _item[2:].split(','))

# our own left and right edge of the ink of the figures that do not hang over
FIGURES = {'1': (190, 660), '2': (95, 745), '3': (110, 735), '4': (85, 765), '5': (105, 740), '6': (100, 755), '7': (90, 760),
           '8': (95, 760), '9': (95, 750)}


# ---------------------------------------------------------------------------------------------
# Pen strokes
# ---------------------------------------------------------------------------------------------
def line(*points):
    """A straight-segment stroke through (x %, y, radius)."""
    return ('line', points)


def curve(*points):
    """A smooth stroke (Catmull-Rom) through (x %, y, radius)."""
    return ('curve', points)


def stem(x, y0, y1, foot=92, waist=80, head=90, lean=0.0):
    """A bone: thick at both ends, thinner in the middle."""
    return curve((x, y0, foot), (x + lean * 0.3, y0 + (y1 - y0) * 0.3, waist + 3), (x + lean * 0.62, y0 + (y1 - y0) * 0.62, waist),
                 (x + lean, y1, head))


def slab(x0, x1, y, r0=48, r1=48, sag=0):
    return curve((x0, y, r0), ((x0 + x1) / 2, y + sag, (r0 + r1) / 2 - 2), (x1, y, r1))


def gap(x0, y0, x1, y1, wide=100, narrow=44):
    """A cut that breaks a stroke: a wedge from outside (x0, y0) to its narrow end (x1, y1)."""
    return ('line', ((x0, y0, wide), (x1, y1, narrow)))


def bite(x, y, r):
    return ('line', ((x, y, r), (x + 2, y - r * 0.6, r * 0.8)))


def arc(cx, cy, rx, ry, a0, a1, *radii):
    """Part of an ellipse from angle a0 to a1 (degrees, 0 = right, 90 = up); the pen radius runs through ``radii``."""
    steps = max(8, int(abs(a1 - a0) / 9))
    points = []
    for i in range(steps + 1):
        f = i / steps
        a = math.radians(a0 + (a1 - a0) * f)
        k = f * (len(radii) - 1)
        j = min(int(k), max(0, len(radii) - 2))
        r = radii[0] if len(radii) == 1 else radii[j] + (radii[j + 1] - radii[j]) * (k - j)
        points.append((cx + rx * math.cos(a), cy + ry * math.sin(a), r))
    return ('line', points)


# ---------------------------------------------------------------------------------------------
# The letters: name: (strokes, knife cuts, options). A cut is a stroke that takes ink away, after the melting, so its edges stay sharp.
# options: top, foot (edges of the ink), melt (blur), wave (outline drift), jag (torn edge)
# ---------------------------------------------------------------------------------------------
GLYPHS = {}


def glyph(name, strokes, cuts=(), **options):
    GLYPHS[name] = (strokes, cuts, options)


# -- capitals ---------------------------------------------------------------------------------
glyph('A', [curve((11, 40, 64), (24, 300, 60), (46, 750, 60)), curve((88, 40, 76), (75, 330, 74), (54, 740, 72)),
            line((26, 220, 48), (78, 220, 50)), slab(0, 28, 26), slab(68, 100, 26), slab(30, 52, 765, 40, 44)], [bite(-2, 330, 40)])
glyph('B', [stem(23, 40, 750, 92, 84, 88), slab(0, 40, 765, 42, 46), slab(0, 40, 28, 42, 46),
            arc(45, 575, 38, 182, 90, -90, 50, 88, 46), arc(45, 215, 48, 185, 90, -90, 46, 98, 52)],
      [gap(108, 366, 74, 420, 68, 25)])
glyph('C', [arc(52, 392, 48, 355, 62, 322, 48, 60, 96, 98, 66, 40), curve((88, 760, 50), (87, 560, 40))],
      [gap(16, 890, 40, 620)])
glyph('D', [stem(19, 40, 750, 84, 72, 86), slab(0, 40, 765, 46, 52), slab(0, 44, 28, 48, 52),
            arc(44, 395, 54, 352, 90, -90, 46, 56, 88, 62, 48)],
      [gap(84, 910, 60, 610, 62, 30), gap(100, -60, 66, 190, 62, 34)])
glyph('E', [stem(23, 40, 750, 92, 82, 88), line((0, 768, 40), (92, 762, 50)), line((0, 28, 42), (94, 30, 52)),
            line((94, 760, 46), (90, 610, 34)), line((97, 30, 52), (94, 190, 38)), line((30, 402, 52), (66, 402, 54)),
            line((66, 318, 30), (66, 486, 34))], [gap(62, 900, 54, 640, 60, 30)])
glyph('F', [stem(26, 40, 750, 92, 80, 88), line((0, 768, 42), (95, 762, 50)), slab(0, 60, 28, 46, 44),
            line((95, 760, 48), (92, 590, 32)), line((30, 392, 42), (68, 392, 44)), line((69, 300, 32), (68, 480, 34))],
      [bite(2, 250, 44)])
glyph('G', [arc(50, 392, 47, 352, 60, 300, 50, 64, 98, 98, 64, 50), curve((85, 765, 48), (85, 590, 38)),
            curve((82, 30, 70), (82, 180, 72), (82, 300, 66)), line((54, 318, 40), (100, 318, 44))],
      [gap(-8, 130, 36, 268)])
glyph('H', [stem(20, 40, 750, 84, 72, 82), stem(80, 40, 750, 86, 74, 84), line((22, 395, 46), (80, 400, 50)),
            slab(0, 38, 766, 42), slab(62, 100, 766, 42), slab(0, 38, 28, 42), slab(62, 100, 28, 42)],
      [bite(-6, 240, 48), bite(50, 470, 34)])
glyph('I', [stem(50, 40, 750, 98, 82, 96), slab(4, 96, 764, 48, 42), slab(0, 100, 28, 46, 52)], [bite(98, 250, 34)])
glyph('J', [curve((70, 750, 84), (70, 480, 76), (69, 260, 80), (56, 80, 62), (30, 34, 62), (6, 130, 72)), slab(38, 100, 764, 44),
            line((5, 190, 66), (4, 235, 60))], [gap(18, -110, 44, 150, 70, 26)])
glyph('K', [stem(21, 40, 750, 88, 78, 86), slab(0, 40, 766, 42), slab(0, 40, 28, 42), curve((84, 740, 60), (62, 560, 48), (34, 380, 44)),
            curve((44, 440, 52), (66, 260, 78), (86, 50, 74)), slab(66, 100, 766, 42), slab(70, 100, 28, 44)],
      [gap(100, 470, 50, 560, 50, 26)])
glyph('L', [stem(28, 40, 750, 92, 80, 88), slab(0, 58, 766, 44), line((2, 28, 44), (92, 34, 66)), line((95, 50, 66), (93, 270, 50))],
      [gap(74, -100, 58, 130, 60, 26)])
glyph('M', [stem(16, 40, 745, 74, 62, 66), stem(84, 40, 745, 80, 70, 72), curve((14, 750, 66), (32, 520, 62), (50, 300, 54)),
            curve((86, 750, 60), (68, 540, 52), (50, 300, 54)), slab(0, 32, 28, 42), slab(68, 100, 28, 42), slab(0, 20, 768, 42),
            slab(80, 100, 768, 42)], [bite(108, 300, 40)])
glyph('N', [stem(18, 40, 745, 72, 60, 70), stem(82, 60, 750, 60, 62, 70), curve((16, 740, 76), (46, 420, 78), (80, 70, 74)),
            slab(0, 36, 28, 44), slab(64, 100, 768, 44), slab(0, 24, 768, 42)], [gap(122, 240, 74, 330, 60, 36)])
glyph('O', [arc(50, 392, 47, 352, 48, 408, 14, 76, 98, 84, 14, 80, 98, 76, 14)],
      [gap(108, 850, 68, 560, 60, 24), gap(-6, -60, 34, 230, 60, 24)])
glyph('P', [stem(25, 40, 750, 92, 80, 88), slab(0, 44, 766, 44), slab(0, 58, 28, 46), arc(46, 555, 49, 205, 90, -90, 48, 92, 48)],
      [gap(56, 200, 52, 440, 68, 29)])
glyph('Q', [arc(48, 410, 45, 338, 80, 440, 56, 82, 88, 84, 58, 78, 84, 78, 56), curve((44, 200, 40), (66, 90, 74), (100, 0, 70))],
      [gap(-16, 700, 30, 580, 70, 30)])
glyph('R', [stem(22, 40, 750, 88, 78, 86), slab(0, 42, 766, 44), slab(0, 42, 28, 44), arc(44, 575, 40, 185, 90, -90, 48, 88, 46),
            curve((46, 370, 50), (66, 240, 74), (82, 50, 72)), slab(78, 100, 28, 44)], [bite(-4, 300, 44)])
glyph('S', [curve((87, 600, 44), (84, 730, 50), (50, 765, 52), (12, 660, 78), (16, 490, 82), (50, 400, 84), (86, 300, 88), (88, 120, 78),
                  (50, 28, 54), (14, 70, 54), (10, 215, 46)), line((90, 770, 40), (88, 620, 36)), line((8, 20, 40), (10, 190, 36))],
      [gap(34, 910, 52, 640, 70, 28)])
glyph('T', [stem(50, 40, 740, 92, 82, 92), line((6, 766, 50), (94, 762, 48)), line((4, 760, 48), (6, 590, 36)), line((96, 760, 46), (94, 600, 34)),
            slab(24, 78, 28, 48)], [bite(14, 420, 60)])
glyph('U', [curve((18, 750, 84), (18, 480, 74), (20, 230, 80), (34, 70, 66), (54, 34, 58), (72, 80, 58), (82, 240, 62), (82, 480, 62), (82, 750, 74)),
            slab(0, 36, 766, 42), slab(64, 100, 766, 42)], [gap(98, -50, 64, 200)])
glyph('V', [curve((16, 740, 78), (32, 400, 82), (51, 60, 74)), curve((84, 740, 62), (68, 400, 60), (51, 60, 70)), slab(0, 34, 766, 44),
            slab(66, 100, 766, 44)], [bite(100, 500, 46)])
glyph('W', [curve((12, 745, 68), (20, 380, 72), (29, 60, 64)), curve((50, 560, 48), (40, 300, 50), (30, 60, 56)),
            curve((50, 560, 48), (60, 300, 60), (70, 60, 60)), curve((88, 745, 60), (80, 380, 56), (70, 60, 58)), slab(0, 26, 766, 42),
            slab(74, 100, 766, 42)], [bite(100, 330, 40)])
glyph('X', [curve((16, 745, 74), (50, 395, 84), (85, 50, 78)), curve((84, 745, 62), (50, 395, 66), (15, 50, 66)), slab(0, 34, 766, 42),
            slab(66, 100, 766, 42), slab(0, 32, 28, 42), slab(66, 100, 28, 42)], [gap(2, 330, 54, 130, 55, 29)])
glyph('Y', [curve((15, 745, 72), (32, 560, 74), (50, 380, 82)), curve((86, 745, 60), (70, 560, 60), (50, 380, 76)), curve((50, 390, 84), (50, 200, 82), (50, 50, 92)),
            slab(0, 32, 766, 44), slab(68, 100, 766, 44), slab(24, 76, 28, 48)], [bite(-4, 560, 50)])
glyph('Z', [line((6, 762, 48), (90, 762, 52)), curve((84, 730, 64), (50, 400, 72), (14, 60, 66)), line((10, 28, 50), (92, 30, 50)),
            line((5, 760, 44), (8, 590, 36)), line((95, 40, 48), (93, 210, 38))], [gap(96, 350, 18, 500, 50, 26)])

# -- figures ----------------------------------------------------------------------------------
glyph('0', [arc(50, 392, 45, 352, 118, 478, 8, 70, 96, 78, 8, 72, 96, 74, 8)],
      [gap(16, 900, 38, 590, 74, 40), gap(86, -100, 62, 200, 74, 40)])
glyph('1', [curve((52, 50, 94), (52, 300, 82), (54, 560, 84), (52, 740, 74)), curve((50, 740, 60), (28, 660, 52), (6, 610, 46)),
            slab(0, 100, 28, 50, 50)], [bite(4, 330, 60)])
glyph('2', [curve((8, 560, 70), (16, 700, 60), (50, 765, 54), (86, 640, 84), (80, 440, 80), (44, 230, 62), (12, 60, 56)),
            line((8, 30, 52), (92, 32, 56)), line((95, 40, 48), (94, 170, 36))], [gap(28, 900, 46, 650, 86, 33)])
glyph('3', [curve((8, 640, 60), (20, 735, 52), (50, 765, 54), (84, 650, 80), (74, 480, 66), (44, 412, 46)),
            curve((44, 412, 46), (80, 340, 76), (90, 190, 92), (54, 28, 56), (16, 60, 58), (6, 170, 60))], [gap(26, -100, 30, 170, 83, 33)])
glyph('4', [curve((70, 750, 64), (72, 400, 72), (71, 50, 84)), curve((66, 760, 56), (32, 520, 50), (2, 270, 54)), line((2, 214, 52), (100, 214, 52)),
            slab(42, 96, 28, 46)], [bite(-8, 300, 34), bite(112, 180, 40)])
glyph('5', [line((16, 762, 52), (90, 764, 54)), curve((17, 760, 62), (15, 600, 58), (15, 440, 52)),
            curve((14, 432, 48), (48, 492, 52), (88, 380, 84), (88, 170, 86), (52, 28, 56), (16, 58, 58), (6, 160, 60))],
      [gap(-20, 660, 36, 560, 60, 26), gap(74, -110, 58, 110, 60, 28)])
glyph('6', [curve((86, 640, 56), (76, 740, 52), (50, 760, 54), (17, 580, 76), (9, 300, 82), (22, 90, 66), (52, 28, 56), (88, 130, 74), (90, 300, 76), (58, 446, 54), (24, 340, 40))],
      [gap(30, 900, 48, 640, 86, 33)])
glyph('7', [line((4, 756, 66), (92, 758, 66)), line((5, 750, 66), (5, 580, 48)), curve((90, 740, 66), (64, 460, 78), (48, 220, 88), (46, 50, 86))],
      [bite(96, 400, 44)])
glyph('8', [arc(50, 590, 34, 172, 90, 450, 56, 82, 52, 78, 56), arc(50, 215, 42, 186, 90, 450, 52, 94, 58, 90, 52)],
      [bite(-4, 410, 44), bite(104, 395, 36)])
glyph('9', [curve((10, 130, 56), (24, 44, 52), (50, 28, 54), (84, 210, 88), (90, 490, 96), (78, 700, 76), (48, 765, 56), (14, 650, 82), (12, 490, 82), (42, 342, 54), (76, 430, 40))],
      [gap(30, 910, 46, 650, 64, 28)])

# -- small letters ----------------------------------------------------------------------------
glyph('a', [curve((14, 520, 56), (34, 606, 48), (62, 590, 62), (74, 450, 78), (74, 200, 80), (84, 50, 72)), slab(78, 100, 26, 44),
            curve((72, 366, 46), (36, 340, 54), (13, 190, 82), (30, 46, 60), (56, 60, 52), (74, 170, 44))], [gap(-14, 340, 28, 262, 68, 29)])
glyph('b', [curve((22, 750, 76), (21, 500, 70), (21, 250, 74), (22, 50, 74)), slab(0, 26, 766, 42), slab(0, 24, 26, 40),
            arc(54, 312, 38, 290, 150, -150, 46, 58, 92, 90, 58, 46)], [bite(-4, 380, 40)])
glyph('c', [arc(52, 316, 45, 292, 58, 318, 50, 58, 92, 94, 62, 44), line((88, 600, 48), (88, 470, 42))], [gap(-12, 100, 34, 230, 86, 33)])
glyph('d', [curve((76, 750, 80), (77, 500, 74), (77, 250, 74), (80, 50, 74)), slab(56, 80, 766, 42), slab(80, 100, 26, 44),
            arc(44, 312, 38, 290, 30, 330, 46, 58, 92, 92, 58, 46)], [gap(18, 750, 40, 490, 83, 33)])
glyph('e', [curve((14, 330, 52), (86, 332, 50)), arc(50, 316, 41, 292, 0, 322, 66, 84, 52, 92, 96, 62, 40)], [gap(66, 750, 57, 500, 74, 29)])
glyph('f', [curve((40, 40, 88), (40, 330, 74), (41, 580, 74), (54, 740, 56), (78, 762, 50), (94, 690, 52)), line((2, 560, 44), (82, 560, 44)),
            slab(2, 82, 26, 46)], [bite(-2, 330, 44)])
glyph('g', [arc(42, 400, 34, 210, 0, 360, 74, 50, 80, 50, 74), line((66, 570, 42), (98, 610, 44)), curve((22, 200, 48), (24, 110, 48), (62, 80, 54), (92, -10, 66), (74, -130, 52),
            (30, -140, 52), (6, -60, 52), (22, 60, 36))], [gap(68, -260, 50, -40, 77, 29)], foot=-190)
glyph('h', [stem(22, 40, 750, 78, 70, 74), slab(0, 26, 766, 42), slab(0, 40, 26, 42), curve((26, 440, 46), (48, 600, 50), (74, 560, 74), (78, 330, 72), (78, 40, 80)),
            slab(62, 100, 26, 42)], [bite(-6, 330, 42)])
glyph('i', [curve((52, 40, 86), (52, 300, 74), (52, 540, 72)), slab(0, 54, 566, 52), slab(0, 100, 26, 52), curve((50, 790, 70), (56, 800, 66))], [bite(104, 330, 50)], top=832)
glyph('j', [curve((74, 550, 72), (75, 300, 72), (74, 0, 72), (54, -130, 54), (22, -130, 52), (6, -60, 54)), slab(22, 78, 566, 52), curve((72, 790, 70), (78, 802, 66))],
      [gap(114, 10, 50, 60, 71, 29)], top=836, foot=-190)
glyph('k', [stem(20, 40, 750, 78, 70, 74), slab(0, 24, 766, 42), slab(0, 38, 26, 42), curve((82, 580, 54), (58, 430, 48), (30, 280, 44)), curve((44, 360, 50), (64, 210, 68), (86, 46, 66)),
            slab(62, 98, 608, 40), slab(68, 100, 26, 42)], [bite(-6, 420, 40)])
glyph('l', [curve((50, 40, 90), (50, 380, 76), (50, 750, 84)), slab(2, 54, 766, 46), slab(0, 100, 26, 50)], [bite(2, 420, 56)])
glyph('m', [curve((14, 610, 60), (14, 320, 56), (14, 40, 62)), curve((16, 500, 40), (32, 606, 46), (49, 540, 54), (50, 300, 50), (50, 40, 56)),
            curve((52, 500, 40), (68, 606, 46), (86, 540, 60), (86, 300, 56), (86, 40, 62)), slab(0, 16, 606, 40), slab(0, 26, 26, 40), slab(76, 100, 26, 40)],
      [bite(106, 250, 36)])
glyph('n', [stem(20, 40, 600, 76, 68, 72), slab(0, 24, 606, 42), slab(0, 38, 26, 42), curve((24, 450, 44), (48, 604, 50), (76, 550, 72), (79, 330, 70), (79, 40, 78)), slab(62, 100, 26, 42)],
      [gap(114, 350, 66, 260, 62, 29)])
glyph('o', [arc(50, 316, 42, 290, 80, 440, 56, 82, 94, 86, 58, 84, 94, 84, 56)], [gap(-14, 540, 32, 400, 80, 34)])
glyph('p', [curve((22, 600, 72), (22, 300, 70), (22, 0, 72), (22, -140, 78)), slab(0, 24, 606, 42), slab(0, 50, -146, 44), arc(54, 322, 38, 284, 150, -150, 46, 58, 90, 88, 58, 46)],
      [bite(-4, 180, 44)], foot=-190)
glyph('q', [curve((77, 600, 66), (78, 300, 68), (78, 0, 70), (78, -140, 76)), slab(80, 100, 606, 42), slab(52, 100, -146, 44), arc(45, 322, 38, 284, 30, 330, 46, 58, 90, 88, 58, 46)],
      [gap(38, -40, 42, 160, 80, 29)], foot=-190)
glyph('r', [stem(30, 40, 600, 82, 72, 76), slab(2, 34, 606, 44), slab(0, 62, 26, 46), curve((34, 430, 44), (54, 580, 52), (78, 612, 52), (92, 540, 58))],
      [bite(-2, 330, 44)])
glyph('s', [curve((88, 470, 42), (82, 590, 48), (50, 610, 50), (13, 510, 72), (24, 370, 70), (56, 320, 70), (88, 210, 74), (80, 70, 60), (48, 26, 50), (16, 60, 50), (10, 180, 42))],
      [bite(-6, 330, 46)])
glyph('t', [curve((36, 790, 58), (36, 560, 74), (36, 260, 78), (46, 70, 62), (72, 30, 52), (94, 130, 48)), line((2, 584, 46), (88, 588, 46))], [gap(74, -90, 54, 130, 74, 29)])
glyph('u', [curve((19, 600, 74), (20, 330, 70), (24, 110, 70), (48, 30, 52), (74, 150, 44)), curve((78, 600, 72), (79, 330, 70), (82, 50, 74)), slab(0, 22, 606, 42), slab(56, 80, 606, 42), slab(80, 100, 26, 42)],
      [bite(-4, 230, 40)])
glyph('v', [curve((16, 590, 70), (34, 300, 74), (51, 50, 72)), curve((84, 590, 58), (67, 300, 56), (51, 50, 66)), slab(0, 34, 606, 44), slab(66, 100, 606, 44)], [gap(112, 380, 62, 290, 54, 28)])
glyph('w', [curve((13, 590, 64), (21, 300, 64), (29, 50, 62)), curve((50, 470, 48), (40, 250, 48), (30, 50, 56)), curve((50, 470, 48), (60, 250, 56), (70, 50, 60)), curve((87, 590, 58), (79, 300, 54), (70, 50, 58)),
            slab(0, 26, 606, 42), slab(74, 100, 606, 42)], [bite(100, 250, 40)])
glyph('x', [curve((17, 590, 68), (50, 316, 78), (84, 46, 70)), curve((83, 590, 56), (50, 316, 62), (16, 46, 60)), slab(0, 34, 606, 42), slab(66, 100, 606, 42), slab(0, 34, 26, 42), slab(66, 100, 26, 42)],
      [bite(50, 560, 44)])
glyph('y', [curve((17, 590, 68), (36, 320, 72), (56, 80, 68)), curve((85, 590, 56), (68, 260, 56), (50, -50, 58), (30, -140, 52), (8, -120, 50)), slab(0, 34, 606, 42), slab(66, 100, 606, 42)],
      [gap(20, -40, 60, 50, 68, 29)], foot=-190)
glyph('z', [line((6, 602, 48), (90, 604, 48)), curve((84, 580, 58), (50, 316, 64), (14, 50, 58)), line((10, 28, 48), (92, 30, 48)), line((6, 600, 42), (8, 470, 32)), line((94, 40, 46), (93, 170, 34))],
      [bite(84, 260, 50)])

# -- signs: smaller, narrower and thinner than the letters, like a worn second type case ----------
THIN = dict(melt=9, wave=0.45)


def sign(name, strokes, cuts=(), **options):
    strokes = [(kind, [(x, y, r * 1.36) for x, y, r in points]) for kind, points in strokes]
    glyph(name, strokes, cuts, **{**THIN, **options})


sign('!', [line((74, 570, 34), (46, 400, 32), (40, 230, 12)), line((26, 100, 34), (14, 50, 26))], [line((90, 420, 14), (30, 390, 2))], jag=34, top=606, foot=20)
sign('"', [line((22, 580, 30), (8, 440, 10)), line((86, 580, 30), (70, 460, 12))], jag=34, top=612, foot=430)
sign('#', [line((34, 600, 26), (22, 10, 26)), line((80, 600, 26), (68, 10, 26)), line((0, 400, 24), (100, 408, 24)), line((0, 196, 24), (100, 204, 24))], [line((96, 300, 14), (74, 320, 2))], top=620, foot=-12)
sign('$', [curve((92, 440, 24), (60, 520, 26), (16, 440, 32), (40, 340, 34), (82, 250, 36), (52, 140, 28), (8, 200, 26)), line((62, 610, 20), (40, 60, 18))], [line((100, 380, 12), (50, 345, 2))], jag=34, top=610, foot=60)
sign('%', [arc(18, 460, 18, 130, 0, 360, 34, 24, 34, 24, 34), arc(82, 140, 18, 130, 0, 360, 34, 24, 34, 24, 34), line((78, 610, 26), (24, -10, 24))], [line((18, 660, 14), (22, 540, 3))], top=622, foot=-26)
sign('&', [curve((98, 330, 26), (76, 120, 32), (44, 10, 34), (10, 80, 40), (14, 230, 38), (52, 380, 30), (58, 540, 32), (32, 590, 28), (18, 490, 30), (44, 270, 36), (92, 10, 38))],
     [line((-10, 150, 14), (26, 150, 3))], top=620, foot=-28)
sign("'", [line((70, 580, 38), (26, 440, 12))], jag=34, top=612, foot=430)
sign('(', [curve((92, 610, 20), (28, 470, 40), (10, 260, 48), (30, 50, 40), (94, -100, 18))], [line((-20, 160, 14), (50, 180, 2))], top=624, foot=-120)
sign(')', [curve((8, 610, 20), (72, 470, 40), (90, 260, 48), (70, 50, 40), (6, -100, 18))], [line((120, 390, 14), (50, 370, 2))], top=624, foot=-120)
sign('*', [line((50, 600, 24), (50, 350, 24)), line((2, 540, 24), (98, 410, 24)), line((2, 410, 24), (98, 540, 24))], [line((110, 480, 8), (60, 475, 2))], top=620, foot=330)
sign('+', [line((50, 440, 30), (50, 60, 30)), line((0, 250, 30), (100, 250, 30))], [line((30, 320, 12), (36, 230, 2))], top=462, foot=36)
sign(',', [line((60, 90, 44), (40, -60, 14))], jag=34, top=130, foot=-90)
sign('-', [curve((0, 256, 20), (40, 268, 34), (100, 238, 16))], [line((62, 330, 12), (56, 250, 2))], jag=34, top=306, foot=214)
sign('.', [line((44, 50, 44), (62, 60, 38))], jag=34, top=112, foot=-4)
sign('/', [line((96, 590, 18), (56, 330, 36), (4, -30, 14))], [line((90, 250, 14), (46, 290, 2))], jag=34, top=610, foot=-60)
sign(':', [line((62, 380, 42), (70, 384, 36)), line((32, 60, 42), (44, 66, 36))], jag=34, top=430, foot=4)
sign(';', [line((70, 380, 42), (78, 384, 36)), line((46, 90, 42), (20, -60, 14))], jag=34, top=430, foot=-90)
sign('<', [line((100, 480, 26), (6, 250, 34), (100, 20, 26))], [line((60, 520, 14), (52, 350, 2))], top=508, foot=-8)
sign('=', [line((0, 336, 32), (100, 342, 30)), line((0, 160, 30), (100, 156, 32))], [line((78, 260, 12), (66, 130, 2))], top=376, foot=120)
sign('>', [line((0, 480, 26), (94, 250, 34), (0, 20, 26))], [line((30, -10, 14), (46, 150, 2))], top=508, foot=-8)
sign('?', [curve((8, 450, 34), (22, 560, 30), (66, 580, 32), (90, 480, 38), (62, 350, 32), (42, 230, 22)), line((36, 70, 36), (44, 74, 32))], [line((56, 660, 12), (48, 540, 2))], jag=34, top=616, foot=24)
sign('@', [arc(50, 250, 46, 300, -50, -340, 26, 34, 44, 34, 42, 32), arc(56, 250, 18, 130, 0, 360, 30, 24, 34, 24, 30), curve((78, 390, 24), (80, 200, 24), (92, 130, 20))],
     [line((14, 620, 14), (24, 470, 2))], top=580, foot=-84)
sign('[', [line((100, 600, 24), (20, 600, 28), (20, -110, 28), (100, -110, 24))], [line((-30, 330, 12), (50, 340, 2))], top=630, foot=-136)
sign('\\', [line((4, 600, 28), (96, -20, 28))], [line((20, 330, 14), (56, 300, 2))], top=624, foot=-44)
sign(']', [line((0, 600, 24), (80, 600, 28), (80, -110, 28), (0, -110, 24))], [line((130, 130, 12), (50, 120, 2))], top=630, foot=-136)
sign('^', [line((4, 330, 28), (50, 580, 32), (96, 330, 28))], [line((90, 500, 12), (66, 470, 2))], top=612, foot=300)
sign('_', [line((0, -80, 32), (100, -76, 32))], [line((30, -20, 10), (36, -90, 2))], top=-34, foot=-124)
sign('`', [line((10, 780, 30), (88, 660, 18))], top=812, foot=640)
sign('{', [curve((100, 610, 18), (50, 580, 30), (44, 420, 32), (36, 290, 26), (0, 250, 18), (36, 210, 26), (44, 80, 32), (50, -80, 30), (100, -110, 18))], [line((70, 470, 10), (30, 460, 2))], top=630, foot=-130)
sign('|', [line((50, 620, 30), (50, -120, 30))], [line((130, 200, 12), (30, 215, 2))], top=640, foot=-140)
sign('}', [curve((0, 610, 18), (50, 580, 30), (56, 420, 32), (64, 290, 26), (100, 250, 18), (64, 210, 26), (56, 80, 32), (50, -80, 30), (0, -110, 18))], [line((90, 60, 10), (40, 50, 2))], top=630, foot=-130)
sign('~', [curve((2, 210, 24), (24, 290, 32), (50, 250, 34), (76, 200, 32), (98, 290, 24))], [line((40, 330, 10), (46, 250, 2))], top=330, foot=176)


# ---------------------------------------------------------------------------------------------
# Drawing: strokes -> ink coverage on a grid -> blur -> threshold field
# ---------------------------------------------------------------------------------------------
class Noise:
    """Smooth value noise in [-1, 1] on a square lattice."""

    def __init__(self, rng, pitch):
        self.pitch = pitch
        self.values = [[rng.uniform(-1, 1) for _ in range(64)] for _ in range(64)]

    def at(self, x, y):
        x, y = x / self.pitch + 32, y / self.pitch + 32
        i, j = math.floor(x), math.floor(y)
        u, v = x - i, y - j
        u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
        a, b = self.values[j & 63], self.values[(j + 1) & 63]
        i0, i1 = i & 63, (i + 1) & 63
        return (a[i0] * (1 - u) + a[i1] * u) * (1 - v) + (b[i0] * (1 - u) + b[i1] * u) * v


def pen_points(stroke, step=5.0):
    """The stroke as dense (x, y, radius) samples; its points are already in units."""
    kind, pts = stroke
    out = []
    for i in range(len(pts) - 1):
        p1, p2 = pts[i], pts[i + 1]
        n = max(1, int(math.dist(p1[:2], p2[:2]) / step) + 1)
        p0 = pts[i - 1] if i else tuple(2 * a - b for a, b in zip(p1, p2))
        p3 = pts[i + 2] if i + 2 < len(pts) else tuple(2 * b - a for a, b in zip(p1, p2))
        for k in range(n + (i == len(pts) - 2)):
            t = k / n
            if kind == 'line':
                out.append(tuple(a + (b - a) * t for a, b in zip(p1, p2)))
            else:
                q = [0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)
                     for a, b, c, d in zip(p0, p1, p2, p3)]
                q[2] = p1[2] + (p2[2] - p1[2]) * t * t * (3 - 2 * t)        # the radius must not overshoot
                out.append(tuple(q))
    return out


def coverage(points, cols, rows, sub=2):
    """How much of each grid cell the discs (x, y, radius) cover, exact along x, ``sub`` lines per cell in y."""
    grid = [[0.0] * cols for _ in range(rows)]
    spans = [[] for _ in range(rows * sub)]
    for x, y, r in points:
        if r <= 0:
            continue
        cx, cy, cr = (x - LEFT) / CELL, (y - BOTTOM) / CELL, r / CELL
        for line_no in range(max(0, math.ceil((cy - cr) * sub - 0.5)), min(rows * sub - 1, math.floor((cy + cr) * sub - 0.5)) + 1):
            half = cr * cr - ((line_no + 0.5) / sub - cy) ** 2
            if half > 0:
                half = math.sqrt(half)
                spans[line_no].append((max(0.0, cx - half), min(cols - 1e-6, cx + half)))
    for line_no, found in enumerate(spans):
        row, end = grid[line_no // sub], 0.0
        for a, b in sorted(found):
            a = max(a, end)
            if b <= a:
                continue
            end = b
            i, j = int(a), int(b)
            if i == j:
                row[i] += (b - a) / sub
            else:
                row[i] += (i + 1 - a) / sub
                row[j] += (b - j) / sub
                for k in range(i + 1, j):
                    row[k] += 1.0 / sub
    return grid


def blur(grid, sigma):
    """Gaussian blur, sigma in units."""
    s = sigma / CELL
    reach = int(3 * s) + 1
    weights = [math.exp(-0.5 * (k / s) ** 2) for k in range(-reach, reach + 1)]
    total = sum(weights)
    weights = [w / total for w in weights]

    def rows_blurred(g):
        out = []
        for row in g:
            if not any(row):
                out.append(row)
                continue
            padded = [0.0] * reach + row + [0.0] * reach
            out.append([sum(map(float.__mul__, weights, padded[i:i + 2 * reach + 1])) for i in range(len(row))])
        return out
    return [list(r) for r in zip(*rows_blurred([list(c) for c in zip(*rows_blurred(grid))]))]


def ink_width(name):
    """(xMin, xMax) in units the finished glyph must have so that its overhangs are METRICS'."""
    if name in FIGURES:
        return FIGURES[name]
    advance, left, right = METRICS[name]
    pixels = (advance * 100 + 500) // 1000
    return -10 * left + 5, 10 * (pixels + right) - 5


def draw(name, seed=SEED):
    """The melted glyph as a field on the grid: > 0 is ink."""
    strokes, cuts, options = GLYPHS[name]
    rng = random.Random(seed * 1000 + ord(name))
    x0, x1 = ink_width(name)
    melt, wave = options.get('melt', 36), options.get('wave', 1.0)
    inset = INSET if melt > 12 else 30
    scale = (x1 - x0 - 2 * inset) / 100.0
    slow, fast, thick, torn = Noise(rng, 230), Noise(rng, 95), Noise(rng, 190), Noise(rng, 48)
    jag = options.get('jag', 0)

    def place(stroke, wobble):
        kind, pts = stroke
        moved = [(x0 + inset + x * scale, y, r) for x, y, r in pts]
        out = []
        for x, y, r in pen_points((kind, moved)):
            if wobble:
                dx = wave * (34 * slow.at(x, y) + 3 * fast.at(x, y))
                dy = wave * (24 * slow.at(x + 5000, y) + 3 * fast.at(x + 5000, y))
                r = (r if melt < 12 else 70 + (r - 70) * (CONTRAST if r > 70 else THINNING)) * (1 + 0.30 * wave * thick.at(x, y))
                x, y = x + dx + jag * torn.at(x, y), y + dy + jag * torn.at(x, y + 3000)
            out.append((x, y, r))
        return out

    cols, rows = (int(x1) + 260 - LEFT) // CELL, (TOP - BOTTOM) // CELL
    ink = blur(coverage([p for s in strokes for p in place(s, True)], cols, rows), melt)
    drift, grain = Noise(rng, 120), Noise(rng, 50)
    field = [[v - 0.5 + (wave * (0.15 * drift.at(c * CELL, r * CELL) + 0.03 * grain.at(c * CELL, r * CELL)) if 0.02 < v < 0.98 else 0.0)
              for c, v in enumerate(row)] for r, row in enumerate(ink)]
    knife = [p for s in cuts for p in place(s, True)]
    if knife:
        gone = blur(coverage(knife, cols, rows), 8)
        field = [[min(f, 0.5 - g) if g else f for f, g in zip(a, b)] for a, b in zip(field, gone)]
    for row in field:
        row[0] = row[-1] = -0.5
    field[0] = field[-1] = [-0.5] * cols
    return field


# ---------------------------------------------------------------------------------------------
# Field -> outlines
# ---------------------------------------------------------------------------------------------
def trace(field):
    """Closed contours of field = 0 in units, ink on the right (TrueType's direction: outside clockwise)."""
    rows, cols = len(field), len(field[0])
    links = {}

    def cross(r0, c0, r1, c1):
        a, b = field[r0][c0], field[r1][c1]
        t = a / (a - b)
        return (LEFT + (c0 + (c1 - c0) * t + 0.5) * CELL, BOTTOM + (r0 + (r1 - r0) * t + 0.5) * CELL)
    # edge names: (row, col, 0) = from (row, col) to the right, (row, col, 1) = upwards
    for r in range(rows - 1):
        low, high = field[r], field[r + 1]
        for c in range(cols - 1):
            case = (low[c] > 0) | (low[c + 1] > 0) << 1 | (high[c + 1] > 0) << 2 | (high[c] > 0) << 3
            if case in (0, 15):
                continue
            b, rt, t, lf = (r, c, 0), (r, c + 1, 1), (r + 1, c, 0), (r, c, 1)
            # segments directed so that the ink lies on the right hand
            table = {1: [(b, lf)], 2: [(rt, b)], 3: [(rt, lf)], 4: [(t, rt)], 6: [(t, b)], 7: [(t, lf)], 8: [(lf, t)], 9: [(b, t)],
                     11: [(rt, t)], 12: [(lf, rt)], 13: [(b, rt)], 14: [(lf, b)], 5: [(b, lf), (t, rt)], 10: [(rt, b), (lf, t)]}
            for a, z in table[case]:
                links[a] = z
    contours = []
    while links:
        start = next(iter(links))
        edge, loop = start, []
        while edge in links:
            r, c, up = edge
            loop.append(cross(r, c, r + up, c + 1 - up))
            edge = links.pop(edge)
        contours.append(loop)
    return contours


def area(loop):
    return 0.5 * sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(loop, loop[1:] + loop[:1]))


def simplify(loop, tolerance):
    """Douglas-Peucker on a closed loop."""
    def reduce(points):
        keep, todo = {0, len(points) - 1}, [(0, len(points) - 1)]
        while todo:
            i, j = todo.pop()
            (ax, ay), (bx, by) = points[i], points[j]
            length = math.hypot(bx - ax, by - ay) or 1e-9
            worst, at = tolerance, None
            for k in range(i + 1, j):
                d = abs((points[k][0] - ax) * (by - ay) - (points[k][1] - ay) * (bx - ax)) / length
                if d > worst:
                    worst, at = d, k
            if at is not None:
                keep.add(at)
                todo += [(i, at), (at, j)]
        return [points[k] for k in sorted(keep)]
    far = max(range(len(loop)), key=lambda k: math.dist(loop[0], loop[k]))
    return reduce(loop[:far + 1])[:-1] + reduce(loop[far:] + loop[:1])[:-1]


def outlines(name, seed=SEED):
    """The glyph's contours in font units: [[(x, y)]], fitted to the ink width of METRICS and to its own top and foot."""
    options = GLYPHS[name][2]
    contours = [c for c in trace(draw(name, seed)) if abs(area(c)) > 260]
    xs, ys = [p[0] for c in contours for p in c], [p[1] for c in contours for p in c]
    x0, x1 = ink_width(name)
    y0 = options.get('foot', FOOT)
    y1 = options.get('top', XH if name in 'acegmnopqrsuvwxyz' else CAP)
    sx, sy = (x1 - x0) / (max(xs) - min(xs)), (y1 - y0) / (max(ys) - min(ys))
    left, low = min(xs), min(ys)
    out = []
    for c in contours:
        c = simplify([(x0 + (x - left) * sx, y0 + (y - low) * sy) for x, y in c], 1.6)
        points = []
        for x, y in c:
            p = (round(x), round(y))
            if not points or points[-1] != p:
                points.append(p)
        if points[0] == points[-1]:
            points.pop()
        if len(points) > 2:
            out.append(points)
    return out


# ---------------------------------------------------------------------------------------------
# TrueType
# ---------------------------------------------------------------------------------------------
def glyf_entry(contours):
    """A simple glyph; every point is on the curve (the outline is a fine polygon: 1.6 units is a sixth of a pixel at 100)."""
    points = [p for c in contours for p in c]
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    ends, total = [], -1
    for c in contours:
        total += len(c)
        ends.append(total)
    flags, dx, dy, px, py = bytearray(), b'', b'', 0, 0
    for x, y in points:
        flag = 1
        for value, short, same, is_x in ((x - px, 2, 16, True), (y - py, 4, 32, False)):
            if value == 0:
                flag |= same
                data = b''
            elif -256 < value < 256:
                flag |= short | (same if value > 0 else 0)
                data = bytes([abs(value)])
            else:
                data = struct.pack('>h', value)
            if is_x:
                dx += data
            else:
                dy += data
        flags.append(flag)
        px, py = x, y
    data = struct.pack('>hhhhh', len(contours), min(xs), min(ys), max(xs), max(ys)) + struct.pack(f'>{len(ends)}H', *ends)
    data += struct.pack('>H', 0) + bytes(flags) + dx + dy
    return data + b'\0' * (-len(data) % 4)


def name_table():
    names = {0: COPYRIGHT, 1: FAMILY, 2: 'Regular', 3: f'{VERSION};DAVG;StairwellType-Regular', 4: FAMILY, 5: f'Version {VERSION}',
             6: 'StairwellType-Regular', 8: 'Davilkus Games', 9: 'Davilkus Games', 13: LICENCE, 14: LICENCE_URL}
    records, store = [], b''
    for platform, encoding, language, codec in ((1, 0, 0, 'mac_roman'), (3, 1, 0x409, 'utf-16-be')):
        for number, text in sorted(names.items()):
            data = text.encode(codec)
            records.append(struct.pack('>6H', platform, encoding, language, number, len(data), len(store)))
            store += data
    return struct.pack('>3H', 0, len(records), 6 + 12 * len(records)) + b''.join(records) + store


def build_font(seed=SEED):
    """The bytes of the TrueType file."""
    codes = list(range(32, 127))
    names = [chr(c) for c in codes if chr(c) in GLYPHS]
    with ProcessPoolExecutor() as pool:
        shapes = dict(zip(names, pool.map(outlines, names, [seed] * len(names), chunksize=4)))
    box = [(60, 0), (60, 700), (440, 700), (440, 0)]
    glyphs = [(500, [box, [(110, 50), (390, 50), (390, 650), (110, 650)]])] + [(METRICS[chr(c)][0], shapes.get(chr(c), [])) for c in codes]
    glyf, loca, hmtx = b'', [0], b''
    bounds = []
    for advance, contours in glyphs:
        xs = [p[0] for c in contours for p in c]
        ys = [p[1] for c in contours for p in c]
        if contours:
            glyf += glyf_entry(contours)
            bounds.append((min(xs), min(ys), max(xs), max(ys), advance))
        loca.append(len(glyf))
        hmtx += struct.pack('>Hh', advance, min(xs) if xs else 0)
    x_min, y_min = min(b[0] for b in bounds), min(b[1] for b in bounds)
    x_max, y_max = max(b[2] for b in bounds), max(b[3] for b in bounds)
    if y_max > WIN_ASCENT or -y_min > WIN_DESCENT:
        raise ValueError('ink outside the cell')
    n = len(glyphs)
    # a prep program of more than 7 bytes keeps FreeType from its auto-hinter: PUSHW 511 SCANCTRL PUSHB 4 SCANTYPE PUSHB 0 POP
    prep = bytes([0xB8, 0x01, 0xFF, 0x85, 0xB0, 0x04, 0x8D, 0xB0, 0x00, 0x21])
    segments = [(32, 126, (1 - 32) & 0xFFFF), (0xFFFF, 0xFFFF, 1)]
    cmap4 = struct.pack('>7H', 4, 32, 0, 4, 4, 1, 0) + struct.pack('>2H', *(s[1] for s in segments)) + b'\0\0' + \
        struct.pack('>2H', *(s[0] for s in segments)) + struct.pack('>2H', *(s[2] for s in segments)) + b'\0' * 4
    cmap0 = struct.pack('>3H', 0, 262, 0) + bytes(c - 31 if 32 <= c <= 126 else 0 for c in range(256))
    average = round(sum(g[0] for g in glyphs) / n)
    tables = {
        'head': struct.pack('>IIIIHHqqhhhhHHhhh', 0x00010000, 0x00010000, 0, 0x5F0F3CF5, 0x0001, EM, 3870000000, 3870000000,
                            x_min, y_min, x_max, y_max, 0, 8, 2, 1, 0),
        'hhea': struct.pack('>IhhhHhhhhhhhhhhhH', 0x00010000, WIN_ASCENT, -WIN_DESCENT, 0, max(g[0] for g in glyphs), x_min,
                            min(b[4] - b[2] for b in bounds), x_max, 1, 0, 0, 0, 0, 0, 0, 0, n),
        'maxp': struct.pack('>IHHHHHHHHHHHHHH', 0x00010000, n, max(sum(map(len, g[1])) for g in glyphs), max(len(g[1]) for g in glyphs),
                            0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0)[:32],
        'OS/2': struct.pack('>HhHHH10hh10s4I4sHHHhhhHHIIhhHHH', 3, average, 800, 5, 0, 650, 600, 0, 75, 650, 600, 0, 350, 50, 260, 0,
                            bytes(10), 3, 0, 0, 0, b'DAVG', 0x40, 32, 126, WIN_ASCENT, -WIN_DESCENT, 0, WIN_ASCENT, WIN_DESCENT, 1, 0,
                            XH, CAP, 0, 32, 1),
        'hmtx': hmtx,
        'cmap': struct.pack('>HH', 0, 2) + struct.pack('>HHI', 1, 0, 20 + len(cmap4)) + struct.pack('>HHI', 3, 1, 20) + cmap4 + cmap0,
        'loca': struct.pack(f'>{len(loca)}I', *loca), 'glyf': glyf, 'prep': prep, 'name': name_table(),
        'post': struct.pack('>IIhhIIIII', 0x00030000, 0, -100, 50, 0, 0, 0, 0, 0),
    }
    return assemble(tables)


def checksum(data):
    data += b'\0' * (-len(data) % 4)
    return sum(struct.unpack(f'>{len(data) // 4}I', data)) & 0xFFFFFFFF


def assemble(tables):
    count = len(tables)
    power = 1 << (count.bit_length() - 1)
    head = struct.pack('>IHHHH', 0x00010000, count, power * 16, count.bit_length() - 1, count * 16 - power * 16)
    offset, directory, body = 12 + 16 * count, b'', b''
    for tag in sorted(tables):
        data = tables[tag]
        if tag == 'head':
            head_at = offset + len(body)
        directory += struct.pack('>4sIII', tag.encode(), checksum(data), offset + len(body), len(data))
        body += data + b'\0' * (-len(data) % 4)
    font = bytearray(head + directory + body)
    struct.pack_into('>I', font, head_at + 8, (0xB1B0AFBA - checksum(bytes(font))) & 0xFFFFFFFF)
    return bytes(font)


def main():
    parser = argparse.ArgumentParser(description='Draws the sign font "Stairwell Type" (D-193).')
    parser.add_argument('--output', type=Path, default=OUTPUT)
    args = parser.parse_args()
    data = build_font()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)
    print(f'{args.output}: {len(data)} bytes')


if __name__ == '__main__':
    main()
