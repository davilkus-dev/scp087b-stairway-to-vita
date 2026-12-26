#!/usr/bin/env python3
"""Draw the save icon tools/art_sources/save_icon.png: the small picture shown in a corner of the screen while a save is written.

Original artwork, drawn from numbers here (no source picture, no font, no text): worn chalk treads run down a dark stairwell to a lit
doorway, somebody stands in it and throws a shadow up the steps. It is made for ONE size, 64x64 pixels at 1:1 on the 960x544 screen:

  * a soot smudge (nearly black, soft uneven edge) lies under everything, so the picture reads on a white-out as well as in the dark;
  * the light parts are few and thick (four treads, one door), because the panel shows 220 pixels per inch;
  * wear and wobble come from value noise over an integer hash, so every run gives the same picture;
  * each pixel is the average of SAMPLES x SAMPLES points, colour weighted by alpha, saved as RGBA with straight (not premultiplied) alpha,
    which is what the 2D painter blends (SRC_ALPHA, ONE_MINUS_SRC_ALPHA).

The asset pipeline (tools/assets/port_images.py) stores it as `gfx/save_icon.png.img` (DXT5) in menu.pak. The game only pulses its alpha.

Usage (from the repository root; Pillow needed, builds do not run it):  python3 tools/make_save_icon.py [--check]
--check draws the picture again and exits 1 if the committed file is not that picture (a difference of 2 levels is allowed: the last
digit of exp and hypot may differ between C libraries).
"""
import math
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
TARGET = ROOT / 'tools/art_sources/save_icon.png'
SIZE = 64
SAMPLES = 5
TOLERANCE = 2

SOOT = (7, 7, 8)
CHALK = (208, 203, 190)
WARM_CHALK = (240, 184, 116)
DOOR_EDGE = (176, 108, 54)
DOOR_CORE = (250, 216, 158)
GLOW = (226, 144, 70)
FIGURE = (12, 9, 8)

CENTRE = 32.0
DOOR = ((25.0, 8.5), (39.0, 8.5), (39.0, 29.0), (25.0, 29.0))
# One tread: top, thickness, half width at the top, how much wider each side is at the bottom. Far to near.
TREADS = ((31.2, 2.3, 9.4, 0.7), (35.8, 2.8, 12.2, 0.9), (41.4, 3.4, 15.4, 1.2), (48.2, 4.3, 18.4, 1.5))
# The somebody in the doorway: the head is an ellipse, the body a polygon; the feet stand on the sill.
HEAD = (32.3, 14.6, 1.6, 2.0)   # x, y, half width, half height
BODY = ((31.7, 16.0), (32.9, 16.0), (33.1, 17.4), (34.7, 18.7), (35.1, 24.5), (34.1, 24.8), (33.5, 29.6), (31.1, 29.6), (30.5, 24.8),
        (29.5, 24.5), (29.9, 18.7), (31.5, 17.4))


def lattice(ix, iy, seed):
    """0..1, a hash of a lattice point (32-bit integer arithmetic)."""
    n = (ix * 374761393 + iy * 668265263 + seed * 1274126177) & 0xffffffff
    n = ((n ^ (n >> 13)) * 1103515245) & 0xffffffff
    n = ((n ^ (n >> 16)) * 668265263) & 0xffffffff
    return ((n ^ (n >> 15)) & 0xffff) / 65535.0


def noise(x, y, seed):
    """Value noise, 0..1, one lattice cell per unit."""
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    top = lattice(ix, iy, seed) * (1 - fx) + lattice(ix + 1, iy, seed) * fx
    bottom = lattice(ix, iy + 1, seed) * (1 - fx) + lattice(ix + 1, iy + 1, seed) * fx
    return top * (1 - fy) + bottom * fy


def step(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def distance(x, y, corners):
    """Signed distance to a polygon, negative inside."""
    best, inside = 1e9, False
    for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
        dx, dy = bx - ax, by - ay
        t = min(1.0, max(0.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
        if (ay > y) != (by > y) and x < dx * (y - ay) / dy + ax:
            inside = not inside
    return -best if inside else best


def paint(under, colour, alpha):
    """``colour`` over the premultiplied (r, g, b, a) ``under``."""
    k = 1 - alpha
    return tuple(c * alpha + u * k for c, u in zip(colour, under)) + (alpha + under[3] * k,)


def smudge(x, y):
    """How much soot lies here, 0..1: a rounded square that fades out unevenly and is gone before the picture's edge."""
    u, v = abs(x - CENTRE) / 32.0, abs(y - CENTRE) / 32.0
    r = (u ** 2.4 + v ** 2.4) ** (1 / 2.4) + (noise(x * 0.13, y * 0.13, 40) - 0.5) * 0.11 + (noise(x * 0.4, y * 0.4, 41) - 0.5) * 0.05
    return 1 - step(0.66, 0.97, r)


def sample(x, y):
    """The premultiplied colour (0..255, alpha 0..1) of one point."""
    # the hand that drew it was not steady: the shapes are looked up at a slightly shifted place
    wx = x + (noise(x * 0.16, y * 0.16, 1) - 0.5) * 1.1 + (noise(x * 0.6, y * 0.6, 3) - 0.5) * 0.55
    wy = y + (noise(x * 0.16, y * 0.16, 2) - 0.5) * 1.1 + (noise(x * 0.6, y * 0.6, 4) - 0.5) * 0.55
    grain = 0.5 * noise(x * 0.5, y * 0.8, 20) + 0.5 * noise(x, y * 1.5, 21)
    soot = smudge(x, y)
    colour = paint((0.0, 0.0, 0.0, 0.0), SOOT, 0.9 * soot)

    # the doorway: glow on the soot, then the light, dirty at the lintel and the jambs
    colour = paint(colour, GLOW, 0.36 * math.exp(-max(0.0, distance(x, y, DOOR)) / 3.0) * soot)
    d = distance(wx, wy, DOOR)
    down = (wy - DOOR[0][1]) / (DOOR[2][1] - DOOR[0][1])
    light = mix(DOOR_EDGE, DOOR_CORE, step(0.0, 0.6, 0.12 - d / 3.2))
    light = mix(light, DOOR_EDGE, 0.5 * max(0.0, 1 - 2.0 * down))
    light = mix(light, SOOT, 0.22 * (1 - grain))
    colour = paint(colour, light, 1 - step(-0.4, 0.4, d))

    # the somebody, drawn with a steadier hand: at this size a wobble turns a head into a hat
    fx, fy = x + 0.3 * (wx - x), y + 0.3 * (wy - y)
    hx, hy, hw, hh = HEAD
    head = 1 - step(0.85, 1.2, math.hypot((fx - hx) / hw, (fy - hy) / hh))
    body = 1 - step(-0.2, 0.4, distance(fx, fy, BODY))
    colour = paint(colour, FIGURE, 0.97 * max(head, body))

    # the treads: warm near the door, bare chalk near the viewer, broken at the ends, the shadow down the middle
    for i, (top, thick, half, flare) in enumerate(TREADS):
        if not top - 2 < y < top + thick + 2:
            continue
        near = i / (len(TREADS) - 1)
        shape = ((CENTRE - half, top), (CENTRE + half, top), (CENTRE + half + flare, top + thick), (CENTRE - half - flare, top + thick))
        worn = 0.15 * (abs(x - CENTRE) / (half + flare)) ** 4
        ink = (1 - step(-0.25, 0.45, distance(wx, wy, shape))) * step(0.16 + worn, 0.33 + worn, grain)
        warmth = 0.8 * (1 - near) ** 1.2 * math.exp(-((x - CENTRE) / 14.0) ** 2)
        chalk = mix(CHALK, WARM_CHALK, warmth)
        shadow = 0.62 * (1 - near) * (1 - step(0.5, 1.0, abs(wx - HEAD[0]) / (2.6 + 1.6 * near)))
        chalk = mix(chalk, SOOT, shadow + 0.12 * (1 - grain))
        colour = paint(colour, chalk, ink)
    return colour


def build():
    pixels = []
    for y in range(SIZE):
        for x in range(SIZE):
            total = [0.0, 0.0, 0.0, 0.0]
            for j in range(SAMPLES):
                for i in range(SAMPLES):
                    for k, value in enumerate(sample(x + (i + 0.5) / SAMPLES, y + (j + 0.5) / SAMPLES)):
                        total[k] += value
            alpha = round(255 * total[3] / SAMPLES ** 2)
            pixels.append(tuple(min(255, round(c / total[3])) for c in total[:3]) + (alpha,) if alpha else (0, 0, 0, 0))
    image = Image.new('RGBA', (SIZE, SIZE))
    image.putdata(pixels)
    return image


def check():
    name = TARGET.relative_to(ROOT)
    with Image.open(TARGET) as im:
        size, mode, data = im.size, im.mode, im.tobytes()
    if (size, mode) != ((SIZE, SIZE), 'RGBA'):
        print(f'{name}: {size[0]}x{size[1]} mode {mode}, wanted {SIZE}x{SIZE} RGBA: BAD')
        return False
    worst = max(abs(a - b) for a, b in zip(data, build().tobytes()))
    ok = worst <= TOLERANCE
    print(f'{name}: {SIZE}x{SIZE} RGBA, {TARGET.stat().st_size} bytes, largest difference from the script {worst}: {"ok" if ok else "BAD"}')
    return ok


if __name__ == '__main__':
    if '--check' not in sys.argv[1:]:
        build().save(TARGET, optimize=True)
        print(f'wrote {TARGET.relative_to(ROOT)}')
    sys.exit(0 if check() else 1)
