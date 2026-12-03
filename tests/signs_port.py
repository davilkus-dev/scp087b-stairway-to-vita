"""Python twin of ``src/core/blitz_cube.h`` and ``src/engine/draw2d/canvas_text.cpp`` (M3 step 3.6, floor signs).

Written from the Blitz3D source and from game.bb, not from the C++ files: ``tests/test_signs.py`` checks the cube against
a parse of ``reference/blitz3d/blitz3d/meshutil.cpp`` and the glyph layout against hand values worked out from
``Text(256, 256, text, True, True)``. A throwaway C++ harness (not committed, D-110) compares the real
``canvas_text.cpp`` with this module on the same font entry.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MESHUTIL = ROOT / 'reference/blitz3d/blitz3d/meshutil.cpp'
GEOM_H = ROOT / 'reference/blitz3d/blitz3d/geom.h'

CANVAS = 512             # game.bb:2098 CreateTexture(512, 512)
MAX_GLYPHS = 12          # draw2d::kCanvasTextMaxGlyphs
QUAD_MARGIN = 1          # draw2d::kGlyphQuadMargin
TEXT_RGB = (0.0, 0.0, 16.0 / 255.0)   # gxfont.cpp:34-36: black text is drawn as RGB (0, 0, 16)
SIGN_DEPTH_BIAS = 2.0 * 2.0 ** -20    # scene_renderer.cpp kSignDepthBias (clip z units)


# --- CreateCube, parsed from the Blitz3D source ------------------------------------------------------------------

def _vectors(text):
    return [tuple(float(p) for p in m.split(',')) for m in re.findall(r'Vector\(([^)]*)\)', text)]


def parse_cube(source=None):
    """The 24 vertices and 12 triangles ``MeshUtil::createCube`` makes (meshutil.cpp:4-33), read from the source.

    Returns a dict: norms, tex_coords, verts (corner numbers), box (a, b), vertices (list of (pos, normal, uv)),
    triangles (list of vertex index triples)."""
    text = (source or MESHUTIL).read_text(encoding='latin-1')
    body = text[text.index('MeshUtil::createCube'):text.index('MeshUtil::createSphere')]
    norms = _vectors(re.search(r'norms\[\]=\{(.*?)\};', body, re.S).group(1))
    tex = _vectors(re.search(r'tex_coords\[\]=\{(.*?)\};', body, re.S).group(1))
    verts = [int(v) for v in re.search(r'verts\[\]=\{(.*?)\};', body, re.S).group(1).replace('\n', '').replace('\t', '')
             .split(',')]
    box = _vectors(re.search(r'Box box\((.*?)\);', body, re.S).group(1))
    assert len(norms) == 6 and len(tex) == 4 and len(verts) == 24 and len(box) == 2
    # Box::corner (geom.h:361-363): x of b if bit 0 is set, else of a; y with bit 1; z with bit 2.
    geom = GEOM_H.read_text(encoding='latin-1')
    assert 'return Vector( ((n&1)?b:a).x,((n&2)?b:a).y,((n&4)?b:a).z );' in geom
    a, b = box

    def corner(n):
        return (b[0] if n & 1 else a[0], b[1] if n & 2 else a[1], b[2] if n & 4 else a[2])

    vertices, triangles = [], []
    for k in range(0, 24, 4):
        for j in range(4):
            vertices.append((corner(verts[k + j]), norms[k // 4], tex[j][:2]))
        triangles.append((k, k + 1, k + 2))     # meshutil.cpp:28 t.verts = k, k+1, k+2
        triangles.append((k, k + 2, k + 3))     # meshutil.cpp:29 t.verts[1] = k+2, [2] = k+3
    return {'norms': norms, 'tex_coords': tex, 'verts': verts, 'box': box, 'vertices': vertices,
            'triangles': triangles}


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def triangle_faces_outward(cube, tri):
    """True if the triangle is clockwise seen from outside the cube (Blitz front faces are clockwise). Worked by hand for
    face 0 (normal (0, 0, -1), seen from -Z with x to the right and y up): v0 = (-1, 1, -1), v1 = (1, 1, -1),
    v2 = (1, -1, -1) run top left, top right, bottom right = clockwise, and the right-handed cross product
    (v1 - v0) x (v2 - v0) = (0, 0, -4) points along the outward normal. So a clockwise triangle has dot(cross, normal) > 0
    in this arithmetic."""
    p = [cube['vertices'][i][0] for i in tri]
    n = cross(sub(p[1], p[0]), sub(p[2], p[0]))     # right-handed arithmetic
    face_n = cube['vertices'][tri[0]][1]
    return dot(n, face_n) > 0


def uv_orientation(cube, face):
    """+1 if the face's UVs run the same way round as its vertices seen from outside (an unmirrored texture), -1 if
    they are mirrored. Signed area of the UV square against the sign of the winding."""
    vs = [cube['vertices'][face * 4 + j] for j in range(4)]
    uv = [v[2] for v in vs]
    area = sum(uv[i][0] * uv[(i + 1) % 4][1] - uv[(i + 1) % 4][0] * uv[i][1] for i in range(4))   # >0 counter-clockwise in (u, v)
    return 1 if area > 0 else -1


# --- the canvas text -----------------------------------------------------------------------------------------------

def clip_glyph(g, canvas=CANVAS):
    """g = dict(x, y, w, h, ax, ay): the part inside [0, canvas)^2 as (x0, y0, x1, y1, ax, ay), or None."""
    x0, y0, x1, y1 = g['x'], g['y'], g['x'] + g['w'], g['y'] + g['h']
    ax, ay = g['ax'], g['ay']
    if x0 < 0:
        ax -= x0
        x0 = 0
    if y0 < 0:
        ay -= y0
        y0 = 0
    x1 = min(x1, canvas)
    y1 = min(y1, canvas)
    if x0 >= x1 or y0 >= y1:
        return None
    return x0, y0, x1, y1, ax, ay


def layout_sign_text(font, text, canvas=CANVAS, x=256, y=256):
    """``Text(256, 256, text, True, True)`` on a 512 x 512 canvas as a glyph list (font = tests/font_reader.Font):
    glyphs with ink that lie at least partly on the canvas, at most MAX_GLYPHS."""
    pen, top = _text_origin(font.string_width(text), font.cell_height, x, y)
    glyphs = []
    for ch in text:
        g = font.glyph(ch)
        if g.w and g.h:
            c = {'x': pen + g.xoff, 'y': top + g.yoff, 'w': g.w, 'h': g.h, 'ax': g.x, 'ay': g.y}
            if clip_glyph(c, canvas) is not None and len(glyphs) < MAX_GLYPHS:
                glyphs.append(c)
        pen += g.advance
    return glyphs


def _text_origin(width, height, x, y):
    """bbText (bbgraphics.cpp:596-601) centred both ways; C++ int division of non-negative numbers."""
    return x - width // 2, y - height // 2


# --- glyph quads on the cube faces -----------------------------------------------------------------------------------

def face_point(cube, face, u, v):
    """The model-space point of the face at texture coordinate (u, v) of the CreateCube UVs, by barycentric interpolation
    over the face's triangles (independent of how the C++ builds it)."""
    for tri in cube['triangles'][face * 2:face * 2 + 2]:
        p = [cube['vertices'][i] for i in tri]
        (u0, v0), (u1, v1), (u2, v2) = p[0][2], p[1][2], p[2][2]
        det = (u1 - u0) * (v2 - v0) - (u2 - u0) * (v1 - v0)
        l1 = ((u - u0) * (v2 - v0) - (u2 - u0) * (v - v0)) / det
        l2 = ((u1 - u0) * (v - v0) - (u - u0) * (v1 - v0)) / det
        l0 = 1 - l1 - l2
        if min(l0, l1, l2) >= -1e-9:
            return tuple(l0 * p[0][0][a] + l1 * p[1][0][a] + l2 * p[2][0][a] for a in range(3))
    raise ValueError('(u, v) outside the face')


def visible_faces(cube, camera_local):
    """Faces whose plane has the camera in front of it (the cube spans -1..+1 on every axis)."""
    out = []
    for face in range(6):
        n = cube['vertices'][face * 4][1]
        if dot(n, camera_local) > 1.0:
            out.append(face)
    return out


def glyph_quads(cube, glyphs, atlas_w, atlas_h, camera_local, canvas=CANVAS):
    """Triangles (6 vertices of (x, y, z, u, v) per glyph and visible face) of the glyph quads, each grown by
    QUAD_MARGIN canvas texels and clipped to the canvas."""
    out = []
    for face in visible_faces(cube, camera_local):
        for g in glyphs:
            grown = {'x': g['x'] - QUAD_MARGIN, 'y': g['y'] - QUAD_MARGIN, 'w': g['w'] + 2 * QUAD_MARGIN,
                     'h': g['h'] + 2 * QUAD_MARGIN, 'ax': g['ax'] - QUAD_MARGIN, 'ay': g['ay'] - QUAD_MARGIN}
            c = clip_glyph(grown, canvas)
            if c is None:
                continue
            x0, y0, x1, y1, ax, ay = c
            corners = []
            for (px, py), (qx, qy) in zip(((x0, y0), (x1, y0), (x1, y1), (x0, y1)),
                                          ((0, 0), (x1 - x0, 0), (x1 - x0, y1 - y0), (0, y1 - y0))):
                pos = face_point(cube, face, px / canvas, py / canvas)
                corners.append(pos + ((ax + qx) / atlas_w, (ay + qy) / atlas_h))
            out.extend(corners[i] for i in (0, 1, 2, 0, 2, 3))
    return out


# --- colour and fog ----------------------------------------------------------------------------------------------

def original_pixel(sign_texel, text_coverage, lit, fog_f, fog_color):
    """The original: the canvas texel is the text colour where the text is and the sign texel elsewhere (bilinear of
    both, so by coverage), multiplied by the lit vertex colour, then fogged: f * lit * T + (1 - f) * fog."""
    texel = tuple(text_coverage * t + (1 - text_coverage) * s for t, s in zip(TEXT_RGB, sign_texel))
    return tuple(fog_f * lit * t + (1 - fog_f) * fog_color for t in texel)


def port_pixel(sign_texel, text_coverage, lit, fog_f, fog_color):
    """The port: the cube is drawn with the sign texel (lit, fogged), then the glyph quad (shader sign_text:
    rgb = mix(fog, lit * (0, 0, 16/255), f), alpha = coverage) is alpha-blended over it (SRCALPHA, INVSRCALPHA)."""
    background = tuple(fog_f * lit * s + (1 - fog_f) * fog_color for s in sign_texel)
    glyph = tuple(fog_f * lit * t + (1 - fog_f) * fog_color for t in TEXT_RGB)
    return tuple(text_coverage * g + (1 - text_coverage) * b for g, b in zip(glyph, background))


def fog_factor(depth, near, far):
    """Blitz linear fog (CameraFogRange): 1 up to `near`, 0 from `far`."""
    return min(1.0, max(0.0, (far - depth) / (far - near)))


def biased_depth(z_clip, w_clip, bias=SIGN_DEPTH_BIAS):
    """core::DepthBias on one clip-space point: z' = z - bias * w, then the perspective divide."""
    return (z_clip - bias * w_clip) / w_clip
