#!/usr/bin/env python3
"""Draws the game's wall relief (D-188) onto the port's own pictures of the stairwell (D-158, D-159).

    python3 tools/render_wall_relief.py [name ...]      # writes the pictures of PICTURES (all by default)

The pictures were rendered with the owner's WebGL port, which has no normal maps: those renders are kept as the "flat"
sources. This script multiplies each of their brick wall pixels by the factor world_ffp_bump applies to that wall in the
game, so nothing else of a picture changes. It is not a renderer of the game: it projects map.x (and the monster and the
floor sign that stand in front of the walls) with the render's camera and, for every wall pixel, evaluates the two relief
formulas of the shader with the game's tangents, packed normal maps, light and values. The fog is black and the vignette
multiplies, so the factor goes straight onto the finished pixel. Where the web port's feedback blur smeared a shot, the
factor is smeared the same way. It also redraws the floor sign's digits in the port's sign font (D-193). Standard library
and Pillow. After it: tools/make_screenshots.py and tools/make_icon.py.
"""
import functools
import math
import re
import sys
from collections import namedtuple
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))     # the pose evaluator, as art_sources/screenshots/palettes.py uses it

from assets import cli, fonts, mesh, normal_maps, plan, textures, ttf  # noqa: E402
import mesh_reader  # noqa: E402
import skin_pose  # noqa: E402

ART = ROOT / 'tools/art_sources'
GAME_SIZE = (960, 544)              # the mip level of a normal map is the one the Vita picks at this size
FOG = (1.0, 2.8)
NEAR = 0.05
FLOORS = (10, 11, 12, 13, 14)       # every camera stands on the floor of CreateFloor's n = 12
MONSTER_SCALE = 0.15                # game.bb LoadAnimMesh mental.b3d, ScaleEntity 0.15
MONSTER_FRAMES = 305

# A render: eye, yaw, pitch and roll in degrees, the web port's zoom (tan of half the width = 1 / zoom).
# Position, yaw and pitch are the scene files' (scenes.json; the eye is 0.58 above the player, less one gravity step of
# 0.004); the roll of 1 degree is the port's head bob at rest (shakeZ = 1). The zoom pulses with time and is in no scene
# file, so it was measured against each picture, with the eye's height (patches of the projected textures matched against
# the flat render and solved; what was left is in the comments below, in pixels of the picture; measured once, those
# scripts are not kept).
Camera = namedtuple('Camera', 'eye yaw pitch zoom roll', defaults=(1.0,))
# The port's feedback blur keeps old frames in the picture. `smear`: ((zoom behind the camera's, weight), ...), the mix of
# zooms, fitted to each picture's walls by least squares. A monster was still settling when it was photographed: `ghosts`
# are ((height above its resting place, weight), ...), fitted the same way.
Monster = namedtuple('Monster', 'skin frame position yaw ghosts')     # position: the model's origin; yaw None: faces the eye
# `sign_font`: the floor sign's digits are redrawn in this font
Picture = namedtuple('Picture', 'flat out camera weighted smear monsters sign_font', defaults=(True, (), (), None))

SIGN_FONT = ROOT / 'tools/font_sources/floor_173/Floor173.ttf'      # "Floor 173", the port's sign font (D-193)


def _shot(name):
    folder = ART / 'screenshots'
    return folder / 'flat' / f'{name}.png', folder / f'{name}.png'


PICTURES = {
    # the main menu's background (D-159): 1920x1088, sharp, each pixel its own factor; left over 0.1 px of 1920
    'menu': Picture(ART / 'menu/menu_background_flat.png', ART / 'menu/menu_background.png',
                    Camera((7.6007, -24.7035, -0.4995), 90.0, 0.0, 1.0343), weighted=False),
    # the LiveArea screenshots, the README's pictures and the icon (D-158): 960x544
    'shot_0_scp173': Picture(                                                                          # 0.19 px
        *_shot('shot_0_scp173'), Camera((2.1, -24.8041, -0.6), 85.0, -10.0, 1.0685),
        smear=((-0.004, 0.15), (-0.0025, 0.06), (-0.001, 0.36), (0.002, 0.19), (0.0035, 0.12), (0.0065, 0.07), (0.012, 0.04)),
        monsters=(Monster('173', 40, (1.45, -25.9, -0.45), None, ((0.0, 0.58), (0.019, 0.29), (0.037, 0.13))),)),
    'shot_2_descent': Picture(                                                                         # 0.22 px
        *_shot('shot_2_descent'), Camera((7.5, -24.7044, -0.9), 180.0, 40.0, 1.0689),
        smear=((-0.0055, 0.08), (-0.004, 0.13), (-0.0025, 0.10), (-0.001, 0.16), (0.002, 0.17), (0.004, 0.08), (0.0068, 0.10),
               (0.01, 0.08), (0.015, 0.07), (0.041, 0.03)),
        monsters=(Monster('mental', 250, (7.5, -26.51, -2.1075), None,
                          ((0.0, 0.37), (0.01, 0.16), (0.019, 0.07), (0.028, 0.09), (0.08, 0.09), (0.11, 0.10),
                           (0.23, 0.12))),)),
    'shot_3_floor13': Picture(                                                                         # 0.11 px
        *_shot('shot_3_floor13'), Camera((0.9, -24.7074, -0.6), 95.0, -4.0, 1.0309),
        smear=((-0.0025, 0.13), (-0.001, 0.45), (0.002, 0.38), (0.0035, 0.04)), sign_font=SIGN_FONT),
    'shot_4_wanderer': Picture(                                                                        # 0.55 px
        *_shot('shot_4_wanderer'), Camera((6.0, -24.7005, -0.5), 80.0, 0.0, 1.0688),
        smear=((-0.004, 0.09), (-0.0025, 0.19), (-0.001, 0.30), (0.002, 0.27), (0.0035, 0.08), (0.006, 0.07)),
        monsters=(Monster('clothwander', 10, (4.6, -25.9, -0.55), 180.0,
                          ((0.0, 0.45), (0.01, 0.23), (0.019, 0.13), (0.18, 0.06), (0.23, 0.13))),)),
    'icon_hallway': Picture(                                                                           # 0.29 px
        *_shot('icon_hallway'), Camera((5.5, -24.7072, -0.5), 90.0, 0.0, 1.0306),
        smear=((-0.0025, 0.23), (-0.001, 0.35), (0.002, 0.42))),
}


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _unit(a):
    length = math.sqrt(_dot(a, a))
    return (a[0] / length, a[1] / length, a[2] / length) if length > 1e-12 else None


def axes(camera):
    """(right, up, forward) of a Blitz camera: left-handed, yaw turns left, positive pitch looks down."""
    y, p, r = (math.radians(a) for a in (camera.yaw, camera.pitch, camera.roll))
    cy, sy, cp, sp = (round(f, 12) for f in (math.cos(y), math.sin(y), math.cos(p), math.sin(p)))
    forward = (-sy * cp, -sp, cy * cp)
    right, up = (cy, 0.0, sy), (-sy * sp, cp, cy * sp)
    c, s = math.cos(r), math.sin(r)
    return (tuple(a * c - b * s for a, b in zip(right, up)), tuple(b * c + a * s for a, b in zip(right, up)), forward)


def wall_values():
    """({texture: (normal map, scaleV, offsetV, strength, tone, shearX, shearZ)}, light rise, light w), from the sources."""
    table = (ROOT / 'src/game/bump_maps.h').read_text()
    walls = {}
    for texture, normal, row in re.findall(r'\{"([^"]+)\.t9", "([^"]+)\.nm", ([^}]*)\}', table):
        values = []
        for item in row.split(','):
            number = 1.0
            for i, part in enumerate(item.strip().split('/')):
                value = float(part.strip().rstrip('f'))
                number = value if i == 0 else number / value
            values.append(number)
        walls[texture] = (normal, *values)
    light = (ROOT / 'src/core/bump_light.h').read_text()
    rise = float(re.search(r'kBumpLightRise = ([0-9.e+]+)f', light).group(1))
    w = float(re.search(r'kBumpLightW = ([0-9.]+)f \* kBumpLightRise', light).group(1)) * rise
    return walls, rise, w


def _source(path):
    """The original's file of a normalised media path (the reference folder keeps the original spelling)."""
    folder = plan.GAME_DIR
    for part in path.split('/'):
        folder = next(p for p in folder.iterdir() if p.name.lower() == part)
    return folder


@functools.lru_cache(maxsize=None)
def normal_levels(path):
    """[(width, height, x bytes, y bytes)] of a normal map's pack entry, decoded as the GPU samples it (x alpha, y green)."""
    entry = normal_maps.convert(_source(path), path)
    head, body = textures.parse_entry(entry['data'])
    width, height = entry['width'], entry['height']
    levels, offset = [], 0
    for _ in range(head['mips']):
        padded = ((width + 3) // 4 * 4, (height + 3) // 4 * 4)
        size = padded[0] * padded[1]
        image = Image.frombytes('RGBA', padded, bytes(body[offset:offset + size]), 'bcn', 3).crop((0, 0, width, height))
        levels.append((width, height, image.getchannel('A').tobytes(), image.getchannel('G').tobytes()))
        offset += size
        width, height = max(1, width // 2), max(1, height // 2)
    return levels


@functools.lru_cache(maxsize=None)
def grey_levels(path):
    """[(width, height, bytes)]: a picture's mips, grey, 512 x 512 at most; the weights of a smeared or anti-aliased pixel."""
    image = Image.open(_source(path)).convert('L')
    image = image.resize((min(image.width, 512), min(image.height, 512)), Image.Resampling.BOX)
    levels = []
    while True:
        levels.append((image.width, image.height, image.tobytes()))
        if image.size == (1, 1):
            return levels
        image = image.resize((max(1, image.width // 2), max(1, image.height // 2)), Image.Resampling.BOX)


def tangents(surface):
    """core/tangent_basis.h: per vertex (u direction, v direction) as the shader reads them from the stored bytes."""
    count = len(surface.verts)
    u_sum, v_sum, faces = ([[0.0, 0.0, 0.0] for _ in range(count)] for _ in range(3))
    for triangle in surface.tris:
        a, b, c = (surface.verts[i] for i in triangle)
        e1, e2 = _sub(b.coords, a.coords), _sub(c.coords, a.coords)
        face = _unit(_cross(e1, e2))
        if face is None:
            continue
        for i in triangle:
            faces[i] = [p + q for p, q in zip(faces[i], face)]
        du1, dv1 = b.uv0[0] - a.uv0[0], b.uv0[1] - a.uv0[1]
        du2, dv2 = c.uv0[0] - a.uv0[0], c.uv0[1] - a.uv0[1]
        det = du1 * dv2 - du2 * dv1
        if abs(det) <= 1e-9:
            continue
        sign = -1.0 if det < 0 else 1.0
        u = _unit(tuple((e1[k] * dv2 - e2[k] * dv1) * sign for k in range(3)))
        v = _unit(tuple((e2[k] * du1 - e1[k] * du2) * sign for k in range(3)))
        if u is None or v is None or abs(_dot(u, v)) > 0.98:
            continue
        for i in triangle:
            u_sum[i] = [p + q for p, q in zip(u_sum[i], u)]
            v_sum[i] = [p + q for p, q in zip(v_sum[i], v)]

    out = []
    for u_total, v_total, face_total in zip(u_sum, v_sum, faces):
        u, v = _unit(u_total), _unit(v_total)
        if u is None or v is None or _unit(_cross(u_total, v_total)) is None:
            face = _unit(face_total) or (0.0, 0.0, 1.0)     # nothing usable: a pair at right angles to the faces
            u = _unit(_cross((0.0, 1.0, 0.0) if abs(face[1]) < 0.9 else (1.0, 0.0, 0.0), face))
            v = _cross(face, u)
        out.append(tuple(tuple(math.floor(min(1.0, max(-1.0, c)) * 127.0 + 0.5) / 127.0 for c in d) for d in (u, v)))
    return out


def floor_transform(n, p):
    """CreateFloor: even floors at (0, -2n, 0); odd floors turned by 180 degrees at (8, -2n, -7)."""
    if n % 2 == 0:
        return (p[0], p[1] - 2 * n, p[2])
    return (8 - p[0], p[1] - 2 * n, -7 - p[2])


# A triangle is (texture, is a wall, drawn from both sides, three corners). A corner is (x, y, z in camera space, u, v,
# lx, ly, lz): the last three are the light in the wall's tangent space (world_ffp_bump.vert), zero elsewhere.

def room_triangles(camera, walls, rise, w):
    """The stairwell of FLOORS."""
    eye, (right, up, forward) = camera.eye, axes(camera)
    data = (plan.GAME_DIR / 'GFX/map.x').read_bytes()
    root, _ = mesh.load_x(data, 'gfx', 'GFX/map.x')
    light = (eye[0], eye[1] + rise, eye[2])
    for surface in mesh.collapse(root):
        texture = surface.brush.tex[0].path
        wall = walls.get(texture)
        basis = tangents(surface) if wall else None
        shear_x, shear_z = wall[5:] if wall else (0.0, 0.0)

        def sheared(d):
            return (d[0], d[1] + shear_x * d[0] + shear_z * d[2], d[2])
        for n in FLOORS:
            turn = 1.0 if n % 2 == 0 else -1.0
            corners = []
            for i, vertex in enumerate(surface.verts):
                world = floor_transform(n, vertex.coords)
                relative = _sub(world, eye)
                vlight = (0.0, 0.0, 0.0)
                if wall:
                    axis_u, axis_v = (_unit(sheared((turn * t[0], t[1], turn * t[2]))) for t in basis[i])
                    normal = _unit(_cross(axis_u, axis_v))
                    lit = sheared(world)                    # the model matrix of the light (core/bump_light.h)
                    if _dot(normal, _sub((light[0], light[1] - w, light[2]), lit)) < 0:
                        normal = (-normal[0], -normal[1], -normal[2])
                    to_light = _sub(light, lit)
                    vlight = (_dot(to_light, axis_u), _dot(to_light, axis_v), _dot(to_light, normal))
                corners.append((_dot(relative, right), _dot(relative, up), _dot(relative, forward)) + vertex.uv0 + vlight)
            for triangle in surface.tris:
                yield texture, bool(wall), False, [corners[i] for i in triangle]


@functools.lru_cache(maxsize=None)
def monster_model():
    """GFX/npc/mental.b3d as the pipeline converts it (every monster is this model, with another skin)."""
    data = (plan.GAME_DIR / 'GFX/npc/mental.b3d').read_bytes()
    entry = mesh.convert_bytes(data, 'GFX/npc/mental.b3d', 'LoadAnimMesh', frozenset(),
                               frozenset(cli._media_files(plan.GAME_DIR)))
    return mesh_reader.read_entry(entry['data'], (entry['meta0'], entry['meta1']), frozenset())


def monster_triangles(camera, monster):
    """The model posed as the original poses it (tests/skin_pose.py), wearing its skin."""
    model = monster_model()
    eye, (right, up, forward) = camera.eye, axes(camera)
    px, py, pz = monster.position
    # enemies.ts: the enemy turns to the eye, seen from its pivot
    yaw = monster.yaw if monster.yaw is not None else math.degrees(-math.atan2(eye[0] - px, eye[2] - pz))
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    skinned = skin_pose.skin_vertices(model, skin_pose.set_anim_time(monster.frame, MONSTER_FRAMES))
    uvs = [uv for surface in model['surfaces'] for uv in surface['uv0']]
    corners = []
    for (x, y, z), uv in zip(skinned, uvs):
        x, y, z = x * MONSTER_SCALE, y * MONSTER_SCALE, z * MONSTER_SCALE
        relative = _sub((px + c * x - s * z, py + y, pz + s * x + c * z), eye)
        corners.append((_dot(relative, right), _dot(relative, up), _dot(relative, forward)) + tuple(uv) + (0.0,) * 3)
    base = 0
    for surface in model['surfaces']:
        for triangle in surface['indices']:
            yield f'gfx/npc/{monster.skin}.jpg', False, True, [corners[base + i] for i in triangle]
        base += len(surface['positions'])


def sign_triangles(camera):
    """The floor signs (game.bb:2100-2117): the face of a cube of half size 0.25 that looks into the stairwell; u, v
    across the sign's canvas."""
    eye, (right, up, forward) = camera.eye, axes(camera)
    for n in FLOORS:
        if n % 2 == 0:
            x, z_left, z_right = -0.24 + 0.25, -0.75, -0.25
        else:
            x, z_left, z_right = 8.24 - 0.25, -6.25, -6.75
        top, bottom = -2 * n - 0.6 + 0.25, -2 * n - 0.6 - 0.25
        corners = []
        for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
            relative = _sub((x, bottom if v else top, z_right if u else z_left), eye)
            uv = (2 / 512 + u * 508 / 512, 2 / 512 + v * 508 / 512)        # sign-atlas.ts insets two pixels
            corners.append((_dot(relative, right), _dot(relative, up), _dot(relative, forward)) + uv + (0.0,) * 3)
        for triangle in ((0, 1, 2), (0, 2, 3)):
            yield f'sign:{n}', False, True, [corners[i] for i in triangle]


def clip_near(corners):
    out = []
    for i, a in enumerate(corners):
        b = corners[(i + 1) % len(corners)]
        if a[2] >= NEAR:
            out.append(a)
        if (a[2] >= NEAR) != (b[2] >= NEAR):
            t = (NEAR - a[2]) / (b[2] - a[2])
            out.append(tuple(p + (q - p) * t for p, q in zip(a, b)))
    return out


def rasterise(width, height, tan_across, geometry):
    """(per pixel the index of the nearest face or -1, the faces). A face is (texture, wall, 1/z plane, u, v, lx, ly, lz
    planes); a plane is (at0, d/dx, d/dy) over the screen, the last five of value/z."""
    tan_down = tan_across * height / width
    depth = [0.0] * (width * height)                 # 1 / z, larger is nearer
    nearest = [-1] * (width * height)
    faces = []
    for texture, wall, two_sided, corners in geometry:
        polygon = clip_near(corners)
        projected = []
        for c in polygon:
            q = 1.0 / c[2]
            projected.append(((c[0] * q / tan_across + 1.0) * 0.5 * width, (1.0 - c[1] * q / tan_down) * 0.5 * height, q,
                              tuple(value * q for value in c[3:])))
        for k in range(1, len(projected) - 1):
            a, b, c = projected[0], projected[k], projected[k + 1]
            area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            if two_sided and area < 0:
                b, c, area = c, b, -area
            if area <= 1e-9:                        # a back face (front faces are clockwise on the screen) or a sliver
                continue
            first_x = max(0, int(math.floor(min(a[0], b[0], c[0]) - 0.5)))
            last_x = min(width - 1, int(math.ceil(max(a[0], b[0], c[0]))))
            first_y = max(0, int(math.floor(min(a[1], b[1], c[1]) - 0.5)))
            last_y = min(height - 1, int(math.ceil(max(a[1], b[1], c[1]))))
            if first_x > last_x or first_y > last_y:
                continue
            # every interpolated value is value(x, y) = at0 + x * ddx + y * ddy over the screen
            weights = []
            for p, r in ((b, c), (c, a), (a, b)):
                ddx, ddy = (p[1] - r[1]) / area, (r[0] - p[0]) / area
                weights.append(((p[0] * r[1] - p[1] * r[0]) / area, ddx, ddy))

            def plane(va, vb, vc):
                return tuple(va * weights[0][j] + vb * weights[1][j] + vc * weights[2][j] for j in range(3))
            q_plane = plane(a[2], b[2], c[2])
            face = len(faces)
            faces.append((texture, wall, q_plane, [plane(a[3][j], b[3][j], c[3][j]) for j in range(5)]))
            for y in range(first_y, last_y + 1):
                sy = y + 0.5
                for x in range(first_x, last_x + 1):
                    sx = x + 0.5
                    if any(w0 + sx * wx + sy * wy < -1e-9 for w0, wx, wy in weights):
                        continue
                    q = q_plane[0] + sx * q_plane[1] + sy * q_plane[2]
                    index = y * width + x
                    if q <= depth[index]:
                        continue
                    depth[index] = q
                    nearest[index] = face
    return nearest, faces


def bilinear(level, u, v):
    """Repeat wrap; returns the slope (x, y) as the shader decodes it."""
    width, height, xs, ys = level
    px, py = u * width - 0.5, v * height - 0.5
    x0, y0 = math.floor(px), math.floor(py)
    fx, fy = px - x0, py - y0
    x0, x1 = x0 % width, (x0 + 1) % width
    y0, y1 = (y0 % height) * width, (y0 + 1) % height * width
    w00, w10, w01, w11 = (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy
    i00, i10, i01, i11 = y0 + x0, y0 + x1, y1 + x0, y1 + x1
    x = xs[i00] * w00 + xs[i10] * w10 + xs[i01] * w01 + xs[i11] * w11
    y = ys[i00] * w00 + ys[i10] * w10 + ys[i01] * w01 + ys[i11] * w11
    return x * 2.0 / 255.0 - 1.0, y * 2.0 / 255.0 - 1.0


def slope_at(levels, u, v, lod):
    """Trilinear, no LOD bias (D-173 leaves the normal maps out)."""
    lod = min(max(lod, 0.0), len(levels) - 1.0)
    low = int(lod)
    near = bilinear(levels[low], u, v)
    if lod == low:
        return near
    far = bilinear(levels[low + 1], u, v)
    t = lod - low
    return near[0] + (far[0] - near[0]) * t, near[1] + (far[1] - near[1]) * t


class Frame:
    """One projection of triangles: what each pixel shows and, on a wall, the relief's factor there."""

    def __init__(self, camera, geometry, width, height, walls):
        self.walls, self.width, self.height = walls, width, height
        self.nearest, self.faces = rasterise(width, height, 1.0 / camera.zoom, geometry)
        self.normals = {name: normal_levels(values[0]) for name, values in walls.items()
                        if any(face[0] == name for face in self.faces)}
        self.per_pixel = (width / GAME_SIZE[0], height / GAME_SIZE[1])  # pixels here per pixel of the game's screen

    def attributes(self, x, y, face):
        """(z, u, v, lx, ly, lz, du/dx, dv/dx, du/dy, dv/dy) at the centre of pixel (x, y)."""
        _, _, q_plane, values = self.faces[face]
        sx, sy = x + 0.5, y + 0.5
        z = 1.0 / (q_plane[0] + sx * q_plane[1] + sy * q_plane[2])
        u, v, lx, ly, lz = [(p[0] + sx * p[1] + sy * p[2]) * z for p in values]
        u_plane, v_plane = values[0], values[1]
        return (z, u, v, lx, ly, lz, (u_plane[1] - u * q_plane[1]) * z, (v_plane[1] - v * q_plane[1]) * z,
                (u_plane[2] - u * q_plane[2]) * z, (v_plane[2] - v * q_plane[2]) * z)

    def relief(self, texture, attributes):
        """The number world_ffp_bump multiplies the lit wall by (strength and tone included)."""
        _, scale_v, offset_v, strength, tone = self.walls[texture][:5]
        levels = self.normals[texture]
        map_width, map_height = levels[0][0], levels[0][1]
        _, u, v, lx, ly, lz, dudx, dvdx, dudy, dvdy = attributes
        texels = max(math.hypot(dudx * map_width, dvdx * scale_v * map_height) * self.per_pixel[0],
                     math.hypot(dudy * map_width, dvdy * scale_v * map_height) * self.per_pixel[1])
        x, y = slope_at(levels, u, v * scale_v + offset_v, math.log2(texels) if texels > 0 else 0.0)
        length = math.sqrt(lx * lx + ly * ly + lz * lz)
        relief = (x * lx + y * ly) / length - 0.5 * (x * x + y * y) * max(lz / length, 0.0)
        return max(0.0, 1.0 + strength * relief) * tone


def room(picture, width, height):
    """The stairwell and its signs as the picture's camera sees them."""
    walls, rise, w = wall_values()
    camera = picture.camera
    return Frame(camera, [*room_triangles(camera, walls, rise, w), *sign_triangles(camera)], width, height, walls)


def sharp_factors(picture, width, height):
    """Per pixel the factor: the relief on a wall, 1.0 elsewhere."""
    frame = room(picture, width, height)
    out = [1.0] * (width * height)
    for index, face in enumerate(frame.nearest):
        if face >= 0 and frame.faces[face][1]:
            y, x = divmod(index, width)
            out[index] = frame.relief(frame.faces[face][0], frame.attributes(x, y, face))
    return out


def samples(frame):
    """{pixel index: (1/z, brightness, brightness x (factor - 1))} of what a frame shows: how bright a sample is in the
    picture (texture x fog) and, on a wall, what the relief adds to it."""
    out = {}
    fog_near, fog_far = FOG
    for index, face in enumerate(frame.nearest):
        if face < 0:
            continue
        y, x = divmod(index, frame.width)
        texture, wall = frame.faces[face][:2]
        attributes = frame.attributes(x, y, face)
        z, u, v = attributes[:3]
        fog = min(1.0, max(0.0, (fog_far - z) / (fog_far - fog_near)))
        name = 'gfx/sign.jpg' if texture.startswith('sign:') else texture
        levels = grey_levels(name)
        texels = max(math.hypot(attributes[6], attributes[7]), math.hypot(attributes[8], attributes[9])) * levels[0][0]
        level_width, level_height, data = levels[min(len(levels) - 1, max(0, int(math.log2(max(texels, 1.0)))))]
        grey = data[int(v % 1.0 * level_height) % level_height * level_width + int(u % 1.0 * level_width) % level_width]
        bright = (grey + 1.0) * fog
        out[index] = (1.0 / z, bright, bright * (frame.relief(texture, attributes) - 1.0) if wall else 0.0)
    return out


def weighted_factors(picture, width, height):
    """As sharp_factors for an anti-aliased or smeared picture: rendered at twice the size, every sample weighted by its
    brightness and averaged over the pixel, over the monster's ghosts and over the blur's zooms."""
    still = samples(room(picture, 2 * width, 2 * height))
    light = [0.0] * (width * height)        # sum of the samples' brightness
    change = [0.0] * (width * height)       # sum of brightness x (factor - 1)

    def add(index, sample, weight):
        y, x = divmod(index, 2 * width)
        pixel = (y // 2) * width + x // 2
        light[pixel] += weight * sample[1]
        change[pixel] += weight * sample[2]

    for index, sample in still.items():
        add(index, sample, 1.0)
    for monster in picture.monsters:        # one in a picture: each ghost hides part of what stands behind it
        total = sum(weight for _, weight in monster.ghosts)
        for height_above, weight in monster.ghosts:
            x, y, z = monster.position
            geometry = monster_triangles(picture.camera, monster._replace(position=(x, y + height_above, z)))
            front = samples(Frame(picture.camera, geometry, 2 * width, 2 * height, {}))
            for index, sample in front.items():
                behind = still.get(index)
                if behind is None or sample[0] > behind[0]:
                    add(index, sample, weight / total)
                    if behind is not None:
                        add(index, behind, -weight / total)
    if picture.smear:
        light, change = smear(light, change, width, height, picture.camera.zoom, picture.smear)
    return [1.0 + (c / l if l > 1e-6 else 0.0) for c, l in zip(change, light)]


def smear(light, change, width, height, zoom, mix):
    """The feedback blur of a still camera whose zoom pulses: every other frame is the same view at another zoom, that
    is, this one scaled about the middle of the screen. `mix` is ((zoom behind this one, weight), ...)."""
    total = sum(weight for _, weight in mix)
    out_light, out_change = [0.0] * len(light), [0.0] * len(change)

    def positions(size, scale):
        result = []
        for i in range(size):
            source = min(max((i + 0.5 - size / 2) * scale + size / 2 - 0.5, 0.0), size - 1.0)
            low = int(source)
            result.append((low, min(low + 1, size - 1), source - low))
        return result
    for behind, weight in mix:
        scale = zoom / (zoom - behind)      # where this frame shows what that one showed at a pixel
        columns, rows = positions(width, scale), positions(height, scale)
        weight /= total
        for y, (y0, y1, fy) in enumerate(rows):
            for source, target in ((light, out_light), (change, out_change)):
                above, below = source[y0 * width:(y0 + 1) * width], source[y1 * width:(y1 + 1) * width]
                line = [a + (b - a) * fy for a, b in zip(above, below)]
                start = y * width
                for x, (x0, x1, fx) in enumerate(columns):
                    target[start + x] += weight * (line[x0] + (line[x1] - line[x0]) * fx)
    return out_light, out_change


def apply(flat, factors):
    data = bytearray(flat.tobytes())
    for i, factor in enumerate(factors):
        if factor != 1.0:
            for k in range(3 * i, 3 * i + 3):
                data[k] = min(255, int(data[k] * factor + 0.5))
    return Image.frombytes('RGB', flat.size, bytes(data))


# --- the digits on the floor sign ------------------------------------------------------------------------------------
# The floor-13 render shows the original's font, which the port replaces (D-193), and draws it larger than the game does
# (a canvas font of 128 px per em; the game's LoadFont height 128 is about 100). The digits are redrawn: the light on the
# sign is estimated from the face around them, the old digits are painted over with sign.jpg under that light, and the
# new ones are drawn as the game draws them on its sign, with the sign's perspective.

SIGN_TEXT = '13'
SIGN_HEIGHT = 128             # game.bb LoadFont("GFX\\Pretext.TTF", 128): the pipeline's gfx/pretext.ttf.f128
OLD_EM = 128                  # the render's own digits, to paint them over: sign-atlas.ts ctx.font = '128px SCPPretext'
OLD_AT = (256, 244)           # the anchor that puts Pillow's "13" where the picture's is, on the 512 x 512 canvas
# The port's blur as it left the digits: ((scale about the middle of the screen, weight), ...), fitted to the old digits
# by least squares. It gives them their soft edge; the weights add up to 0.97, so black is not quite black.
SIGN_MIX = ((0.995, 0.130), (0.9975, 0.191), (1.0, 0.195), (1.0025, 0.151), (1.005, 0.095), (1.0075, 0.025),
            (1.01, 0.017), (1.0125, 0.044), (1.015, 0.029), (1.03, 0.021), (1.0325, 0.020), (1.04, 0.050))
REPLACED_FONT = plan.GAME_DIR / 'GFX/Pretext.TTF'


def _old_mask():
    canvas = Image.new('L', (512, 512), 0)
    ImageDraw.Draw(canvas).text(OLD_AT, SIGN_TEXT, font=ImageFont.truetype(str(REPLACED_FONT), OLD_EM), fill=255,
                                anchor='mm')
    return canvas


def game_digits(font_path):
    """The game's 512 x 512 sign canvas with its text in the font of `font_path`: the pipeline's 1-bit glyphs, placed as
    Text(256, 256, text, True, True) places them (engine/draw2d/canvas_text.cpp)."""
    data = Path(font_path).read_bytes()
    gdi = ttf.gdi_font(ttf.TTF(data), SIGN_HEIGHT)
    glyphs = fonts.rasterise(data, gdi, [ord(c) for c in SIGN_TEXT], fonts.ALIASED['gfx/pretext.ttf'])
    canvas = Image.new('L', (512, 512), 0)
    pen, top = 256 - sum(g.advance for g in glyphs) // 2, 256 - gdi.height // 2
    for g in glyphs:
        ink = Image.frombytes('L', (g.w, g.h), g.pixels)
        canvas.paste(ink, (pen + g.xoff, top + g.yoff), ink)
        pen += g.advance
    return canvas


def _solve(matrix, vector):
    """Gaussian elimination with partial pivoting."""
    n = len(vector)
    rows = [list(row) + [value] for row, value in zip(matrix, vector)]
    for c in range(n):
        pivot = max(range(c, n), key=lambda r: abs(rows[r][c]))
        rows[c], rows[pivot] = rows[pivot], rows[c]
        for r in range(c + 1, n):
            f = rows[r][c] / rows[c][c]
            rows[r] = [a - f * b for a, b in zip(rows[r], rows[c])]
    out = [0.0] * n
    for r in range(n - 1, -1, -1):
        out[r] = (rows[r][n] - sum(rows[r][k] * out[k] for k in range(r + 1, n))) / rows[r][r]
    return out


def redraw_sign_digits(picture, image, font_path):
    """`image`, a picture of the floor sign from `picture`'s camera that shows the old digits, with them drawn in the font
    of `font_path`."""
    width, height = image.size
    old = image.load()
    frame = room(picture, 2 * width, 2 * height)
    sign = Image.open(_source('gfx/sign.jpg')).convert('RGB').resize((512, 512))
    texel = sign.load()
    before, after = _old_mask(), game_digits(font_path)
    # the render maps the canvas onto the face two pixels in from each side (sign-atlas.ts), the game onto all of it
    inset = Image.new('L', (512, 512), 0)
    inset.paste(after.resize((508, 508), Image.Resampling.BILINEAR), (2, 2))
    either = Image.composite(Image.new('L', (512, 512), 255), before.point(lambda v: 255 if v > 8 else 0),
                             inset.point(lambda v: 255 if v > 8 else 0))
    # every pixel within reach of a digit, the old ones' soft fringe included, soft at its own edge
    region = either.filter(ImageFilter.MaxFilter(25)).filter(ImageFilter.GaussianBlur(3)).load()
    new_cover = after.load()

    def at(load, u, v):
        x, y = min(max(u * 512 - 0.5, 0.0), 510.999), min(max(v * 512 - 0.5, 0.0), 510.999)
        x0, y0 = int(x), int(y)
        fx, fy = x - x0, y - y0
        corners = ((load[x0, y0], (1 - fx) * (1 - fy)), (load[x0 + 1, y0], fx * (1 - fy)),
                   (load[x0, y0 + 1], (1 - fx) * fy), (load[x0 + 1, y0 + 1], fx * fy))
        if isinstance(corners[0][0], tuple):
            return tuple(sum(value[k] * w for value, w in corners) for k in range(3))
        return sum(value * w for value, w in corners)

    pixels = {}                          # pixel -> [samples, albedo (rgb), ink of the new digits, alpha]
    for index, face in enumerate(frame.nearest):
        if face < 0 or not frame.faces[face][0].startswith('sign:'):
            continue
        sy, sx = divmod(index, 2 * width)
        _, u, v = frame.attributes(sx, sy, face)[:3]
        entry = pixels.setdefault((sx // 2, sy // 2), [0, [0.0] * 3, 0.0, 0.0])
        albedo = at(texel, u, v)
        entry[0] += 1
        for k in range(3):
            entry[1][k] += albedo[k]
        entry[2] += at(new_cover, (u * 512 - 2) / 508, (v * 512 - 2) / 508) / 255      # u, v of the whole face
        entry[3] += at(region, u, v) / 255

    def ink(x, y):
        entry = pixels.get((x, y))
        return entry[2] / entry[0] if entry else 0.0

    def blurred_ink(x, y):
        total = 0.0
        for scale, weight in SIGN_MIX:
            gx = (x + 0.5 - width / 2) * scale + width / 2 - 0.5
            gy = (y + 0.5 - height / 2) * scale + height / 2 - 0.5
            x0, y0 = math.floor(gx), math.floor(gy)
            fx, fy = gx - x0, gy - y0
            total += weight * (ink(x0, y0) * (1 - fx) * (1 - fy) + ink(x0 + 1, y0) * fx * (1 - fy)
                               + ink(x0, y0 + 1) * (1 - fx) * fy + ink(x0 + 1, y0 + 1) * fx * fy)
        return total

    # the light on the sign: a cubic over the screen, per channel, fitted where no digit is near
    def terms(x, y):
        x, y = x / width - 0.5, y / height - 0.5
        return (1, x, y, x * x, x * y, y * y, x ** 3, x * x * y, x * y * y, y ** 3)
    light = []
    for k in range(3):
        normal = [[0.0] * 10 for _ in range(10)]
        right = [0.0] * 10
        for (x, y), (count, albedo, _, alpha) in pixels.items():
            if count < 4 or alpha > 0.01:
                continue
            a, value = terms(x, y), old[x, y][k]
            scale = albedo[k] / count            # value = light x albedo
            for i in range(10):
                right[i] += a[i] * scale * value
                for j in range(10):
                    normal[i][j] += a[i] * a[j] * scale * scale
        light.append(_solve(normal, right))

    out = image.copy()
    target = out.load()
    for (x, y), (count, albedo, _, alpha) in pixels.items():
        alpha = min(1.0, 1.5 * alpha / count)
        if alpha <= 0.0:
            continue
        a = terms(x, y)
        keep = (1 - blurred_ink(x, y)) / count
        drawn = [sum(c * f for c, f in zip(light[k], a)) * albedo[k] * keep for k in range(3)]
        target[x, y] = tuple(min(255, max(0, int(old[x, y][k] * (1 - alpha) + drawn[k] * alpha + 0.5))) for k in range(3))
    return out


def render(name):
    picture = PICTURES[name]
    flat = Image.open(picture.flat).convert('RGB')
    factors = weighted_factors if picture.weighted else sharp_factors
    image = apply(flat, factors(picture, *flat.size))
    return redraw_sign_digits(picture, image, picture.sign_font) if picture.sign_font else image


def main(arguments):
    for name in arguments or PICTURES:
        out = PICTURES[name].out
        render(name).save(out, optimize=True)
        print(f'{out.relative_to(ROOT)}: {out.stat().st_size} bytes')


if __name__ == '__main__':
    main(sys.argv[1:])
