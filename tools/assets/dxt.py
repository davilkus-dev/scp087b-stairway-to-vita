"""Deterministic DXT1 / DXT1 (1-bit alpha) / DXT5 encoder in plain Python (D-121).

Input is RGBA8, top row first. Output is the usual block stream: 4x4 pixel blocks in row-major
block order, top block row first; a 4x4 block is 8 bytes (DXT1) or 16 bytes (DXT5, alpha block
first). Sizes that are not a multiple of 4 are padded by repeating the last row and column.

Colour block (all formats), little endian: u16 c0, u16 c1 (RGB565), u32 indices, two bits per
pixel in row-major order, pixel 0 in the lowest bits.
    c0 > c1   four colours: c0, c1, (2*c0+c1)/3, (c0+2*c1)/3         (integer division)
    c0 <= c1  three colours: c0, c1, (c0+c1)/2, and index 3 = transparent black (DXT1 only)
RGB565 is expanded to 8 bits by bit replication. The encoder never writes a three-colour block
unless a pixel is transparent, so plain DXT1 data (no alpha) can be read as ``RGB_S3TC_DXT1``.

Algorithm per block (all integer or IEEE double arithmetic, no libm, so the output is the same
on every machine):
  1. a solid block takes the exact-match tables (``_SOLID5``, ``_SOLID6``);
  2. otherwise the endpoints come from the principal axis of the block's colours (power
     iteration on the covariance matrix, projection of the extremes onto the axis);
  3. pixels are assigned to the nearest of the palette colours along the endpoint axis;
  4. up to two least-squares refinements of the endpoints from the assignment, each kept only
     if the squared error drops.
The result is not the optimum (no exhaustive cluster fit) but is stable and fast enough in pure
Python; tests measure PSNR against the source (tests/test_textures.py).
"""
from operator import mul
from struct import pack

FORMAT_DXT1, FORMAT_DXT1A, FORMAT_DXT5 = 0, 1, 2
BLOCK_BYTES = {FORMAT_DXT1: 8, FORMAT_DXT1A: 8, FORMAT_DXT5: 16}
FORMAT_NAMES = {FORMAT_DXT1: 'dxt1', FORMAT_DXT1A: 'dxt1a', FORMAT_DXT5: 'dxt5'}

_EXP5 = [(i << 3) | (i >> 2) for i in range(32)]
_EXP6 = [(i << 2) | (i >> 4) for i in range(64)]
_SHIFT2 = [2 * i for i in range(16)]
_LUT4 = (1, 3, 2, 0)      # number of thresholds passed -> palette index (4-colour mode)
_LUT3 = (0, 2, 1)         # same for the 3-colour mode (axis points from c0 to c1)
_W4 = (3, 0, 2, 1)        # weight of c0, in thirds, per palette index
_W3 = (2, 0, 1)           # weight of c0, in halves, per palette index (0..2)
_Q5 = 31.0 / 255.0
_Q6 = 63.0 / 255.0


def expand565(q):
    """Packed RGB565 -> (r, g, b) 8-bit by bit replication."""
    return _EXP5[q >> 11], _EXP6[(q >> 5) & 63], _EXP5[q & 31]


def _solid_table(expand, bits):
    """For every target value v: (c0, c1) channel values whose index-2 colour (2*c0+c1)/3 is
    nearest to v. Pairs with c0 == c1 are tried first so exactly representable values come out
    as a single colour."""
    n = 1 << bits
    reach = {}
    for a in range(n):
        reach.setdefault(expand[a], (a, a))
    for d in range(1, n):
        for a in range(n):
            for b in (a - d, a + d):
                if 0 <= b < n:
                    reach.setdefault((2 * expand[a] + expand[b]) // 3, (a, b))
    keys = sorted(reach)
    table = []
    for v in range(256):
        best = min(keys, key=lambda m: (abs(m - v), m))
        table.append(reach[best])
    return table


_SOLID5 = _solid_table(_EXP5, 5)
_SOLID6 = _solid_table(_EXP6, 6)


def _q565(rf, gf, bf):
    """Nearest RGB565 value for float channel values (clamped to 0..255)."""
    rf = 0.0 if rf < 0 else 255.0 if rf > 255 else rf
    gf = 0.0 if gf < 0 else 255.0 if gf > 255 else gf
    bf = 0.0 if bf < 0 else 255.0 if bf > 255 else bf
    return (int(rf * _Q5 + 0.5) << 11) | (int(gf * _Q6 + 0.5) << 5) | int(bf * _Q5 + 0.5)


def _solid_block(r, g, b):
    """Exact-match block for a single colour (r, g, b in 0..255)."""
    r0, r1 = _SOLID5[r]
    g0, g1 = _SOLID6[g]
    b0, b1 = _SOLID5[b]
    c0 = (r0 << 11) | (g0 << 5) | b0
    c1 = (r1 << 11) | (g1 << 5) | b1
    if c0 == c1:
        return pack('<HHI', c0, c1, 0)
    # Every pixel uses the (2*c0+c1)/3 colour; swapped, that is index 3.
    if c0 < c1:
        return pack('<HHI', c1, c0, 0xFFFFFFFF)
    return pack('<HHI', c0, c1, 0xAAAAAAAA)


def _axis_endpoints(r, g, b, n):
    """Line endpoints (floats) along the principal axis of n colours, or None if flat."""
    sr, sg, sb = sum(r), sum(g), sum(b)
    cxx = n * sum(map(mul, r, r)) - sr * sr
    cxy = n * sum(map(mul, r, g)) - sr * sg
    cxz = n * sum(map(mul, r, b)) - sr * sb
    cyy = n * sum(map(mul, g, g)) - sg * sg
    cyz = n * sum(map(mul, g, b)) - sg * sb
    czz = n * sum(map(mul, b, b)) - sb * sb
    for sx, sy, sz in ((1, 1, 1), (1, 2, 4)):
        vx = cxx * sx + cxy * sy + cxz * sz
        vy = cxy * sx + cyy * sy + cyz * sz
        vz = cxz * sx + cyz * sy + czz * sz
        if vx or vy or vz:
            break
    else:
        return None
    for _ in range(4):
        m = max(abs(vx), abs(vy), abs(vz))
        vx, vy, vz = vx / m, vy / m, vz / m
        vx, vy, vz = (cxx * vx + cxy * vy + cxz * vz, cxy * vx + cyy * vy + cyz * vz,
                      cxz * vx + cyz * vy + czz * vz)
        if not (vx or vy or vz):
            return None
    m = max(abs(vx), abs(vy), abs(vz))
    vx, vy, vz = vx / m, vy / m, vz / m
    mx, my, mz = sr / n, sg / n, sb / n
    ts = [x * vx + y * vy + z * vz for x, y, z in zip(r, g, b)]
    tm = mx * vx + my * vy + mz * vz
    aa = vx * vx + vy * vy + vz * vz
    klo, khi = (min(ts) - tm) / aa, (max(ts) - tm) / aa
    return ((mx + vx * klo, my + vy * klo, mz + vz * klo),
            (mx + vx * khi, my + vy * khi, mz + vz * khi))


def _indices4(r, g, b, e0, e1):
    """Palette indices (4-colour mode) for pixels, e0/e1 the expanded c0/c1 (e0 != e1)."""
    dr, dg, db = e0[0] - e1[0], e0[1] - e1[1], e0[2] - e1[2]
    s1 = e1[0] * dr + e1[1] * dg + e1[2] * db
    span = e0[0] * dr + e0[1] * dg + e0[2] * db - s1
    t1, t3, t5 = 6 * s1 + span, 6 * s1 + 3 * span, 6 * s1 + 5 * span
    dr, dg, db = 6 * dr, 6 * dg, 6 * db
    lut = _LUT4
    return [lut[(u >= t1) + (u >= t3) + (u >= t5)]
            for u in [x * dr + y * dg + z * db for x, y, z in zip(r, g, b)]]


def _indices3(r, g, b, e0, e1):
    """Palette indices (3-colour mode, e0 below e1 along the axis) for opaque pixels."""
    dr, dg, db = e1[0] - e0[0], e1[1] - e0[1], e1[2] - e0[2]
    s0 = e0[0] * dr + e0[1] * dg + e0[2] * db
    span = e1[0] * dr + e1[1] * dg + e1[2] * db - s0
    t1, t3 = 4 * s0 + span, 4 * s0 + 3 * span
    dr, dg, db = 4 * dr, 4 * dg, 4 * db
    lut = _LUT3
    return [lut[(u >= t1) + (u >= t3)]
            for u in [x * dr + y * dg + z * db for x, y, z in zip(r, g, b)]]


def _palette4(e0, e1):
    p2 = tuple((2 * a + c) // 3 for a, c in zip(e0, e1))
    p3 = tuple((a + 2 * c) // 3 for a, c in zip(e0, e1))
    return (e0, e1, p2, p3)


def _palette3(e0, e1):
    return (e0, e1, tuple((a + c) // 2 for a, c in zip(e0, e1)))


def _error(r, g, b, idx, pal):
    pr = [p[0] for p in pal]
    pg = [p[1] for p in pal]
    pb = [p[2] for p in pal]
    return sum([(x - pr[k]) ** 2 + (y - pg[k]) ** 2 + (z - pb[k]) ** 2
                for x, y, z, k in zip(r, g, b, idx)])


def _refine(r, g, b, sums, idx, weights, levels):
    """Least-squares endpoints (floats) for the given assignment, or None if singular.

    ``weights[k]`` is the weight of c0 for palette index k in units of 1/``levels``.
    """
    ws = [weights[k] for k in idx]
    aa = sum(map(mul, ws, ws))
    ab = sum([w * (levels - w) for w in ws])
    bb = sum([(levels - w) ** 2 for w in ws])
    det = aa * bb - ab * ab
    if det == 0:
        return None
    c0, c1 = [], []
    for ch, total in zip((r, g, b), sums):
        xa = sum(map(mul, ws, ch))
        xb = levels * total - xa
        c0.append(levels * (bb * xa - ab * xb) / det)
        c1.append(levels * (aa * xb - ab * xa) / det)
    return c0, c1


def _fit4(r, g, b):
    """Best-effort 4-colour fit of the colours r, g, b (bytes). Returns (c0, c1, idx) with
    c0 > c1 as packed RGB565, or (q, q, idx) when the endpoints collapse onto one colour."""
    n = len(r)
    ends = _axis_endpoints(r, g, b, n)
    if ends is None:
        q = _q565(sum(r) / n, sum(g) / n, sum(b) / n)
        return q, q, [0] * n
    q0, q1 = _q565(*ends[1]), _q565(*ends[0])
    if q0 == q1:
        return q0, q0, [0] * n
    if q0 < q1:
        q0, q1 = q1, q0
    e0, e1 = expand565(q0), expand565(q1)
    idx = _indices4(r, g, b, e0, e1)
    err = _error(r, g, b, idx, _palette4(e0, e1))
    sums = (sum(r), sum(g), sum(b))
    for _ in range(2):
        if err == 0:
            break
        ends = _refine(r, g, b, sums, idx, _W4, 3)
        if ends is None:
            break
        n0, n1 = _q565(*ends[0]), _q565(*ends[1])
        if n0 < n1:
            n0, n1 = n1, n0
        if n0 == n1 or (n0, n1) == (q0, q1):
            break
        ne0, ne1 = expand565(n0), expand565(n1)
        nidx = _indices4(r, g, b, ne0, ne1)
        nerr = _error(r, g, b, nidx, _palette4(ne0, ne1))
        if nerr >= err:
            break
        q0, q1, idx, err = n0, n1, nidx, nerr
    return q0, q1, idx


def _fit3(r, g, b):
    """3-colour fit (c0 <= c1 packed RGB565) of opaque pixels; returns (c0, c1, idx) with
    palette indices 0 (c0), 1 (c1), 2 (middle)."""
    n = len(r)
    ends = _axis_endpoints(r, g, b, n)
    if ends is None:
        q = _q565(sum(r) / n, sum(g) / n, sum(b) / n)
        return q, q, [0] * n
    q0, q1 = _q565(*ends[0]), _q565(*ends[1])
    if q0 == q1:
        return q0, q0, [0] * n
    if q0 > q1:
        q0, q1 = q1, q0
    e0, e1 = expand565(q0), expand565(q1)
    idx = _indices3(r, g, b, e0, e1)
    err = _error(r, g, b, idx, _palette3(e0, e1))
    sums = (sum(r), sum(g), sum(b))
    for _ in range(2):
        if err == 0:
            break
        ends = _refine(r, g, b, sums, idx, _W3, 2)
        if ends is None:
            break
        n0, n1 = _q565(*ends[0]), _q565(*ends[1])
        if n0 > n1:
            n0, n1 = n1, n0
        if n0 == n1 or (n0, n1) == (q0, q1):
            break
        ne0, ne1 = expand565(n0), expand565(n1)
        nidx = _indices3(r, g, b, ne0, ne1)
        nerr = _error(r, g, b, nidx, _palette3(ne0, ne1))
        if nerr >= err:
            break
        q0, q1, idx, err = n0, n1, nidx, nerr
    return q0, q1, idx


def _pack_indices(idx):
    return sum(map(lambda k, s: k << s, idx, _SHIFT2))


def _color_block(r, g, b):
    """Opaque colour block (8 bytes) for 16 pixels, four-colour mode (or solid c0 == c1)."""
    if min(r) == max(r) and min(g) == max(g) and min(b) == max(b):
        return _solid_block(r[0], g[0], b[0])
    q0, q1, idx = _fit4(r, g, b)
    return pack('<HHI', q0, q1, _pack_indices(idx))


def _color_block_subset(r, g, b, keep):
    """Colour block that is fitted to the pixels ``keep`` only (the others, e.g. fully
    transparent ones, just take the nearest palette entry)."""
    fr = bytes([r[i] for i in keep])
    fg = bytes([g[i] for i in keep])
    fb = bytes([b[i] for i in keep])
    if min(fr) == max(fr) and min(fg) == max(fg) and min(fb) == max(fb):
        return _solid_block(fr[0], fg[0], fb[0])
    q0, q1, _ = _fit4(fr, fg, fb)
    if q0 == q1:
        return pack('<HHI', q0, q1, 0)
    idx = _indices4(r, g, b, expand565(q0), expand565(q1))
    return pack('<HHI', q0, q1, _pack_indices(idx))


def _color_block_1bit(r, g, b, alpha):
    """DXT1 block with 1-bit alpha (alpha < 128 is transparent)."""
    keep = [i for i in range(16) if alpha[i] >= 128]
    if len(keep) == 16:
        return _color_block(r, g, b)
    if not keep:
        return pack('<HHI', 0, 0, 0xFFFFFFFF)
    fr = bytes([r[i] for i in keep])
    fg = bytes([g[i] for i in keep])
    fb = bytes([b[i] for i in keep])
    q0, q1, fidx = _fit3(fr, fg, fb)
    idx = [3] * 16
    for k, i in enumerate(keep):
        idx[i] = fidx[k]
    return pack('<HHI', q0, q1, _pack_indices(idx))


_AMAP = (1, 7, 6, 5, 4, 3, 2, 0)   # linear level 0..7 from a1 up to a0 -> 3-bit index


def _alpha_palette8(a0, a1):
    return [a0, a1] + [((8 - k) * a0 + (k - 1) * a1) // 7 for k in range(2, 8)]


def _alpha_palette6(a0, a1):
    return [a0, a1] + [((6 - k) * a0 + (k - 1) * a1) // 5 for k in range(2, 6)] + [0, 255]


def _alpha_error(a, idx, pal):
    return sum([(x - pal[k]) ** 2 for x, k in zip(a, idx)])


def _alpha_block(a):
    """DXT5 alpha block (8 bytes) for 16 alpha values."""
    hi, lo = max(a), min(a)
    if hi == lo:
        return bytes([hi, hi]) + b'\0' * 6
    span = hi - lo
    half = span // 2
    idx8 = [_AMAP[((x - lo) * 7 + half) // span] for x in a]
    best = (_alpha_error(a, idx8, _alpha_palette8(hi, lo)), hi, lo, idx8)
    if lo == 0 or hi == 255:
        # Six-level mode keeps exact 0 and 255 (a0 <= a1): fit the other values.
        inner = [x for x in a if 0 < x < 255]
        if inner:
            ilo, ihi = min(inner), max(inner)
        else:
            ilo = ihi = 128
        pal = _alpha_palette6(ilo, ihi)
        idx6 = [min(range(8), key=lambda k: ((x - pal[k]) ** 2, k)) for x in a]
        err6 = _alpha_error(a, idx6, pal)
        if err6 < best[0]:
            best = (err6, ilo, ihi, idx6)
    _, a0, a1, idx = best
    bits = sum(map(lambda k, i: k << (3 * i), idx, range(16)))
    return bytes([a0, a1]) + bits.to_bytes(6, 'little')


def pad_blocks(rgba, w, h):
    """Pad to a multiple of 4 in both directions by repeating the last column and row."""
    pw, ph = (w + 3) // 4 * 4, (h + 3) // 4 * 4
    if (pw, ph) == (w, h):
        return rgba, w, h
    out = bytearray()
    for y in range(ph):
        row = rgba[min(y, h - 1) * w * 4:(min(y, h - 1) + 1) * w * 4]
        out += row + row[-4:] * (pw - w)
    return bytes(out), pw, ph


def encode_level(rgba, w, h, fmt):
    """Encode one image (one mip level). Returns bytes of ceil(w/4)*ceil(h/4) blocks."""
    rgba, pw, ph = pad_blocks(rgba, w, h)
    stride = pw * 4
    out = []
    cache = {}
    for by in range(ph // 4):
        base = by * 4 * stride
        rows = [rgba[base + j * stride:base + (j + 1) * stride] for j in range(4)]
        for bx in range(pw // 4):
            o = bx * 16
            blk = rows[0][o:o + 16] + rows[1][o:o + 16] + rows[2][o:o + 16] + rows[3][o:o + 16]
            enc = cache.get(blk)
            if enc is None:
                r, g, b = blk[0::4], blk[1::4], blk[2::4]
                if fmt == FORMAT_DXT1:
                    enc = _color_block(r, g, b)
                elif fmt == FORMAT_DXT1A:
                    enc = _color_block_1bit(r, g, b, blk[3::4])
                elif fmt == FORMAT_DXT5:
                    a = blk[3::4]
                    visible = [i for i in range(16) if a[i]]
                    if len(visible) == 16:
                        col = _color_block(r, g, b)
                    elif visible:
                        col = _color_block_subset(r, g, b, visible)
                    else:
                        col = pack('<HHI', 0, 0, 0)
                    enc = _alpha_block(a) + col
                else:
                    raise ValueError(f'unknown format {fmt}')
                cache[blk] = enc
            out.append(enc)
    return b''.join(out)


def level_size(w, h, fmt):
    """Byte size of one encoded level."""
    return ((w + 3) // 4) * ((h + 3) // 4) * BLOCK_BYTES[fmt]
