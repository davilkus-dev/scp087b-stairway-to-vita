"""Test-only DXT decoder and PSNR helpers.

Written from the S3TC / D3D block definitions and deliberately independent of
``tools/assets/dxt.py`` (the encoder), so a mistake in the encoder's idea of the format shows
up as a mismatch. Not used by the game or the pipeline.

Palette: four-colour mode (c0 > c1) uses (2*c0+c1)/3 and (c0+2*c1)/3, three-colour mode
(c0 <= c1) uses (c0+c1)/2 and transparent black; integer divisions truncate. Real GPUs may round
differently by one step; this decoder is the reference the encoder was tuned for.
"""
import math
import struct


def _rgb565(q):
    r5, g6, b5 = q >> 11, (q >> 5) & 63, q & 31
    return ((r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2))


def decode_color_block(block, allow_alpha):
    """8 bytes -> 16 RGBA tuples (row-major). ``allow_alpha``: DXT1 three-colour mode makes
    index 3 transparent (alpha 0); otherwise (DXT5 colour part) it is opaque black."""
    c0, c1, bits = struct.unpack('<HHI', block)
    p0, p1 = _rgb565(c0), _rgb565(c1)
    # DXT1 reads the endpoint order; the DXT5 colour part always uses four colours.
    if c0 > c1 or not allow_alpha:
        pal = [p0 + (255,), p1 + (255,),
               tuple((2 * a + b) // 3 for a, b in zip(p0, p1)) + (255,),
               tuple((a + 2 * b) // 3 for a, b in zip(p0, p1)) + (255,)]
    else:
        pal = [p0 + (255,), p1 + (255,), tuple((a + b) // 2 for a, b in zip(p0, p1)) + (255,),
               (0, 0, 0, 0)]
    return [pal[(bits >> (2 * i)) & 3] for i in range(16)]


def decode_alpha_block(block):
    """8 bytes -> 16 alpha values."""
    a0, a1 = block[0], block[1]
    bits = int.from_bytes(block[2:8], 'little')
    if a0 > a1:
        pal = [a0, a1] + [((8 - k) * a0 + (k - 1) * a1) // 7 for k in range(2, 8)]
    else:
        pal = [a0, a1] + [((6 - k) * a0 + (k - 1) * a1) // 5 for k in range(2, 6)] + [0, 255]
    return [pal[(bits >> (3 * i)) & 7] for i in range(16)]


def decode_level(data, w, h, fmt):
    """Decode one level. ``fmt``: 'dxt1', 'dxt1a' or 'dxt5'. Returns RGBA bytes (w*h*4).
    dxt1 reads index 3 of three-colour blocks as opaque black (RGB_S3TC_DXT1 semantics)."""
    bw, bh = (w + 3) // 4, (h + 3) // 4
    size = 16 if fmt == 'dxt5' else 8
    if len(data) != bw * bh * size:
        raise ValueError(f'level data is {len(data)} bytes, expected {bw * bh * size}')
    out = bytearray(w * h * 4)
    pos = 0
    for by in range(bh):
        for bx in range(bw):
            blk = data[pos:pos + size]
            pos += size
            if fmt == 'dxt5':
                alpha = decode_alpha_block(blk[:8])
                px = [(r, g, b, a) for (r, g, b, _), a in zip(decode_color_block(blk[8:], False),
                                                              alpha)]
            elif fmt == 'dxt1a':
                px = decode_color_block(blk, True)
            else:
                px = [(r, g, b, 255) for r, g, b, _ in decode_color_block(blk, True)]
            for i, p in enumerate(px):
                x, y = bx * 4 + (i & 3), by * 4 + (i >> 2)
                if x < w and y < h:
                    o = (y * w + x) * 4
                    out[o:o + 4] = bytes(p)
    return bytes(out)


def psnr(a, b):
    """PSNR in dB of two equal-length byte strings (peak 255); inf if identical."""
    if len(a) != len(b):
        raise ValueError('length mismatch')
    se = sum((x - y) ** 2 for x, y in zip(a, b))
    if se == 0:
        return math.inf
    return 10.0 * math.log10(255.0 * 255.0 * len(a) / se)


def psnr_rgba(source, decoded, fmt):
    """(rgb_psnr, alpha_psnr or None) between the encoder input and the decoded level.

    RGB is compared on the pixels that are visible: all of them for DXT1, the opaque ones for
    DXT1A (alpha >= 128) and those with alpha > 0 for DXT5 (the encoder ignores colours under
    fully transparent pixels). Alpha is compared exactly for DXT1A and by PSNR for DXT5.
    """
    rgb_a, rgb_b = bytearray(), bytearray()
    for i in range(0, len(source), 4):
        sa = source[i + 3]
        visible = fmt == 'dxt1' or (fmt == 'dxt1a' and sa >= 128) or (fmt == 'dxt5' and sa > 0)
        if visible:
            rgb_a += source[i:i + 3]
            rgb_b += decoded[i:i + 3]
    rgb = psnr(bytes(rgb_a), bytes(rgb_b)) if rgb_a else math.inf
    if fmt == 'dxt5':
        return rgb, psnr(source[3::4], decoded[3::4])
    if fmt == 'dxt1a':
        want = bytes(255 if x >= 128 else 0 for x in source[3::4])
        return rgb, psnr(want, decoded[3::4])
    return rgb, None
