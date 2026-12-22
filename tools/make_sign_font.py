"""Draws the port's sign font "Stairwell Type" and writes it as a TrueType file (D-193).

    python3 tools/make_sign_font.py            # writes tools/font_sources/stairwell_type/StairwellType.ttf

Every letter is a skeleton of our own, written below as numbers: pen strokes (x, y, pen radius), nothing is read from another
font. The script then melts it: the pen wobbles, the ink is blurred and cut at a threshold (corners go soft, crotches fill up),
the outline drifts with a slow noise, and strokes starve (they waste to a hair and are gone) or
are bitten, at places that are also numbers per letter. The noise has a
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
HOLE = 20                     # half the length of the place where a starved stroke is gone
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
FIGURES = {'1': (190, 660), '2': (95, 745), '3': (165, 735), '4': (85, 765), '5': (105, 740), '6': (100, 755), '7': (90, 760),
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


def starve(stroke, at, before, after, slip=0):
    """The stroke runs out of ink at the fraction ``at`` of its length: over ``before`` units it wastes to a hair and is gone, and comes
    back over ``after`` units. ``slip`` moves the two pointed ends apart sideways (units), so that they no longer belong together."""
    kind, pts = stroke[:2]
    return (kind, pts, (*(stroke[2] if len(stroke) > 2 else ()), (at, before, after, slip)))


def blade(stroke):
    """A stroke whose own radii run out to points: its thin ends stay sharp."""
    return (stroke[0], stroke[1], stroke[2] if len(stroke) > 2 else ())


def bite(x, y, r):
    return ('line', ((x, y, r), (x + 2, y - r * 0.6, r * 0.8)))


def scratch(x0, y0, x1, y1, width=9):
    """A thin tear through a small sign, pointed at both ends."""
    return ('line', ((x0, y0, 1), ((x0 + x1) / 2, (y0 + y1) / 2, width), (x1, y1, 1)))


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
# The letters: name: (strokes, cuts, options). A cut (bite, scratch) takes ink away after the melting, so its edges stay sharp.
# options: top, foot (edges of the ink), melt (blur), wave (outline drift), jag (torn edge)
# ---------------------------------------------------------------------------------------------
GLYPHS = {}


def glyph(name, strokes, cuts=(), **options):
    GLYPHS[name] = (strokes, cuts, options)


# -- capitals ---------------------------------------------------------------------------------
glyph('A', [curve((11, 40, 64), (24, 300, 60), (46, 750, 60)), curve((88, 40, 76), (75, 330, 74), (54, 740, 72)),
            line((26, 220, 48), (78, 220, 50)), slab(0, 28, 26), slab(68, 100, 26), slab(30, 52, 765, 40, 44)], [bite(-2, 330, 40)])
glyph('B', [stem(23, 40, 750, 92, 84, 88), slab(0, 40, 765, 42, 46), slab(0, 40, 28, 42, 46),
            arc(45, 575, 38, 182, 90, -90, 50, 88, 46), arc(45, 215, 48, 185, 90, -90, 46, 98, 52)])
glyph('C', [starve(arc(52, 392, 48, 355, 62, 322, 48, 60, 96, 98, 66, 40), 0.2, 122, 270, 26), curve((88, 760, 50), (87, 560, 40))])
glyph('D', [stem(18, 40, 750, 84, 70, 86), blade(line((8, 766, 46), (34, 766, 40), (62, 752, 3))), blade(line((4, 28, 48), (34, 28, 42), (52, 22, 3))),
            blade(arc(44, 372, 54, 366, 66, -78, 3, 26, 52, 84, 94, 60, 24, 3))])
glyph('E', [stem(23, 40, 750, 92, 82, 88), starve(line((0, 768, 40), (92, 762, 54)), 0.6, 122, 108, 14), line((0, 28, 42), (94, 30, 52)),
            line((94, 760, 50), (90, 610, 34)), line((97, 30, 52), (94, 190, 38)), line((30, 402, 52), (66, 402, 54)),
            line((66, 318, 30), (66, 486, 34))])
glyph('F', [stem(26, 40, 750, 92, 80, 88), line((0, 768, 42), (95, 762, 50)), slab(0, 60, 28, 46, 44),
            line((95, 760, 48), (92, 590, 32)), line((30, 392, 42), (68, 392, 44)), line((69, 300, 32), (68, 480, 34))],
      [bite(2, 250, 44)])
glyph('G', [blade(arc(50, 392, 47, 352, 60, 262, 50, 64, 96, 98, 60, 22, 3)), blade(arc(54, 380, 40, 350, 238, 300, 3, 40, 56)), curve((85, 765, 48), (85, 590, 38)),
            curve((82, 30, 70), (82, 180, 72), (82, 300, 66)), blade(line((36, 312, 3), (58, 318, 36), (100, 318, 46)))])
glyph('H', [stem(20, 40, 750, 84, 72, 82), stem(80, 40, 750, 86, 74, 84), line((22, 395, 46), (80, 400, 50)),
            slab(0, 38, 766, 42), slab(62, 100, 766, 42), slab(0, 38, 28, 42), slab(62, 100, 28, 42)],
      [bite(-6, 240, 48), bite(50, 470, 34)])
glyph('I', [stem(50, 40, 750, 98, 82, 96), slab(4, 96, 764, 48, 42), slab(0, 100, 28, 46, 52)], [bite(98, 250, 34)])
glyph('J', [starve(curve((70, 750, 84), (70, 480, 76), (69, 260, 80), (56, 80, 62), (30, 34, 62), (6, 130, 72)), 0.76, 351, 94, 24), slab(38, 100, 764, 44),
            line((5, 190, 66), (4, 235, 60))])
glyph('K', [stem(21, 40, 750, 88, 78, 86), slab(0, 40, 766, 42), slab(0, 40, 28, 42), blade(curve((86, 750, 66), (70, 610, 50), (50, 470, 22), (42, 430, 3))),
            blade(curve((36, 470, 3), (50, 380, 52), (68, 240, 78), (86, 50, 74))), slab(66, 100, 766, 42), slab(70, 100, 28, 44)])
glyph('L', [stem(28, 40, 750, 92, 80, 88), slab(0, 58, 766, 44), starve(line((2, 28, 44), (92, 34, 70)), 0.62, 162, 108, 20), line((95, 50, 66), (93, 270, 50))])
glyph('M', [stem(16, 40, 745, 74, 62, 66), stem(84, 40, 745, 80, 70, 72), curve((14, 750, 66), (32, 520, 62), (50, 300, 54)),
            curve((86, 750, 60), (68, 540, 52), (50, 300, 54)), slab(0, 32, 28, 42), slab(68, 100, 28, 42), slab(0, 20, 768, 42),
            slab(80, 100, 768, 42)], [bite(108, 300, 40)])
glyph('N', [stem(18, 40, 745, 72, 60, 70), blade(curve((84, 750, 70), (83, 560, 56), (85, 380, 26), (88, 270, 3))), blade(curve((14, 748, 76), (44, 420, 80), (74, 130, 66), (84, 20, 22), (92, -20, 3))),
            slab(0, 36, 28, 44), slab(64, 100, 768, 44), slab(0, 24, 768, 42)])
glyph('O', [blade(arc(47, 374, 44, 346, 162, 312, 3, 46, 88, 92, 74, 34, 3)), blade(arc(53, 410, 44, 348, -26, 140, 3, 42, 88, 96, 76, 32, 3))])
glyph('P', [stem(25, 40, 750, 92, 80, 88), slab(0, 44, 766, 44), slab(0, 58, 28, 46), blade(arc(46, 555, 49, 205, 90, -100, 48, 74, 92, 80, 34, 3))])
glyph('Q', [starve(arc(48, 410, 45, 338, 80, 440, 56, 82, 88, 84, 58, 78, 84, 78, 56), 0.17, 122, 256, 24), curve((44, 200, 40), (66, 90, 74), (100, 0, 70))])
glyph('R', [stem(22, 40, 750, 88, 78, 86), slab(0, 42, 766, 44), slab(0, 42, 28, 44), arc(44, 575, 40, 185, 90, -90, 48, 88, 46),
            curve((46, 370, 50), (66, 240, 74), (82, 50, 72)), slab(78, 100, 28, 44)], [bite(-4, 300, 44)])
glyph('S', [starve(curve((87, 600, 44), (84, 730, 50), (50, 765, 52), (12, 660, 78), (16, 490, 82), (50, 400, 84), (86, 300, 88), (88, 120, 78),
                  (50, 28, 54), (14, 70, 54), (10, 215, 46)), 0.2, 162, 176, 20), line((90, 770, 40), (88, 620, 36)), line((8, 20, 40), (10, 190, 36))])
glyph('T', [stem(50, 40, 740, 92, 82, 92), line((6, 766, 50), (94, 762, 48)), line((4, 760, 48), (6, 590, 36)), line((96, 760, 46), (94, 600, 34)),
            slab(24, 78, 28, 48)], [bite(14, 420, 60)])
glyph('U', [blade(curve((18, 750, 84), (18, 480, 74), (20, 230, 82), (34, 70, 64), (54, 26, 42), (74, 30, 3))), blade(curve((82, 750, 74), (83, 480, 64), (82, 260, 44), (74, 130, 3))),
            slab(0, 36, 766, 42), slab(64, 100, 766, 42)])
glyph('V', [curve((16, 740, 78), (32, 400, 82), (51, 60, 74)), curve((84, 740, 62), (68, 400, 60), (51, 60, 70)), slab(0, 34, 766, 44),
            slab(66, 100, 766, 44)], [bite(100, 500, 46)])
glyph('W', [curve((12, 745, 68), (20, 380, 72), (29, 60, 64)), curve((50, 560, 48), (40, 300, 50), (30, 60, 56)),
            curve((50, 560, 48), (60, 300, 60), (70, 60, 60)), curve((88, 745, 60), (80, 380, 56), (70, 60, 58)), slab(0, 26, 766, 42),
            slab(74, 100, 766, 42)], [bite(100, 330, 40)])
glyph('X', [curve((16, 745, 74), (50, 395, 84), (85, 50, 78)), starve(curve((84, 745, 62), (50, 395, 66), (15, 50, 72)), 0.7, 176, 148, 22), slab(0, 34, 766, 42),
            slab(66, 100, 766, 42), slab(0, 32, 28, 42), slab(66, 100, 28, 42)])
glyph('Y', [curve((15, 745, 72), (32, 560, 74), (50, 380, 82)), curve((86, 745, 60), (70, 560, 60), (50, 380, 76)), curve((50, 390, 84), (50, 200, 82), (50, 50, 92)),
            slab(0, 32, 766, 44), slab(68, 100, 766, 44), slab(24, 76, 28, 48)], [bite(-4, 560, 50)])
glyph('Z', [line((6, 762, 48), (90, 762, 52)), starve(curve((84, 730, 68), (50, 400, 76), (14, 60, 70)), 0.44, 162, 256, 34), line((10, 28, 50), (92, 30, 50)),
            line((5, 760, 44), (8, 590, 36)), line((95, 40, 48), (93, 210, 38))])

# -- figures ----------------------------------------------------------------------------------
glyph('0', [blade(arc(47, 372, 43, 348, 128, 284, 3, 34, 74, 98, 84, 40, 3)), blade(arc(54, 412, 43, 350, -52, 106, 3, 26, 62, 92, 88, 44, 3))])
glyph('1', [curve((52, 50, 94), (52, 300, 82), (54, 560, 84), (52, 740, 74)), curve((50, 740, 60), (28, 660, 52), (6, 610, 46)),
            slab(0, 100, 28, 50, 50)], [bite(4, 330, 60)])
glyph('2', [starve(curve((8, 560, 70), (16, 700, 60), (50, 765, 54), (86, 640, 84), (80, 440, 80), (44, 230, 62), (12, 60, 56)), 0.17, 81, 256, 24),
            line((8, 30, 52), (92, 32, 56)), line((95, 40, 48), (94, 170, 36))])
glyph('3', [blade(curve((4, 690, 3), (24, 752, 34), (58, 752, 60), (86, 640, 82), (74, 490, 58), (42, 418, 16), (34, 412, 3))),
            blade(curve((50, 440, 3), (72, 372, 44), (92, 200, 92), (76, 60, 66), (44, 18, 36), (14, 40, 3)))])
glyph('4', [curve((70, 750, 64), (72, 400, 72), (71, 50, 84)), curve((66, 760, 56), (32, 520, 50), (2, 270, 54)), line((2, 214, 52), (100, 214, 52)),
            slab(42, 96, 28, 46)], [bite(-8, 300, 34), bite(112, 180, 40)])
glyph('5', [blade(line((16, 762, 52), (60, 764, 54), (98, 750, 8))), starve(curve((17, 760, 62), (15, 600, 58), (15, 440, 52)), 0.45, 148, 108, 14),
            starve(curve((14, 432, 48), (48, 492, 52), (88, 380, 84), (88, 170, 86), (52, 28, 56), (16, 58, 58), (6, 160, 60)), 0.73, 310, 94, -26)])
glyph('6', [blade(curve((94, 700, 3), (76, 752, 34), (48, 748, 56), (17, 580, 78), (9, 300, 84), (22, 90, 66), (52, 28, 56), (88, 130, 76), (91, 300, 74), (66, 440, 46), (40, 420, 28), (24, 390, 3)))])
glyph('7', [line((4, 756, 66), (92, 758, 66)), line((5, 750, 66), (5, 580, 48)), curve((90, 740, 66), (64, 460, 78), (48, 220, 88), (46, 50, 86))],
      [bite(96, 400, 44)])
glyph('8', [arc(50, 590, 34, 172, 90, 450, 56, 82, 52, 78, 56), arc(50, 215, 42, 186, 90, 450, 52, 94, 58, 90, 52)],
      [bite(-4, 410, 44), bite(104, 395, 36)])
glyph('9', [blade(curve((4, 70, 3), (30, 34, 34), (56, 40, 56), (86, 210, 88), (90, 490, 92), (78, 700, 72), (48, 765, 56), (14, 650, 82), (12, 490, 80), (40, 348, 52), (66, 380, 24), (74, 430, 3)))])

# -- small letters ----------------------------------------------------------------------------
glyph('a', [curve((14, 520, 56), (34, 606, 48), (62, 590, 62), (74, 450, 78), (74, 200, 80), (84, 50, 72)), slab(78, 100, 26, 44),
            starve(curve((72, 366, 46), (36, 340, 54), (13, 190, 82), (30, 46, 60), (56, 60, 52), (74, 170, 44)), 0.33, 94, 162, 16)])
glyph('b', [curve((22, 750, 76), (21, 500, 70), (21, 250, 74), (22, 50, 74)), slab(0, 26, 766, 42), slab(0, 24, 26, 40),
            arc(54, 312, 38, 290, 150, -150, 46, 58, 92, 90, 58, 46)], [bite(-4, 380, 40)])
glyph('c', [starve(arc(52, 316, 45, 292, 58, 318, 50, 58, 92, 94, 62, 44), 0.66, 270, 108, 22), line((88, 600, 48), (88, 470, 42))])
glyph('d', [curve((76, 750, 80), (77, 500, 74), (77, 250, 74), (80, 50, 74)), slab(56, 80, 766, 42), slab(80, 100, 26, 44),
            blade(arc(44, 312, 38, 290, 74, 330, 3, 60, 94, 92, 58, 46)), blade(line((70, 520, 44), (52, 580, 3)))])
glyph('e', [blade(line((6, 330, 40), (60, 332, 44), (92, 336, 50))), starve(arc(50, 316, 41, 292, 0, 322, 66, 84, 52, 92, 96, 62, 40), 0.23, 122, 202, 22)])
glyph('f', [curve((40, 40, 88), (40, 330, 74), (41, 580, 74), (54, 740, 56), (78, 762, 50), (94, 690, 52)), line((2, 560, 44), (82, 560, 44)),
            slab(2, 82, 26, 46)], [bite(-2, 330, 44)])
glyph('g', [arc(42, 400, 34, 210, 0, 360, 74, 50, 80, 50, 74), line((66, 570, 42), (98, 610, 44)), starve(curve((22, 200, 48), (24, 110, 48), (62, 80, 54), (92, -10, 66), (74, -130, 52),
            (30, -140, 52), (6, -60, 52), (22, 60, 36)), 0.66, 202, 94, 18)], foot=-190)
glyph('h', [stem(22, 40, 750, 78, 70, 74), slab(0, 26, 766, 42), slab(0, 40, 26, 42), curve((26, 440, 46), (48, 600, 50), (74, 560, 74), (78, 330, 72), (78, 40, 80)),
            slab(62, 100, 26, 42)], [bite(-6, 330, 42)])
glyph('i', [curve((52, 40, 86), (52, 300, 74), (52, 540, 72)), slab(0, 54, 566, 52), slab(0, 100, 26, 52), curve((50, 790, 70), (56, 800, 66))], [bite(104, 330, 50)], top=832)
glyph('j', [starve(curve((74, 550, 72), (75, 300, 72), (74, 0, 72), (54, -130, 54), (22, -130, 52), (6, -60, 54)), 0.7, 256, 94, 18), slab(22, 78, 566, 52), curve((72, 790, 70), (78, 802, 66))], top=836, foot=-190)
glyph('k', [stem(20, 40, 750, 78, 70, 74), slab(0, 24, 766, 42), slab(0, 38, 26, 42), curve((82, 580, 54), (58, 430, 48), (30, 280, 44)), curve((44, 360, 50), (64, 210, 68), (86, 46, 66)),
            slab(62, 98, 608, 40), slab(68, 100, 26, 42)], [bite(-6, 420, 40)])
glyph('l', [curve((50, 40, 90), (50, 380, 76), (50, 750, 84)), slab(2, 54, 766, 46), slab(0, 100, 26, 50)], [bite(2, 420, 56)])
glyph('m', [curve((14, 610, 60), (14, 320, 56), (14, 40, 62)), curve((16, 500, 40), (32, 606, 46), (49, 540, 54), (50, 300, 50), (50, 40, 56)),
            curve((52, 500, 40), (68, 606, 46), (86, 540, 60), (86, 300, 56), (86, 40, 62)), slab(0, 16, 606, 40), slab(0, 26, 26, 40), slab(76, 100, 26, 40)],
      [bite(106, 250, 36)])
glyph('n', [stem(20, 40, 600, 76, 68, 72), slab(0, 24, 606, 42), slab(0, 38, 26, 42), starve(curve((24, 450, 44), (48, 604, 50), (76, 550, 72), (79, 330, 70), (79, 40, 78)), 0.66, 176, 108, 18), slab(62, 100, 26, 42)])
glyph('o', [starve(arc(50, 316, 42, 290, 80, 440, 56, 82, 94, 86, 58, 84, 94, 84, 56), 0.2, 148, 256, 26)])
glyph('p', [curve((22, 600, 72), (22, 300, 70), (22, 0, 72), (22, -140, 78)), slab(0, 24, 606, 42), slab(0, 50, -146, 44), arc(54, 322, 38, 284, 150, -150, 46, 58, 90, 88, 58, 46)],
      [bite(-4, 180, 44)], foot=-190)
glyph('q', [curve((77, 600, 66), (78, 300, 68), (78, 0, 70), (78, -140, 76)), slab(80, 100, 606, 42), slab(52, 100, -146, 44), starve(arc(45, 322, 38, 284, 30, 330, 46, 58, 90, 88, 58, 46), 0.72, 230, 94, 18)], foot=-190)
glyph('r', [stem(30, 40, 600, 82, 72, 76), slab(2, 34, 606, 44), slab(0, 62, 26, 46), curve((34, 430, 44), (54, 580, 52), (78, 612, 52), (92, 540, 58))],
      [bite(-2, 330, 44)])
glyph('s', [curve((88, 470, 42), (82, 590, 48), (50, 610, 50), (13, 510, 72), (24, 370, 70), (56, 320, 70), (88, 210, 74), (80, 70, 60), (48, 26, 50), (16, 60, 50), (10, 180, 42))],
      [bite(-6, 330, 46)])
glyph('t', [starve(curve((36, 790, 58), (36, 560, 74), (36, 260, 78), (46, 70, 62), (72, 30, 60), (94, 130, 56)), 0.77, 256, 94, 18), line((2, 584, 46), (88, 588, 46))])
glyph('u', [curve((19, 600, 74), (20, 330, 70), (24, 110, 70), (48, 30, 52), (74, 150, 44)), curve((78, 600, 72), (79, 330, 70), (82, 50, 74)), slab(0, 22, 606, 42), slab(56, 80, 606, 42), slab(80, 100, 26, 42)],
      [bite(-4, 230, 40)])
glyph('v', [curve((16, 590, 70), (34, 300, 74), (51, 50, 72)), starve(curve((84, 590, 58), (67, 300, 56), (51, 50, 66)), 0.55, 162, 148, 16), slab(0, 34, 606, 44), slab(66, 100, 606, 44)])
glyph('w', [curve((13, 590, 64), (21, 300, 64), (29, 50, 62)), curve((50, 470, 48), (40, 250, 48), (30, 50, 56)), curve((50, 470, 48), (60, 250, 56), (70, 50, 60)), curve((87, 590, 58), (79, 300, 54), (70, 50, 58)),
            slab(0, 26, 606, 42), slab(74, 100, 606, 42)], [bite(100, 250, 40)])
glyph('x', [curve((17, 590, 68), (50, 316, 78), (84, 46, 70)), curve((83, 590, 56), (50, 316, 62), (16, 46, 60)), slab(0, 34, 606, 42), slab(66, 100, 606, 42), slab(0, 34, 26, 42), slab(66, 100, 26, 42)],
      [bite(50, 560, 44)])
glyph('y', [curve((17, 590, 68), (36, 320, 72), (56, 80, 68)), starve(curve((85, 590, 56), (68, 260, 56), (50, -50, 58), (30, -140, 52), (8, -120, 50)), 0.74, 230, 94, 20), slab(0, 34, 606, 42), slab(66, 100, 606, 42)], foot=-190)
glyph('z', [line((6, 602, 48), (90, 604, 48)), curve((84, 580, 58), (50, 316, 64), (14, 50, 58)), line((10, 28, 48), (92, 30, 48)), line((6, 600, 42), (8, 470, 32)), line((94, 40, 46), (93, 170, 34))],
      [bite(84, 260, 50)])

# -- signs: smaller, narrower and thinner than the letters, like a worn second type case ----------
THIN = dict(melt=9, wave=0.45)


def sign(name, strokes, cuts=(), **options):
    strokes = [(stroke[0], [(x, y, r * 1.36) for x, y, r in stroke[1]], *stroke[2:]) for stroke in strokes]
    glyph(name, strokes, cuts, **{**THIN, **options})


sign('!', [blade(line((88, 610, 4), (70, 520, 34), (46, 380, 30), (30, 190, 3))), blade(line((100, 440, 3), (60, 430, 14), (20, 330, 3))), blade(line((34, 110, 6), (22, 70, 34), (0, 20, 3)))],
     [scratch(96, 330, 10, 480), scratch(80, 40, 0, 110)], jag=46, top=608, foot=14)
sign('"', [blade(line((30, 600, 6), (22, 550, 32), (0, 430, 3))), blade(line((98, 590, 4), (82, 530, 28), (62, 470, 3)))], [scratch(10, 500, 100, 575)], jag=44, top=612, foot=426)
sign('#', [starve(line((34, 600, 28), (22, 10, 26)), 0.34, 130, 90, 8), line((80, 600, 26), (68, 10, 30)), line((0, 400, 26), (100, 408, 24)),
     starve(line((0, 196, 26), (100, 204, 28)), 0.72, 110, 60, 8)], top=620, foot=-12)
sign('$', [blade(curve((100, 470, 3), (84, 510, 24), (50, 520, 26), (12, 440, 26), (38, 340, 28), (86, 250, 28), (52, 130, 22), (0, 190, 3))), blade(line((78, 640, 3), (58, 460, 20), (44, 220, 22), (24, 40, 3))),
     blade(line((104, 250, 3), (70, 200, 12), (30, 170, 3)))], [scratch(20, 300, 90, 370)], jag=32, top=612, foot=54)
sign('%', [starve(arc(18, 460, 18, 130, 20, 380, 34, 24, 34, 24, 34), 0.18, 90, 70, 8), starve(arc(82, 140, 18, 130, 200, 560, 34, 24, 34, 24, 34), 0.22, 70, 100, 8), blade(line((80, 620, 14), (50, 290, 30), (22, -10, 6)))],
     top=622, foot=-26)
sign('&', [starve(curve((98, 330, 26), (76, 120, 32), (44, 10, 34), (10, 80, 40), (14, 230, 38), (52, 380, 30), (58, 540, 32), (32, 590, 28), (18, 490, 30), (44, 270, 36), (92, 10, 38)), 0.31, 170, 90, 12)],
     top=620, foot=-28)
sign("'", [blade(line((98, 610, 4), (66, 560, 34), (10, 430, 3)))], [scratch(20, 560, 90, 500)], jag=44, top=612, foot=426)
sign('(', [starve(curve((92, 610, 14), (28, 470, 42), (10, 260, 50), (30, 50, 38), (94, -100, 12)), 0.74, 130, 60, 10)], top=624, foot=-120)
sign(')', [starve(curve((8, 610, 14), (72, 470, 40), (90, 260, 50), (70, 50, 42), (6, -100, 12)), 0.27, 60, 130, 10)], top=624, foot=-120)
sign('*', [line((50, 600, 24), (50, 350, 24)), blade(line((0, 550, 5), (50, 475, 28), (100, 410, 20))), blade(line((2, 410, 24), (50, 475, 28), (100, 550, 5)))], jag=16, top=620, foot=330)
sign('+', [blade(line((50, 460, 10), (50, 250, 34), (50, 50, 28))), blade(line((0, 250, 30), (50, 250, 32), (100, 250, 10)))], jag=14, top=462, foot=36)
sign(',', [blade(line((86, 130, 5), (56, 80, 44), (30, 0, 20), (6, -80, 3)))], [scratch(100, 40, 10, 80)], jag=40, top=130, foot=-90)
sign('-', [blade(line((0, 282, 4), (30, 272, 30), (62, 256, 28), (100, 232, 3))), blade(line((14, 236, 3), (50, 244, 12), (80, 280, 3)))], [scratch(30, 240, 74, 282)], jag=30, top=308, foot=212)
sign('.', [blade(line((96, 100, 5), (56, 54, 42), (8, 10, 5)))], [scratch(10, 90, 60, 60)], jag=34, top=112, foot=-4)
sign('/', [blade(line((100, 610, 3), (72, 430, 30), (50, 300, 32), (30, 150, 22), (0, -50, 3))), blade(line((90, 360, 3), (56, 330, 14), (24, 330, 3)))], [scratch(84, 200, 20, 380)], jag=46, top=612, foot=-60)
sign(':', [blade(line((100, 440, 5), (64, 384, 38), (36, 350, 6))), blade(line((66, 110, 5), (36, 60, 38), (0, 14, 5)))], [scratch(30, 400, 90, 370)], jag=34, top=432, foot=2)
sign(';', [blade(line((100, 440, 5), (72, 384, 38), (44, 350, 6))), blade(line((74, 130, 5), (50, 80, 38), (24, 0, 20), (0, -80, 3)))], [scratch(80, 40, 16, 90)], jag=38, top=432, foot=-90)
sign('<', [blade(line((100, 490, 8), (50, 366, 34), (6, 250, 34))), starve(line((6, 250, 34), (100, 20, 24)), 0.62, 70, 40, 8)], top=508, foot=-8)
sign('=', [blade(line((0, 336, 30), (50, 338, 34), (100, 342, 6))), blade(line((0, 160, 8), (40, 158, 34), (100, 156, 32)))], jag=10, top=376, foot=120)
sign('>', [starve(line((0, 480, 26), (94, 250, 34)), 0.42, 40, 70, 8), blade(line((94, 250, 34), (50, 134, 34), (0, 10, 8)))], top=508, foot=-8)
sign('?', [blade(curve((0, 420, 3), (12, 500, 30), (34, 570, 30), (74, 580, 40), (92, 490, 42), (62, 370, 32), (40, 270, 20), (30, 180, 3))), blade(line((100, 610, 3), (56, 540, 16), (20, 440, 3))),
     blade(line((58, 110, 5), (36, 74, 34), (8, 20, 3)))], [scratch(30, 440, 100, 520), scratch(20, 260, 90, 330)], jag=50, top=618, foot=20)
sign('@', [starve(arc(50, 250, 46, 300, -50, -340, 26, 34, 44, 34, 42, 32), 0.4, 160, 90, 12), arc(56, 250, 18, 130, 0, 360, 30, 24, 34, 24, 30), curve((78, 390, 24), (80, 200, 24), (92, 130, 20))],
     top=580, foot=-84)
sign('[', [blade(line((100, 600, 6), (60, 602, 24), (20, 600, 28))), starve(line((20, 600, 28), (20, -110, 30)), 0.36, 150, 240, 12), line((20, -110, 28), (100, -110, 24))], top=630, foot=-136)
sign('\\', [starve(line((4, 600, 30), (96, -20, 30)), 0.62, 260, 110, 14)], top=624, foot=-44)
sign(']', [line((0, 600, 24), (80, 600, 28)), starve(line((80, 600, 28), (80, -110, 30)), 0.66, 260, 120, 12), blade(line((80, -110, 28), (40, -112, 24), (0, -110, 6)))], top=630, foot=-136)
sign('^', [blade(line((4, 330, 8), (28, 460, 32), (50, 580, 34))), line((50, 580, 32), (96, 330, 28))], top=612, foot=300)
sign('_', [blade(line((0, -80, 34), (60, -78, 30), (100, -76, 8)))], jag=10, top=-34, foot=-124)
sign('`', [blade(line((6, 790, 10), (30, 750, 34), (96, 650, 4)))], jag=20, top=812, foot=640)
sign('{', [curve((100, 610, 18), (50, 580, 30), (44, 420, 34), (36, 290, 26), (0, 250, 14)), starve(curve((0, 250, 14), (36, 210, 26), (44, 80, 34), (50, -80, 30), (100, -110, 18)), 0.45, 90, 130, 10)],
     top=630, foot=-130)
sign('|', [starve(line((50, 620, 32), (50, -120, 32)), 0.36, 60, 130, 12)], top=640, foot=-140)
sign('}', [starve(curve((0, 610, 18), (50, 580, 30), (56, 420, 34), (64, 290, 26), (100, 250, 14)), 0.52, 130, 90, 10), curve((100, 250, 14), (64, 210, 26), (56, 80, 34), (50, -80, 30), (0, -110, 18))],
     top=630, foot=-130)
sign('~', [blade(curve((0, 190, 5), (24, 290, 34), (50, 250, 34), (76, 200, 34), (100, 300, 5)))], jag=12, top=330, foot=176)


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
    worn = Noise(rng, 60)
    jag = options.get('jag', 0)

    def place(stroke):
        """(samples for the melted ink, samples for the sharp points of a starved stroke)."""
        kind, pts = stroke[:2]
        samples = pen_points((kind, [(x0 + inset + x * scale, y, r) for x, y, r in pts]))
        run = [0.0]
        for a, b in zip(samples, samples[1:]):
            run.append(run[-1] + math.dist(a[:2], b[:2]))
        soft, sharp = [], []
        for i, (x, y, r) in enumerate(samples):
            r = (r if melt < 12 else 70 + (r - 70) * (CONTRAST if r > 70 else THINNING)) * (1 + 0.30 * wave * thick.at(x, y))
            for at, before, after, slip in stroke[2] if len(stroke) > 2 else ():
                away = run[i] - at * run[-1]
                left = min(1.0, max(0.0, abs(away) - HOLE) / (before if away < 0 else after))
                a, b = samples[max(0, i - 1)], samples[min(len(samples) - 1, i + 1)]
                long = math.dist(a[:2], b[:2]) or 1.0
                side = slip * (1 - left) ** 2 * (-0.5 if away < 0 else 0.5) / long
                r *= left ** 0.8 * (1 + 0.5 * (1 - left) * worn.at(x, y))
                x, y = x - (b[1] - a[1]) * side, y + (b[0] - a[0]) * side
            dx = wave * (34 * slow.at(x, y) + 3 * fast.at(x, y))
            dy = wave * (24 * slow.at(x + 5000, y) + 3 * fast.at(x + 5000, y))
            x, y = x + dx + jag * torn.at(x, y), y + dy + jag * torn.at(x, y + 3000)
            soft.append((x, y, r))
            if len(stroke) > 2 and r > 3:
                sharp.append((x, y, r * 0.93))
        return soft, sharp

    cols, rows = (int(x1) + 260 - LEFT) // CELL, (TOP - BOTTOM) // CELL
    drawn = [place(s) for s in strokes]
    ink = blur(coverage([p for soft, _ in drawn for p in soft], cols, rows), melt)
    drift, grain = Noise(rng, 120), Noise(rng, 50)
    field = [[v - 0.5 + (wave * (0.15 * drift.at(c * CELL, r * CELL) + 0.03 * grain.at(c * CELL, r * CELL)) if 0.02 < v < 0.98 else 0.0)
              for c, v in enumerate(row)] for r, row in enumerate(ink)]
    points = [p for _, sharp in drawn for p in sharp]
    if points:
        thin = blur(coverage(points, cols, rows), 6)
        field = [[max(f, g - 0.5) if g else f for f, g in zip(a, b)] for a, b in zip(field, thin)]
    knife = [p for s in cuts for p in place(s)[0]]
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
