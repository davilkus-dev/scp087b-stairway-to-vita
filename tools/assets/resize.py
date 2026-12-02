"""Image resizing and mip chains for the texture converter (D-121: our own code, no Pillow).

Images are ``bytes`` in RGBA order, row-major, top row first, 4 bytes per pixel.

Colour space (decision for the whole texture converter): every average is taken on the stored
8-bit values, exactly as Blitz3D does (``ddutil.cpp`` ``buildMipMaps``), i.e. in the sRGB-encoded
domain without linearisation. The originals' look comes from that choice (distant walls are a
little darker than a linear-light average would make them), so matching it keeps the port
faithful. A linear-light box filter would brighten every mip level against the original.
"""
from itertools import accumulate
from operator import add

CHANNELS = 4


def next_pot(n):
    """Smallest power of two >= n (ddutil.cpp:70-71, ``for(w=1;w<width;w<<=1)``)."""
    p = 1
    while p < n:
        p <<= 1
    return p


def _planes(rgba):
    return [rgba[c::CHANNELS] for c in range(CHANNELS)]


def _interleave(planes, count):
    out = bytearray(count * CHANNELS)
    for c, p in enumerate(planes):
        out[c::CHANNELS] = p
    return bytes(out)


def stretch_nearest(rgba, w, h, dw, dh):
    """Nearest-neighbour stretch exactly like Blitz's ``ddUtil::copy`` (ddutil.cpp:237-259).

    Destination pixel (x, y) takes source pixel (x*w//dw, y*h//dh). Blitz uses this to stretch
    non-power-of-two images up to the next power of two when it loads a texture
    (ddutil.cpp:518-520). The vertical flip in that call only undoes FreeImage's bottom-up rows.
    """
    if (dw, dh) == (w, h):
        return bytes(rgba)
    xs = [x * w // dw for x in range(dw)]
    out = bytearray()
    last_sy, row_out = -1, b''
    for y in range(dh):
        sy = y * h // dh
        if sy != last_sy:
            row = rgba[sy * w * 4:(sy + 1) * w * 4]
            row_out = b''.join([row[4 * sx:4 * sx + 4] for sx in xs])
            last_sy = sy
        out += row_out
    return bytes(out)


def _halve_plane(plane, w, h, bias):
    """2x2 sum of a plane, divided by 4 with ``bias`` added first (0 = floor, 2 = round)."""
    w2, h2 = w // 2, h // 2
    horiz = list(map(add, plane[0::2], plane[1::2]))   # w2 sums per source row
    out = bytearray()
    for y in range(h2):
        top = horiz[2 * y * w2:(2 * y + 1) * w2]
        bottom = horiz[(2 * y + 1) * w2:(2 * y + 2) * w2]
        out += bytes([(a + b + bias) >> 2 for a, b in zip(top, bottom)])
    return bytes(out)


def _pairs_plane(plane, bias):
    """Average neighbouring pairs of a 1-pixel-wide or 1-pixel-high plane."""
    return bytes([(a + b + bias) >> 1 for a, b in zip(plane[0::2], plane[1::2])])


def mip_down(rgba, w, h):
    """Next mip level the way Blitz builds it (ddutil.cpp:155-235): floor of the mean of the
    2x2 source pixels per channel, alpha included; a 1-wide or 1-high level averages pairs.
    Returns (rgba, w2, h2) with w2 = max(1, w // 2), h2 = max(1, h // 2).
    """
    w2, h2 = max(1, w // 2), max(1, h // 2)
    planes = _planes(rgba)
    out = []
    for p in planes:
        if w == 1:
            out.append(_pairs_plane(p, 0))
        elif h == 1:
            out.append(_pairs_plane(p, 0))
        else:
            out.append(_halve_plane(p, w, h, 0))
    return _interleave(out, w2 * h2), w2, h2


def mip_chain(rgba, w, h):
    """Full chain down to 1x1: list of (rgba, w, h), level 0 first (the input itself)."""
    levels = [(bytes(rgba), w, h)]
    while w > 1 or h > 1:
        rgba, w, h = mip_down(rgba, w, h)
        levels.append((rgba, w, h))
    return levels


def _axis(src, dst):
    """Cut points of the dst pixels on the src axis in common units (src pixel = dst units).

    Destination pixel i covers [i*src, (i+1)*src) while source pixel j covers [j*dst,
    (j+1)*dst), so every destination pixel has total weight ``src``.
    """
    idx, frac = [], []
    for i in range(dst + 1):
        p = i * src
        idx.append(p // dst)
        frac.append(p % dst)
    return idx, frac


def _resample_rows(plane, w, h, dw):
    """Horizontal area pass: returns h rows of dw integers, each scaled by w (sum of weights)."""
    idx, frac = _axis(w, dw)
    rows = []
    for y in range(h):
        row = plane[y * w:(y + 1) * w] + b'\0'
        cum = [0]
        cum.extend(accumulate(row))
        q = [dw * cum[i] + f * row[i] for i, f in zip(idx, frac)]
        rows.append([b - a for a, b in zip(q, q[1:])])
    return rows


def _resample_cols(rows, w, h, dh):
    """Vertical area pass on rows from ``_resample_rows``: returns dh rows scaled by h."""
    idx, frac = _axis(h, dh)
    out = []
    for i in range(dh):
        lo, hi = i * h, (i + 1) * h              # in units where a source row is dh tall
        acc = None
        for j in range(idx[i], min(idx[i + 1] + (1 if frac[i + 1] else 0), h)):
            wgt = min(hi, (j + 1) * dh) - max(lo, j * dh)
            if wgt <= 0:
                continue
            term = [wgt * v for v in rows[j]]
            acc = term if acc is None else list(map(add, acc, term))
        out.append(acc)
    return out


def resample_area(rgba, w, h, dw, dh):
    """Area-average ("box") resize that only shrinks (dw <= w, dh <= h), integer arithmetic.

    Every destination pixel is the exact average of the source area it covers, weighted by
    overlap, rounded half up once at the end. 2:1 shrinks take the same result through a fast
    path. Used for the D-118 NPC textures (567 -> 512) and the screen-size 2D images
    (plan 12.1). Averages are taken on the stored 8-bit values (see the module docstring).
    """
    if dw > w or dh > h:
        raise ValueError('resample_area only shrinks')
    if (dw, dh) == (w, h):
        return bytes(rgba)
    planes = _planes(rgba)
    out = []
    if w == 2 * dw and h == 2 * dh:
        out = [_halve_plane(p, w, h, 2) for p in planes]
    else:
        total = w * h
        for p in planes:
            rows = _resample_cols(_resample_rows(p, w, h, dw), dw, h, dh)
            flat = bytearray()
            half = total // 2
            for r in rows:
                flat += bytes([(v + half) // total for v in r])
            out.append(bytes(flat))
    return _interleave(out, dw * dh)
