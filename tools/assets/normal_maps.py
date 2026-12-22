"""The two normal maps of the original that its code never loads (OB-002, D-183): GFX/bump.jpg and GFX/brickwallbump.jpg.

``bumpmapping.bb`` is included (game.bb:480) but ``InitBump`` is never called. The port draws the relief with its own baked shader
(``world_ffp_bump``), so the two files ship as textures of the game pack, stored for that shader.

Both are tangent-space normal maps with the same convention: red = x along +U, green = y along +V (down in the picture), mortar
recessed (checked by integrating them into a height field, tests/test_bump.py). Only x and y are stored: the shader rebuilds z,
and the blue channel of bump.jpg is not a normal's z at all (its mean length is 0.44).

Entry ``<path>.nm``: DXT5 with x in ALPHA and y in GREEN (red and blue 0). The two values then do not share a colour block, which
a DXT1 normal map would (bad blocks along every mortar edge). Size by Blitz's rule for a texture (next power of two, nearest
stretch: 300 -> 512 for bump.jpg). The header flags are RGB | MIPMAP: the alpha is data, not Blitz's ALPHA flag, so nothing
treats the entry as transparent.

Mip chain (D-188): a box filter of the slopes of level 0 in floating point, and every level, level 0 included, shifted so that
the mean of x and of y is 127.5 (zero slope), before and after compression. Blitz's mip chain rounds every level down, which
tilts the far levels by up to -0.016; with the stronger relief that shows as a wall that is darker far away.
"""
import struct

from . import dxt, textures, uses

# normalised path -> where it is used, for the manifest
NORMAL_MAPS = {
    'gfx/bump.jpg': 'port: normal map of brickwall.jpg (OB-002, D-183)',
    'gfx/brickwallbump.jpg': 'port: normal map drawn on brickwall_a2.jpg (OB-002, D-183)',
}
FLAGS = uses.TEX_RGB | uses.TEX_MIPMAP


def swizzle(rgba):
    """RGBA of a normal map -> (0, y, 0, x). Alpha is at least 1: the DXT5 encoder ignores the colour under alpha 0."""
    out = bytearray(len(rgba))
    out[1::4] = rgba[1::4]
    out[3::4] = bytes(max(1, x) for x in rgba[0::4])
    return bytes(out)


def level0(source):
    """(rgba, width, height) of level 0 before compression."""
    rgba, w, h, _trans = textures.decode(source)
    tw, th = textures.texture_size(w, h)
    return swizzle(textures.fit(rgba, w, h, tw, th)), tw, th, (w, h)


def _to_bytes(values, width, shift):
    """Floats around 127.5 as bytes, shifted by `shift`; halves are rounded up and down in turn, so rounding adds no mean.
    At least 1: the DXT5 encoder ignores the colour under alpha 0."""
    return bytes(max(1, min(255, int(v + shift + (0.25 if ((i % width) + i // width) & 1 else 0.75))))
                 for i, v in enumerate(values))


def _means(data, w, h):
    """Mean (x, y) bytes of one compressed level, as sampled: alpha and green of the DXT5 blocks inside w x h."""
    total_x = total_y = 0
    bw = (w + 3) // 4
    for b in range(len(data) // 16):
        a0, a1, bits = data[b * 16], data[b * 16 + 1], int.from_bytes(data[b * 16 + 2:b * 16 + 8], 'little')
        if a0 > a1:
            alpha = [a0, a1] + [((8 - k) * a0 + (k - 1) * a1) // 7 for k in range(2, 8)]
        else:
            alpha = [a0, a1] + [((6 - k) * a0 + (k - 1) * a1) // 5 for k in range(2, 6)] + [0, 255]
        c0, c1, codes = struct.unpack_from('<HHI', data, b * 16 + 8)
        g0, g1 = [((g << 2) | (g >> 4)) for g in ((c0 >> 5) & 63, (c1 >> 5) & 63)]
        green = [g0, g1, (2 * g0 + g1) // 3, (g0 + 2 * g1) // 3]
        for i in range(16):
            if (b % bw) * 4 + i % 4 < w and (b // bw) * 4 + i // 4 < h:
                total_x += alpha[(bits >> (3 * i)) & 7]
                total_y += green[(codes >> (2 * i)) & 3]
    return total_x / (w * h), total_y / (w * h)


def _centred_level(fx, fy, w, h):
    """The RGBA level to compress: x and y with their means at 127.5 after DXT5 (the best of three tries)."""
    shift_x = 127.5 - sum(fx) / len(fx)
    shift_y = 127.5 - sum(fy) / len(fy)
    best = None
    error_x = error_y = 0.0
    for _ in range(3):
        shift_x, shift_y = shift_x - error_x, shift_y - error_y
        rgba = bytearray(w * h * 4)
        rgba[1::4] = _to_bytes(fy, w, shift_y)
        rgba[3::4] = _to_bytes(fx, w, shift_x)
        mean_x, mean_y = _means(dxt.encode_level(bytes(rgba), w, h, dxt.FORMAT_DXT5), w, h)
        error_x, error_y = mean_x - 127.5, mean_y - 127.5
        if best is None or abs(error_x) + abs(error_y) < best[0]:
            best = (abs(error_x) + abs(error_y), bytes(rgba))
    return best[1]


def _halve(f, w, h):
    w2, h2 = max(1, w // 2), max(1, h // 2)
    sx, sy = (2 if w > 1 else 1), (2 if h > 1 else 1)
    return [sum(f[(y * sy + j) * w + x * sx + i] for j in range(sy) for i in range(sx)) / (sx * sy)
            for y in range(h2) for x in range(w2)], w2, h2


def mip_chain(rgba, w, h):
    """[(rgba, w, h)] down to 1 x 1 from level 0 (``level0``)."""
    fx, fy = [float(v) for v in rgba[3::4]], [float(v) for v in rgba[1::4]]
    levels = []
    while True:
        levels.append((_centred_level(fx, fy, w, h), w, h))
        if w == 1 and h == 1:
            return levels
        fx = _halve(fx, w, h)[0]
        fy, w, h = _halve(fy, w, h)


def convert(source, base):
    """The entry dict of ``textures.convert_file``'s kind for the normal map whose key is ``base``."""
    rgba, tw, th, source_size = level0(source)
    levels = mip_chain(rgba, tw, th)
    data = textures.build_entry(dxt.FORMAT_DXT5, FLAGS, source_size, levels)
    return {'data': data, 'width': tw, 'height': th, 'format': dxt.FORMAT_DXT5, 'mips': len(levels), 'flags': FLAGS,
            'source_width': source_size[0], 'source_height': source_size[1], 'path': f'{base}.nm', 'kind': 'normalmap'}
