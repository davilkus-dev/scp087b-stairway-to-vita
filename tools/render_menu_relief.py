#!/usr/bin/env python3
"""Draws the game's wall relief (D-188) onto the main menu's background render (D-159).

    python3 tools/render_menu_relief.py          # writes tools/art_sources/menu/menu_background.png

The render itself was made with the owner's WebGL port, which has no normal maps: it is kept as
menu_background_flat.png. This script multiplies each of its wall pixels by the factor world_ffp_bump applies to a wall
in the game, so nothing else of the picture changes. It is not a renderer of the game: it projects map.x with the
render's camera, and for every brick wall pixel evaluates the two relief formulas of the shader (vertex and fragment)
with the game's tangents, packed normal map, light and values. The fog is black and the vignette multiplies, so the
factor goes straight onto the finished pixel. Standard library and Pillow.
"""
import math
import re
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

from assets import mesh, normal_maps, plan, textures  # noqa: E402

FOLDER = ROOT / 'tools/art_sources/menu'
FLAT, OUT = FOLDER / 'menu_background_flat.png', FOLDER / 'menu_background.png'

# The camera of the render. Position and yaw: art_sources/menu/scenes.json (player at (7.6, -25.28, -0.5), eye 0.58 above,
# yaw 90, pitch 0); the web port keeps 90 degrees across. The screenshot also caught a moment of the port's head bob and
# zoom pulse, which its sources do not give: roll and zoom were measured against the picture (126 patches matched, left
# over 0.1 pixels of 1920; measured once, that script is not kept).
EYE = (7.6007, -24.7035, -0.4995)
ROLL = math.radians(1.0)
RIGHT, UP, FORWARD = (0.0, -math.sin(ROLL), math.cos(ROLL)), (0.0, math.cos(ROLL), math.sin(ROLL)), (-1.0, 0.0, 0.0)
TAN_ACROSS = 1.0 / 1.0343
NEAR = 0.05
FLOORS = (10, 11, 12, 13, 14)       # the camera stands on the floor of CreateFloor's n = 12
GAME_SIZE = (960, 544)              # the mip level of the normal map is the one the Vita picks at this size


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _unit(a):
    length = math.sqrt(_dot(a, a))
    return (a[0] / length, a[1] / length, a[2] / length) if length > 1e-12 else None


def wall_values():
    """scaleV, offsetV, strength, tone, shearX, shearZ of brickwall.jpg, and the light's rise and w, from the sources."""
    table = (ROOT / 'src/game/bump_maps.h').read_text()
    row = re.search(r'\{"gfx/brickwall\.jpg\.t9", "gfx/bump\.jpg\.nm", ([^}]*)\}', table).group(1)
    values = []
    for item in row.split(','):
        number = 1.0
        for i, part in enumerate(item.strip().split('/')):
            value = float(part.strip().rstrip('f'))
            number = value if i == 0 else number / value
        values.append(number)
    light = (ROOT / 'src/core/bump_light.h').read_text()
    rise = float(re.search(r'kBumpLightRise = ([0-9.e+]+)f', light).group(1))
    w = float(re.search(r'kBumpLightW = ([0-9.]+)f \* kBumpLightRise', light).group(1)) * rise
    return values, rise, w


def normal_levels():
    """[(width, height, x bytes, y bytes)] of bump.jpg's pack entry, decoded as the GPU samples it (x alpha, y green)."""
    source = next(p for p in (plan.GAME_DIR / 'GFX').iterdir() if p.name.lower() == 'bump.jpg')
    entry = normal_maps.convert(source, 'gfx/bump.jpg')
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


def triangles(shear_x, shear_z, rise, w):
    """Every triangle of the placed floors as three corners (x, y, z in camera space, u, v, lx, ly, lz); the last three are
    the light in the wall's tangent space (world_ffp_bump.vert), zero on floors and ceilings."""
    data = (plan.GAME_DIR / 'GFX/map.x').read_bytes()
    root, _ = mesh.load_x(data, 'gfx', 'GFX/map.x')
    light = (EYE[0], EYE[1] + rise, EYE[2])

    def sheared(d):
        return (d[0], d[1] + shear_x * d[0] + shear_z * d[2], d[2])
    for surface in mesh.collapse(root):
        wall = surface.brush.tex[0].path == 'gfx/brickwall.jpg'
        basis = tangents(surface) if wall else None
        for n in FLOORS:
            turn = 1.0 if n % 2 == 0 else -1.0
            corners = []
            for i, vertex in enumerate(surface.verts):
                world = floor_transform(n, vertex.coords)
                relative = _sub(world, EYE)
                vlight = (0.0, 0.0, 0.0)
                if wall:
                    axis_u, axis_v = (_unit(sheared((turn * t[0], t[1], turn * t[2]))) for t in basis[i])
                    normal = _unit(_cross(axis_u, axis_v))
                    lit = sheared(world)                    # the model matrix of the light (core/bump_light.h)
                    if _dot(normal, _sub((light[0], light[1] - w, light[2]), lit)) < 0:
                        normal = (-normal[0], -normal[1], -normal[2])
                    to_light = _sub(light, lit)
                    vlight = (_dot(to_light, axis_u), _dot(to_light, axis_v), _dot(to_light, normal))
                corners.append((_dot(relative, RIGHT), _dot(relative, UP), _dot(relative, FORWARD)) + vertex.uv0 + vlight)
            for triangle in surface.tris:
                yield wall, [corners[i] for i in triangle]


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


def rasterise(width, height, geometry):
    """Per pixel: the nearest front face. None, or for a wall (u, v, lx, ly, lz, du/dx, dv/dx, du/dy, dv/dy)."""
    tan_down = TAN_ACROSS * height / width
    depth = [0.0] * (width * height)                 # 1 / z, larger is nearer
    pixels = [None] * (width * height)
    for wall, corners in geometry:
        polygon = clip_near(corners)
        projected = []
        for c in polygon:
            q = 1.0 / c[2]
            projected.append(((c[0] * q / TAN_ACROSS + 1.0) * 0.5 * width, (1.0 - c[1] * q / tan_down) * 0.5 * height, q,
                              tuple(value * q for value in c[3:])))
        for k in range(1, len(projected) - 1):
            a, b, c = projected[0], projected[k], projected[k + 1]
            area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            if area <= 1e-9:                        # a back face (front faces are clockwise on the screen) or a sliver
                continue
            first_x = max(0, int(math.floor(min(a[0], b[0], c[0]) - 0.5)))
            last_x = min(width - 1, int(math.ceil(max(a[0], b[0], c[0]))))
            first_y = max(0, int(math.floor(min(a[1], b[1], c[1]) - 0.5)))
            last_y = min(height - 1, int(math.ceil(max(a[1], b[1], c[1]))))
            # every interpolated value is value(x, y) = at0 + x * ddx + y * ddy over the screen
            weights = []
            for p, r in ((b, c), (c, a), (a, b)):
                ddx, ddy = (p[1] - r[1]) / area, (r[0] - p[0]) / area
                weights.append(((p[0] * r[1] - p[1] * r[0]) / area, ddx, ddy))

            def plane(va, vb, vc):
                return tuple(va * weights[0][j] + vb * weights[1][j] + vc * weights[2][j] for j in range(3))
            q_plane = plane(a[2], b[2], c[2])
            values = [plane(a[3][j], b[3][j], c[3][j]) for j in range(5)]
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
                    if not wall:
                        pixels[index] = None
                        continue
                    z = 1.0 / q
                    u, v, lx, ly, lz = [(p[0] + sx * p[1] + sy * p[2]) * z for p in values]
                    u_plane, v_plane = values[0], values[1]
                    pixels[index] = (u, v, lx, ly, lz,
                                     (u_plane[1] - u * q_plane[1]) * z, (v_plane[1] - v * q_plane[1]) * z,
                                     (u_plane[2] - u * q_plane[2]) * z, (v_plane[2] - v * q_plane[2]) * z)
    return pixels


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


def factors(width, height):
    """Per pixel the number the game's relief multiplies the wall by (strength and tone included); 1.0 elsewhere."""
    (scale_v, offset_v, strength, tone, shear_x, shear_z), rise, w = wall_values()
    levels = normal_levels()
    map_width, map_height = levels[0][0], levels[0][1]
    per_pixel = (width / GAME_SIZE[0], height / GAME_SIZE[1])   # this picture's pixels per pixel of the game's screen
    out = [1.0] * (width * height)
    for index, pixel in enumerate(rasterise(width, height, triangles(shear_x, shear_z, rise, w))):
        if pixel is None:
            continue
        u, v, lx, ly, lz, dudx, dvdx, dudy, dvdy = pixel
        texels = max(math.hypot(dudx * map_width, dvdx * scale_v * map_height) * per_pixel[0],
                     math.hypot(dudy * map_width, dvdy * scale_v * map_height) * per_pixel[1])
        x, y = slope_at(levels, u, v * scale_v + offset_v, math.log2(texels) if texels > 0 else 0.0)
        length = math.sqrt(lx * lx + ly * ly + lz * lz)
        relief = (x * lx + y * ly) / length - 0.5 * (x * x + y * y) * max(lz / length, 0.0)
        out[index] = max(0.0, 1.0 + strength * relief) * tone
    return out


def render():
    flat = Image.open(FLAT).convert('RGB')
    data = bytearray(flat.tobytes())
    for i, factor in enumerate(factors(*flat.size)):
        if factor != 1.0:
            for k in range(3 * i, 3 * i + 3):
                data[k] = min(255, int(data[k] * factor + 0.5))
    return Image.frombytes('RGB', flat.size, bytes(data))


def main():
    render().save(OUT, optimize=True)
    print(f'{OUT.relative_to(ROOT)}: {OUT.stat().st_size} bytes')


if __name__ == '__main__':
    main()
