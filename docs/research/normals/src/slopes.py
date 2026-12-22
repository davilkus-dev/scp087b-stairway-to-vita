#!/usr/bin/env python3
"""How steep the shipped normal maps are per mip level, and how the slopes go with the wall's own brightness.

    python3 slopes.py WORK       # reads WORK/assets/game.pak, writes ../results/slopes.json

The second number matters for the mean brightness: both wall pictures are photos, and on wall 1 the texels whose slope
faces up are lighter than the rest, so a light from above brightens the wall a little on average (cancelled by `tone`).
"""
import json
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
sys.dont_write_bytecode = True

import dxt_decode  # noqa: E402
from assets import dxt, pack, textures  # noqa: E402

WALLS = (('gfx/brickwall.jpg.t9', 'gfx/bump.jpg.nm', 1.0, 0.0), ('gfx/brickwall_a2.jpg.t9', 'gfx/brickwallbump.jpg.nm', 28 / 26, 0.0183))


def levels(entry, count):
    header, body = textures.parse_entry(entry['data'])
    fmt, kind = (dxt.FORMAT_DXT5, 'dxt5') if header['format'] == dxt.FORMAT_DXT5 else (dxt.FORMAT_DXT1, 'dxt1')
    w, h, out, offset = entry['meta0'], entry['meta1'], [], 0
    for _ in range(count):
        size = dxt.level_size(w, h, fmt)
        out.append((dxt_decode.decode_level(body[offset:offset + size], w, h, kind), w, h))
        offset += size
        w, h = max(1, w // 2), max(1, h // 2)
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    entries = {e['path']: e for e in pack.read_pack(Path(sys.argv[1]) / 'assets/game.pak')[1]}
    result = {}
    for wall, normal, scale_v, offset_v in WALLS:
        rows = result[normal] = []
        colour = levels(entries[wall], 6)
        for mip, (rgba, w, h) in enumerate(levels(entries[normal], 5)):
            xs = [rgba[i] / 255 * 2 - 1 for i in range(3, len(rgba), 4)]
            ys = [rgba[i] / 255 * 2 - 1 for i in range(1, len(rgba), 4)]
            magnitude = sorted(math.hypot(x, y) for x, y in zip(xs, ys))
            # the wall's level with the same number of texels per unit is one below (1024 against 512 px)
            tex, tw, th = colour[mip + 1]
            total = sum_x = sum_y = 0.0
            for j in range(th):
                fy = (j + 0.5) / th * scale_v + offset_v
                for i in range(tw):
                    light = sum(tex[(j * tw + i) * 4:(j * tw + i) * 4 + 3]) / 3
                    px, py = (i + 0.5) / tw * w - 0.5, fy * h - 0.5
                    x0, y0 = math.floor(px), math.floor(py)
                    ax, ay = px - x0, py - y0
                    sx = sy = 0.0
                    for dx, dy, k in ((0, 0, (1 - ax) * (1 - ay)), (1, 0, ax * (1 - ay)), (0, 1, (1 - ax) * ay), (1, 1, ax * ay)):
                        n = ((y0 + dy) % h) * w + (x0 + dx) % w
                        sx += xs[n] * k
                        sy += ys[n] * k
                    total += light
                    sum_x += light * sx
                    sum_y += light * sy
            rows.append({'mip': mip, 'size': w, 'medianSlope': round(magnitude[len(magnitude) // 2], 3),
                         'p90Slope': round(magnitude[int(len(magnitude) * 0.9)], 3),
                         'rmsX': round(math.sqrt(sum(x * x for x in xs) / len(xs)), 3),
                         'rmsY': round(math.sqrt(sum(y * y for y in ys) / len(ys)), 3),
                         'meanX': round(sum(xs) / len(xs), 4), 'meanY': round(sum(ys) / len(ys), 4),
                         'meanSquare': round(sum(m * m for m in magnitude) / len(magnitude), 4),
                         'brightnessWeightedSlopeX': round(sum_x / total, 4), 'brightnessWeightedSlopeY': round(sum_y / total, 4)})
            print(normal, rows[-1])
    (HERE.parent / 'results/slopes.json').write_text(json.dumps(result, indent=1) + '\n')


if __name__ == '__main__':
    main()
