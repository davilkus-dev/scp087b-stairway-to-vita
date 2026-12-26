"""Pictures made for the port (M6 step 6.6, D-154).

The credits card of the boot (splash 2) carries a SMALL SCP Foundation emblem. The owner supplied the emblem as an SVG
(2026-12-07: "use this logo, but make it white"), kept as ``tools/art_sources/scp_foundation_emblem.svg``. The whole conversion is done
offline here, with Pillow only (no SVG library, no runtime image decoder, hard rule 6):

  * the SVG is drawn by a small renderer that understands exactly what that file uses (a stroked circle, a stroked path with lines and
    cubic curves, a filled path used three times with ``rotate``), supersampled 8 x, ALL SHAPES WHITE on black;
  * area average down to the stored size (``resize.resample_area``, the converter's own shrink, D-124 item 2);
  * stored like every full-screen 2D image: an opaque DXT1 entry ``<path>.img`` without mips (``textures.build_entry``).

The result ships in the menu pack (plan 14: the menu set is what the menus and the boot need before the game's own resources).

M7 (D-159): the main menu's background, a render of the game's own hallway (tools/art_sources/menu/, made with the owner's WebGL port
like the LiveArea screenshots, D-158), is the second picture made for the port. Its source is a PNG: read with Pillow (as the texture
converter reads JPG / PNG), area-averaged to the stored size with the converter's own shrink and stored the same way (opaque DXT1
``.img``, no mips).

The save icon (drawn by tools/make_save_icon.py) is the first picture with a soft alpha channel: it is stored as DXT5 with its own alpha.
"""
import math
import re
import xml.etree.ElementTree as ET
from collections import namedtuple
from pathlib import Path

from PIL import Image, ImageDraw

from . import resize

ROOT = Path(__file__).resolve().parents[2]
# ``on_black``: the source has an alpha channel that is the picture's shape (a sprite); the stored image is that sprite over opaque black.
# ``alpha``: the source's alpha channel is kept (soft edges, blended by the 2D painter): a DXT5 entry instead of an opaque DXT1 one. The source
# must have the stored size already (the area average does not weight colour by alpha).
PortImage = namedtuple('PortImage', 'source size what on_black alpha', defaults=(False, False))

# key (normalised pack path without the ".img" suffix) -> how it is made; ``source`` is relative to the repository root
PORT_IMAGES = {
    'gfx/scp_emblem.png': PortImage(
        source='tools/art_sources/scp_foundation_emblem.svg',
        size=(128, 128),
        what='port: credits card emblem, the owner-supplied SCP Foundation emblem SVG drawn white (M6 step 6.6, D-154)'),
    'gfx/menu_background.png': PortImage(
        source='tools/art_sources/menu/menu_background.png',
        size=(960, 544),
        what='port: main menu background, a 1920x1088 render of the game\'s hallway area-averaged to the screen (M7, D-159)'),
    # Post-port batch 2 (D-170): the picture of the first-launch display-gamma calibration screen: the Smiler, the original's own
    # glimpse1.png (the grinning face with white eyes and red teeth, 256 x 256 with alpha), over black, at FULL brightness. The three
    # example images of the screen are this one picture drawn three times and darkened at draw time (a black cover over the gamma-
    # corrected picture), so DXT1 never has to store the near-black levels the player must judge. Area-averaged to 224 x 224.
    'gfx/calibration_smiler.png': PortImage(
        source='reference/original/scp087b-ee-v4.1/GFX/npc/glimpse1.png',
        size=(224, 224),
        what='port: calibration screen picture, the original\'s glimpse1.png (the Smiler) over black (post-port batch 2, D-170)',
        on_black=True),
    # The save icon: shown in a corner while a save is written, at 1:1, over the running picture. Port-made artwork.
    'gfx/save_icon.png': PortImage(
        source='tools/art_sources/save_icon.png',
        size=(64, 64),
        what='port: save icon, stairs to a lit doorway with soft alpha, drawn by tools/make_save_icon.py',
        alpha=True),
}

SUPERSAMPLE = 8
_NUMBER = re.compile(r'[-+]?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?')
_TOKEN = re.compile(r'[a-zA-Z]|' + _NUMBER.pattern)
_SVG = '{http://www.w3.org/2000/svg}'
_XLINK = '{http://www.w3.org/1999/xlink}href'


def _path_points(d):
    """Flatten an SVG path (m h v l c z, relative or absolute) to a list of polylines [(x, y), ...]."""
    tokens = _TOKEN.findall(d)
    pos, i, cmd = 0, 0, None
    x = y = 0.0
    start = (0.0, 0.0)
    lines, cur = [], []

    def num():
        nonlocal pos
        value = float(tokens[pos])
        pos += 1
        return value

    while pos < len(tokens):
        if tokens[pos].isalpha():
            cmd = tokens[pos]
            pos += 1
            if cmd in 'zZ':
                if cur:
                    lines.append(cur)
                cur = []
                x, y = start
                continue
        rel = cmd.islower()
        c = cmd.lower()
        if c == 'm':
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            start = (x, y)
            if cur:
                lines.append(cur)
            cur = [(x, y)]
            cmd = 'l' if rel else 'L'   # more pairs after a moveto are linetos
        elif c == 'l':
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
        elif c == 'h':
            nx = num()
            x = x + nx if rel else nx
            cur.append((x, y))
        elif c == 'v':
            ny = num()
            y = y + ny if rel else ny
            cur.append((x, y))
        elif c == 'c':
            pts = [num() for _ in range(6)]
            if rel:
                pts = [pts[k] + (x if k % 2 == 0 else y) for k in range(6)]
            (x1, y1), (x2, y2), (x3, y3) = (pts[0], pts[1]), (pts[2], pts[3]), (pts[4], pts[5])
            for step in range(1, 17):
                t = step / 16.0
                u = 1 - t
                cur.append((u**3 * x + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t**3 * x3,
                            u**3 * y + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t**3 * y3))
            x, y = x3, y3
        else:
            raise ValueError(f'unsupported SVG path command {cmd!r}')
    if cur:
        lines.append(cur)
    return lines


def _rotate(points, degrees, cx, cy):
    a = math.radians(degrees)
    ca, sa = math.cos(a), math.sin(a)
    return [(cx + (px - cx) * ca - (py - cy) * sa, cy + (px - cx) * sa + (py - cy) * ca) for px, py in points]


def render_svg(source, size):
    """The emblem SVG as white shapes on black, (rgba bytes, width, height), at ``size``."""
    root = ET.parse(source).getroot()
    vb = [float(v) for v in root.get('viewBox').split()]
    big = size[0] * SUPERSAMPLE
    k = big / vb[2]
    img = Image.new('L', (big, big), 0)
    draw = ImageDraw.Draw(img)
    ids = {e.get('id'): e for e in root.iter() if e.get('id')}

    def paint(el, turn):
        tag = el.tag.replace(_SVG, '')
        stroke = el.get('stroke')
        width = float(el.get('stroke-width', 1)) * k
        fill = el.get('fill', '#000')
        if tag == 'circle':
            cx, cy, r = (float(el.get(n)) for n in ('cx', 'cy', 'r'))
            cx, cy = _rotate([(cx, cy)], turn[0], *turn[1])[0] if turn else (cx, cy)
            if stroke:
                box = [(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k]
                draw.ellipse(box, outline=255, width=max(1, round(width)))
        elif tag == 'path':
            for pts in _path_points(el.get('d')):
                if turn:
                    pts = _rotate(pts, turn[0], *turn[1])
                px = [(a * k, b * k) for a, b in pts]
                if stroke:
                    draw.line(px + [px[0]], fill=255, width=max(1, round(width)), joint='curve')
                if fill != 'none':
                    draw.polygon(px, fill=255)
        elif tag == 'use':
            target = ids[el.get(_XLINK).lstrip('#')]
            m = re.match(r'rotate\(([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\)', el.get('transform', ''))
            inner = (float(m.group(1)) + (turn[0] if turn else 0.0), (float(m.group(2)), float(m.group(3)))) if m else turn
            paint(target, inner)

    for el in root:   # in file order; a definition (id) that is not a <defs> child is drawn too, as the SVG draws it
        if el.tag.replace(_SVG, '') in ('circle', 'path', 'use'):
            paint(el, None)
    small = img.resize(size, Image.Resampling.BOX)
    rgba = Image.merge('RGBA', (small, small, small, Image.new('L', size, 255)))
    return rgba.tobytes(), size[0], size[1]


def _source_size(source):
    if Path(source).suffix.lower() == '.svg':
        root = ET.parse(source).getroot()   # the SVG's own width / height attributes (the emblem: 512 x 512)
        return int(float(root.get('width'))), int(float(root.get('height')))
    with Image.open(source) as im:
        return im.size


def derive(source, spec):
    """(rgba, width, height) of the picture made from the file ``source`` as ``spec`` says."""
    if Path(source).suffix.lower() == '.svg':
        return render_svg(source, spec.size)
    with Image.open(source) as im:
        rgba = im.convert('RGBA')
    if spec.on_black:   # a sprite: its alpha is its shape; over opaque black (the entry is opaque DXT1)
        flat = Image.new('RGBA', rgba.size, (0, 0, 0, 255))
        flat.alpha_composite(rgba)
        rgba = flat
    w, h = rgba.size
    dw, dh = spec.size
    if spec.alpha and (w, h) != (dw, dh):
        raise ValueError(f'{source}: a picture with alpha must be {dw}x{dh} already, it is {w}x{h}')
    return resize.resample_area(rgba.tobytes(), w, h, dw, dh), dw, dh


def convert(source, base):
    """The entry dict of ``textures.convert_file``'s kind for the port image whose key is ``base``."""
    from . import textures, dxt, uses  # textures imports this module lazily: no cycle at import time
    spec = PORT_IMAGES[base]
    rgba, dw, dh = derive(source, spec)
    src_size = _source_size(source)   # the SVG's width / height (512 x 512), or the PNG's own size
    fmt, flags = (dxt.FORMAT_DXT5, textures.IMAGE_FLAG | uses.TEX_ALPHA) if spec.alpha else (dxt.FORMAT_DXT1, textures.IMAGE_FLAG)
    data = textures.build_entry(fmt, flags, src_size, [(rgba, dw, dh)])
    return {'data': data, 'width': dw, 'height': dh, 'format': fmt, 'mips': 1,
            'flags': flags, 'source_width': src_size[0], 'source_height': src_size[1],
            'path': f'{base}.img', 'kind': 'image'}
