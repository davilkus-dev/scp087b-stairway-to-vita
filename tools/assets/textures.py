"""Texture and image converter: JPG/PNG -> DXT entries (D-107, D-121; docs/ASSETS.md).

Pillow only decodes the file to RGBA. Everything else (alpha rules, resizing, mip chain, DXT
compression) is our own code in ``resize.py`` and ``dxt.py``.

Entry layout (little endian), stored in the pack with TOC meta0 = width, meta1 = height::

    u8  format      0 DXT1, 1 DXT1 with 1-bit alpha, 2 DXT5
    u8  mips        number of levels stored (1 for 2D images)
    u16 flags       effective Blitz texture flags (1 RGB, 2 ALPHA, 4 MASK, 8 MIPMAP,
                    16 CLAMPU, 32 CLAMPV) | 0x8000 for a 2D image (LoadImage)
    u16 src_width   size of the source file (before any resize)
    u16 src_height
    u32 0, u32 0    reserved
    levels          level 0 first, each ceil(w/4)*ceil(h/4) blocks, sizes halve to 1x1
"""
import struct

from PIL import Image

from . import dxt, resize, uses

HEADER = struct.Struct('<BBHHHII')
IMAGE_FLAG = 0x8000
FORMAT_NAMES = dxt.FORMAT_NAMES

MAX_TEXTURE = 1024          # plan 12.1: power of two, maximum 1024
# D-118: the 567x567 NPC textures are stored 512x512 (Blitz would stretch them to 1024).
# DEVIATION(D-124): shrunk by an area average (Blitz only ever stretches up).
# DEVIATION(D-124): npc/glimpse4.png (434x529) is stored 512x512, not Blitz's 512x1024
# (owner, 2026-12-02): width stretched up like Blitz, height shrunk by an area average.
SIZE_OVERRIDES = {(567, 567): (512, 512), (434, 529): (512, 512)}


# D-123 option A (owner, 2026-12-02): the Vita has no Space key, so the baked "Press SPACEBAR to continue"
# line of GFX/scpdone.jpg (English and the Russian overlay, both 640 x 480) is covered with black and the game
# draws its own prompt. DEVIATION(D-123). Measured on both files (pixels above luma 0, JPEG noise
# included): English text x 96-527, y 362-398; Russian x 74-559, y 368-399. Nothing but black lies between the
# tagline (last row 301) and the text (rows 303-359 are at most luma 8). The rectangle is a multiple of 4
# in every coordinate, so it covers whole DXT blocks: [x0, x1) x [y0, y1) in source pixels.
#
# M4 step 4.2 (D-140, the owner's approval of 2026-12-03, DEVIATION(D-123)): the "Creating stairwell . . ." line of
# GFX/scp.jpg is covered the same way, with the same rectangle, and the game draws that label as text too. Measured on
# the English file x 176-478, y 368-399 and on the Russian overlay x 152-479, y 369-399 (luma above 0); the rows above
# 344 hold the logo and its tagline (last row 301) and nothing else, so the one rectangle covers both labels in both
# languages. With both labels gone the two pictures are the same logo and only gfx/scp.jpg ships (plan.SHARED_LOGO).
LABEL_COVER = ((640, 480), (56, 344, 584, 416))
PROMPT_COVERS = {'gfx/scpdone.jpg': LABEL_COVER, 'gfx/scp.jpg': LABEL_COVER}


class ConversionError(ValueError):
    pass


def cover_prompt(decoded, base):
    """``decoded`` as ``decode`` returns it, with the prompt rectangle of ``base`` (a normalised path such
    as ``gfx/scpdone.jpg``) set to black. Any other path is returned as it is."""
    cover = PROMPT_COVERS.get(base)
    if cover is None:
        return decoded
    rgba, w, h, trans = decoded
    (cw, ch), (x0, y0, x1, y1) = cover
    if (w, h) != (cw, ch):
        raise ConversionError(f'{base}: expected {cw}x{ch} for the D-123 cover, got {w}x{h}')
    out = bytearray(rgba)
    black_row = b'\x00\x00\x00\xff' * (x1 - x0)
    for y in range(y0, y1):
        out[(y * w + x0) * 4:(y * w + x1) * 4] = black_row
    return bytes(out), w, h, trans


def decode(path):
    """Decode a JPG/PNG to (rgba, width, height, trans).

    ``trans`` is Blitz's test for "the file carries alpha" (ddutil.cpp:476):
    ``FreeImage_GetBPP == 32 || FreeImage_IsTransparent``, i.e. an alpha channel or a
    palette/colour-key transparency entry. Greyscale JPEGs become R = G = B.
    """
    with Image.open(path) as im:
        im.load()
        if im.mode not in ('RGB', 'RGBA', 'L', 'LA', 'P'):
            raise ConversionError(f'{path}: unsupported image mode {im.mode}')
        trans = im.mode in ('RGBA', 'LA') or 'transparency' in im.info
        rgba = im.convert('RGBA')
        return rgba.tobytes(), rgba.width, rgba.height, trans


def apply_alpha(rgba, flags, trans):
    """Alpha channel the way Blitz loads a texture (ddutil.cpp:494-509).

    * no ALPHA flag: alpha is forced to 255, whatever the file holds (this is why the RGBA
      ``radio.png`` is opaque in the original: it is loaded through a model with flags 0);
    * MASK: alpha = 255 unless the pixel is black (RGB = 0), then 0 (``buildMask``);
    * ALPHA and the file has no alpha: alpha = (R+G+B)/3 (``buildAlpha``, RGB kept);
    * ALPHA and the file has alpha: the file's alpha.
    """
    n = len(rgba) // 4
    out = bytearray(rgba)
    if not flags & uses.TEX_ALPHA:
        out[3::4] = b'\xff' * n
    elif flags & uses.TEX_MASK:
        out[3::4] = bytes([255 if x or y or z else 0
                           for x, y, z in zip(rgba[0::4], rgba[1::4], rgba[2::4])])
    elif not trans:
        out[3::4] = bytes([(x + y + z) // 3
                           for x, y, z in zip(rgba[0::4], rgba[1::4], rgba[2::4])])
    return bytes(out)


def texture_size(w, h):
    """Stored size of a 3D texture: D-118 override, else the next power of two (Blitz's
    ``adjustTexSize``, ddutil.cpp:70-71), at most 1024.

    DEVIATION(D-124): Blitz also applies device limits there (square-only, aspect ratio, maximum
    size) that depend on the PC's graphics card; those are not reproduced.
    """
    if (w, h) in SIZE_OVERRIDES:
        return SIZE_OVERRIDES[(w, h)]
    return (min(resize.next_pot(w), MAX_TEXTURE), min(resize.next_pot(h), MAX_TEXTURE))


def fit(rgba, w, h, dw, dh):
    """Resize to (dw, dh): Blitz-style nearest stretch when growing (ddutil.cpp:518-520), area
    average when shrinking (DEVIATION(D-124): Blitz never shrinks a texture; the screen-size
    images are scaled by it at run time, with bilinear filtering).

    Width growing while the height shrinks (glimpse4.png 434x529 -> 512x512, D-124) is done in
    that order: nearest stretch of the width first, then the exact area average of the height
    (one axis, ``resize.resample_area`` with an unchanged width). The opposite mix (width
    shrinking, height growing) is not needed and not supported."""
    if (dw, dh) == (w, h):
        return rgba
    if dw >= w and dh >= h:
        return resize.stretch_nearest(rgba, w, h, dw, dh)
    if dw <= w and dh <= h:
        return resize.resample_area(rgba, w, h, dw, dh)
    if dw > w and dh < h:
        wide = resize.stretch_nearest(rgba, w, h, dw, h)
        return resize.resample_area(wide, dw, h, dw, dh)
    raise ConversionError(f'cannot resize {w}x{h} to {dw}x{dh}')


def _format_for(flags, image_mask):
    if image_mask:
        return dxt.FORMAT_DXT1A
    if flags & uses.TEX_MASK:
        return dxt.FORMAT_DXT1A
    if flags & uses.TEX_ALPHA:
        return dxt.FORMAT_DXT5
    return dxt.FORMAT_DXT1


def build_entry(fmt, flags, src_size, levels):
    """Pack header and encoded levels. ``levels``: list of (rgba, w, h)."""
    mips = len(levels)
    if not 1 <= mips <= 15:
        raise ConversionError('bad mip count')
    body = b''.join(dxt.encode_level(rgba, w, h, fmt) for rgba, w, h in levels)
    header = HEADER.pack(fmt, mips, flags, src_size[0], src_size[1], 0, 0)
    return header + body


def prepare_texture(decoded, flags):
    """Level-0 pixels of a 3D texture before compression: (rgba, width, height)."""
    rgba, w, h, trans = decoded
    rgba = apply_alpha(rgba, flags, trans)
    tw, th = texture_size(w, h)
    return fit(rgba, w, h, tw, th), tw, th


def prepare_image(decoded, size=None, mask=False):
    """Level-0 pixels of a 2D image before compression: (rgba, width, height).

    ``mask`` bakes Blitz's default colour key (DrawImage treats RGB = 0 as transparent) into
    1-bit alpha. Alpha in the file is ignored (ddutil.cpp:500-509 sets it to 255).
    DEVIATION(D-124): ``mask`` is off for every image the game draws, because each DrawImage
    follows a Cls to black (game.bb:384-385, 745-747, 768-769, 780-781, 4301-4302, 4319-4320),
    so the keyed pixels would show black anyway.
    """
    rgba, w, h, trans = decoded
    flags = uses.TEX_RGB | (uses.TEX_MASK | uses.TEX_ALPHA if mask else 0)
    rgba = apply_alpha(rgba, flags, trans)
    dw, dh = size or (w, h)
    return fit(rgba, w, h, dw, dh), dw, dh


def convert_texture(source, flags, decoded=None):
    """3D texture entry for ``flags`` (effective Blitz flags). Returns a dict with ``data``,
    ``width``, ``height``, ``format``, ``mips``, ``flags``."""
    decoded = decoded or decode(source)
    rgba, tw, th = prepare_texture(decoded, flags)
    levels = resize.mip_chain(rgba, tw, th) if flags & uses.TEX_MIPMAP else [(rgba, tw, th)]
    fmt = _format_for(flags, False)
    data = build_entry(fmt, flags, decoded[1:3], levels)
    return {'data': data, 'width': tw, 'height': th, 'format': fmt, 'mips': len(levels),
            'flags': flags, 'source_width': decoded[1], 'source_height': decoded[2]}


def convert_image(source, size=None, mask=False, decoded=None):
    """2D image entry (LoadImage): no mips, native size or ``size`` (area average)."""
    decoded = decoded or decode(source)
    rgba, dw, dh = prepare_image(decoded, size, mask)
    fmt = _format_for(0, mask)
    flags = IMAGE_FLAG | (uses.TEX_MASK if mask else 0)
    data = build_entry(fmt, flags, decoded[1:3], [(rgba, dw, dh)])
    return {'data': data, 'width': dw, 'height': dh, 'format': fmt, 'mips': 1, 'flags': flags,
            'source_width': decoded[1], 'source_height': decoded[2]}


def parse_entry(blob):
    """Split an entry into (header dict, [level bytes])."""
    fmt, mips, flags, sw, sh, r0, r1 = HEADER.unpack_from(blob, 0)
    return {'format': fmt, 'mips': mips, 'flags': flags, 'source_width': sw,
            'source_height': sh, 'reserved': (r0, r1)}, blob[HEADER.size:]


def convert_file(job):
    """Worker: convert every distinct use of one file.

    ``job`` = (source path, normalised base path, [(kind, flags, image_size) ...]) with plain
    picklable values. Returns a list of dicts: path, data, width, height, format, mips,
    flags, kind, source_width, source_height.
    """
    source, base, wanted = job
    if wanted and wanted[0][0] == 'normalmap':   # a normal map for the port's bump shader (normal_maps.py, OB-002)
        from . import normal_maps
        return [normal_maps.convert(source, base)]
    if wanted and wanted[0][0] == 'port':   # a picture made for the port (port_images.py), not one the game loads
        from . import port_images
        return [port_images.convert(source, base)]
    decoded = decode(source)
    out = []
    for kind, flags, size in wanted:
        if kind == 'texture':
            res = convert_texture(source, flags, decoded)
            path = f'{base}.t{flags}'
        else:
            res = convert_image(source, size, False, cover_prompt(decoded, base))
            path = f'{base}.img'
        res.update(path=path, kind=kind)
        out.append(res)
    return out
