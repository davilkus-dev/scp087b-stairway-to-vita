"""The two normal maps of the original that its code never loads (OB-002, D-183): GFX/bump.jpg and GFX/brickwallbump.jpg.

``bumpmapping.bb`` is included (game.bb:480) but ``InitBump`` is never called. The port draws the relief with its own baked shader
(``world_ffp_bump``), so the two files ship as textures of the game pack, stored for that shader.

Both are tangent-space normal maps with the same convention: red = x along +U, green = y along +V (down in the picture), mortar
recessed (checked by integrating them into a height field, tests/test_bump.py). Only x and y are stored: the shader rebuilds z,
and the blue channel of bump.jpg is not a normal's z at all (its mean length is 0.44).

Entry ``<path>.nm``: DXT5 with x in ALPHA and y in GREEN (red and blue 0). The two values then do not share a colour block, which
a DXT1 normal map would (bad blocks along every mortar edge). Size by Blitz's rule for a texture (next power of two, nearest
stretch: 300 -> 512 for bump.jpg), Blitz mip chain (averaging x and y is a plain box filter of the slopes). The header flags are
RGB | MIPMAP: the alpha is data, not Blitz's ALPHA flag, so nothing treats the entry as transparent.
"""
from . import dxt, resize, textures, uses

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


def convert(source, base):
    """The entry dict of ``textures.convert_file``'s kind for the normal map whose key is ``base``."""
    rgba, tw, th, source_size = level0(source)
    levels = resize.mip_chain(rgba, tw, th)
    data = textures.build_entry(dxt.FORMAT_DXT5, FLAGS, source_size, levels)
    return {'data': data, 'width': tw, 'height': th, 'format': dxt.FORMAT_DXT5, 'mips': len(levels), 'flags': FLAGS,
            'source_width': source_size[0], 'source_height': source_size[1], 'path': f'{base}.nm', 'kind': 'normalmap'}
