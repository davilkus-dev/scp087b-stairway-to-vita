"""OB-002 (D-183): the walls' relief from the original's two unused normal maps.

The claims the design rests on are checked on the original files (which wall each map fits, its convention, the alignment of the
second one), then the pipeline's entries, the tangent basis of src/core/tangent_basis.h and the light of src/core/bump_light.h
(D-188; both compiled for the host, the shader's vertex arithmetic redone here) and the wiring (vitaGL code, as text). The shader itself can only be compiled on the console (tools/shader_baker/). Standard library and Pillow.
Not a PC build of the game (D-110); nothing here ran on a Vita.
"""
import cmath
import math
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import dxt, normal_maps, plan, textures  # noqa: E402
import bb_fixes_4  # noqa: E402
import dxt_decode  # noqa: E402

SRC = ROOT / 'src'
GFX = plan.GAME_DIR / 'GFX'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')


def bump_rows():
    """[(wall entry, map entry, scaleV expression, offsetV, strength, tone, shearX, shearZ)] of src/game/bump_maps.h."""
    text = (SRC / 'game/bump_maps.h').read_text()
    rows = re.findall(r'\{"([^"]+)", "([^"]+)", ([^,]+), ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f\}', text)
    return [(row[0], row[1], row[2].replace('f', ''), *(float(value) for value in row[3:])) for row in rows]


def bump_table():
    """[(wall entry, map entry, scaleV expression, offsetV)] of src/game/bump_maps.h."""
    return [row[:4] for row in bump_rows()]


def grey(name, size=None):
    with Image.open(GFX / name) as im:
        g = im.convert('L')
        if size:
            g = g.resize((size, size), Image.Resampling.BOX)
        return list(g.tobytes()), g.width, g.height


def slopes(name, size=None):
    """(x, y, width, height) of a normal map, x and y in -1..1."""
    with Image.open(GFX / name) as im:
        rgb = im.convert('RGB')
        if size:
            rgb = rgb.resize((size, size), Image.Resampling.BOX)
        data = rgb.tobytes()
        return ([b / 127.5 - 1 for b in data[0::3]], [b / 127.5 - 1 for b in data[1::3]], rgb.width, rgb.height)


def ddx(a, w, h):
    return [a[y * w + (x + 1) % w] - a[y * w + (x - 1) % w] for y in range(h) for x in range(w)]


def ddy(a, w, h):
    return [a[((y + 1) % h) * w + x] - a[((y - 1) % h) * w + x] for y in range(h) for x in range(w)]


def correlation(a, b):
    ma, mb = sum(a) / len(a), sum(b) / len(b)
    num = sum((x - ma) * (y - mb) for x, y in zip(a, b))
    return num / math.sqrt(sum((x - ma) ** 2 for x in a) * sum((y - mb) ** 2 for y in b))


def harmonic(profile, k):
    n = len(profile)
    mean = sum(profile) / n
    return sum((v - mean) * cmath.exp(-2j * math.pi * k * i / n) for i, v in enumerate(profile))


def courses(profile):
    """The number of brick courses over one tile: the strongest frequency of a row profile."""
    return max(range(10, 60), key=lambda k: abs(harmonic(profile, k)))


def rows_of(values, w, h):
    return [sum(values[y * w:(y + 1) * w]) / w for y in range(h)]


class TestTheOriginalsFiles(unittest.TestCase):
    def test_bumpmapping_bb_is_included_but_never_applied(self):
        game = '\n'.join(bb_fixes_4.lines('game.bb'))
        self.assertIn('Include "bumpmapping.bb"', game)
        for name in ('InitBump', 'bump.jpg', 'brickwallbump'):
            self.assertNotIn(name.lower(), game.lower())
        bump = '\n'.join(bb_fixes_4.lines('bumpmapping.bb'))
        # it is a cube-map light test: no DOT3 blend (4), and nothing puts its textures on a surface
        self.assertNotRegex(bump, r'TextureBlend\s+\w+\s*,\s*4')
        self.assertNotRegex(bump, r'EntityTexture\s+\w+\s*,\s*(Litex|Reftex|AmbientTex)')
        self.assertFalse(list(GFX.glob('*_pz.png')))  # the light box it loads does not ship

    def test_bump_jpg_is_the_normal_map_of_brickwall_jpg(self):
        x, y, w, h = slopes('bump.jpg')
        g, _, _ = grey('brickwall.jpg', w)
        # the same joints at the same places: x follows d(grey)/dx, y follows d(grey)/dy (y down: +V), mortar (bright) low
        self.assertGreater(correlation(x, ddx(g, w, h)), 0.7)
        self.assertGreater(correlation(y, ddy(g, w, h)), 0.7)
        other, _, _ = grey('brickwall_a2.jpg', w)
        self.assertLess(abs(correlation(x, ddx(other, w, h))), 0.2)

    def test_both_maps_have_the_same_convention(self):
        # x = -dh/du and y = -dh/dv of one height field: the cross derivatives agree (a flipped channel would make this negative)
        for name in ('bump.jpg', 'brickwallbump.jpg'):
            x, y, w, h = slopes(name, 256)
            self.assertGreater(correlation(ddy(x, w, h), ddx(y, w, h)), 0.4, name)

    def test_the_course_counts(self):
        wall = {n: courses(rows_of(*grey(n, 512))) for n in ('brickwall.jpg', 'brickwall_a2.jpg')}
        normal = {}
        for name in ('bump.jpg', 'brickwallbump.jpg'):
            _, y, w, h = slopes(name, 300)
            normal[name] = courses([abs(v) for v in rows_of(ddy(y, w, h), w, h)])
        self.assertEqual(wall, {'brickwall.jpg': 28, 'brickwall_a2.jpg': 28})
        self.assertEqual(normal, {'bump.jpg': 28, 'brickwallbump.jpg': 26})

    def test_the_second_maps_bed_joints_are_put_on_the_walls(self):
        rows = {wall: (scale, offset) for wall, _, scale, offset in bump_table()}
        scale, offset = rows['gfx/brickwall_a2.jpg.t9']
        self.assertEqual(scale, '28.0 / 26.0')
        _, y, w, h = slopes('brickwallbump.jpg', 512)
        depth, total = [], 0.0  # mortar is low: depth = -height = the running sum of y along v (without its mean: it tiles)
        rows_y = rows_of(y, w, h)
        for value in rows_y:
            total += value - sum(rows_y) / len(rows_y)
            depth.append(total)
        mortar = rows_of(*grey('brickwall_a2.jpg', 512))  # bright joints
        # the map is read at v * 28/26 + offset: its joint at frequency 26 must fall on the wall's at 28
        phase = cmath.phase(harmonic(depth, 26)) + 2 * math.pi * 26 * offset - cmath.phase(harmonic(mortar, 28))
        phase = (phase + math.pi) % (2 * math.pi) - math.pi
        self.assertLess(abs(phase) / (2 * math.pi), 0.1)  # within a tenth of a course


class TestThePipeline(unittest.TestCase):
    def test_both_maps_ship_and_the_table_names_them(self):
        items, report = plan.build_plan()
        shipped = {(i.pack, i.path) for i in items}
        for path in normal_maps.NORMAL_MAPS:
            self.assertIn(('game', path), shipped)
        self.assertIn('GFX/bump.jpg', report['unused'])  # still unused by the original
        self.assertEqual(sorted(normal for _, normal, _, _ in bump_table()),
                         sorted(f'{p}.nm' for p in normal_maps.NORMAL_MAPS))
        for wall, _, _, _ in bump_table():
            self.assertIn(('game', wall[:-len('.t9')]), shipped)

    def test_the_entries_hold_x_in_alpha_and_y_in_green(self):
        for base, name in (('gfx/bump.jpg', 'bump.jpg'), ('gfx/brickwallbump.jpg', 'brickwallbump.jpg')):
            entry = normal_maps.convert(GFX / name, base)
            self.assertEqual((entry['path'], entry['width'], entry['height'], entry['mips'], entry['format'], entry['flags']),
                             (base + '.nm', 512, 512, 10, dxt.FORMAT_DXT5, 9))
            self.assertEqual(len(entry['data']), 16 + 349552)  # 0.33 MiB each, DXT5 with a full chain
            _, body = textures.parse_entry(entry['data'])
            decoded = dxt_decode.decode_level(body[:dxt.level_size(512, 512, dxt.FORMAT_DXT5)], 512, 512, 'dxt5')
            source, w, h, _ = textures.decode(GFX / name)
            source = textures.fit(source, w, h, 512, 512)
            for stored, channel in ((3, 0), (1, 1)):
                errors = [abs(a - b) for a, b in zip(decoded[stored::4], source[channel::4])]
                self.assertLess(sum(errors) / len(errors), 6.0, (name, channel))  # of 255
            self.assertEqual(set(decoded[0::4]) | set(decoded[2::4]), {0})

    def test_no_mip_level_is_tilted(self):
        """D-188: the mean of x and y stays at 127.5 (zero slope) on every level; Blitz's chain drifts down by 2 steps."""
        for base, name in (('gfx/bump.jpg', 'bump.jpg'), ('gfx/brickwallbump.jpg', 'brickwallbump.jpg')):
            _, body = textures.parse_entry(normal_maps.convert(GFX / name, base)['data'])
            offset, size = 0, 512
            while size >= 1:
                length = dxt.level_size(size, size, dxt.FORMAT_DXT5)
                decoded = dxt_decode.decode_level(body[offset:offset + length], size, size, 'dxt5')
                for channel in (3, 1):
                    mean = sum(decoded[channel::4]) / (size * size)
                    # under 8 x 8 a single block has too few values to hit 127.5 closer than one step
                    self.assertLess(abs(mean - 127.5), 0.5 if size >= 8 else 1.01, (name, size, channel, mean))
                offset, size = offset + length, size // 2
            self.assertEqual(offset, len(body))


HARNESS = r'''
#include "core/tangent_basis.h"
#include <cstdio>
#include <cstdlib>
int main() {
    int nv, nt;
    while (std::scanf("%d %d", &nv, &nt) == 2) {
        std::vector<float> p(3 * nv), uv(2 * nv);
        std::vector<std::uint16_t> ix(3 * nt);
        for (float &f : p) if (std::scanf("%f", &f) != 1) return 1;
        for (float &f : uv) if (std::scanf("%f", &f) != 1) return 1;
        for (auto &i : ix) if (std::scanf("%hu", &i) != 1) return 1;
        std::vector<std::uint8_t> out(core::kTangentBytes * nv);
        core::TangentBasis(p.data(), uv.data(), nv, ix.data(), nt, out.data());
        for (std::uint8_t b : out) std::printf("%d ", b);
        std::printf("\n");
    }
}
'''


@unittest.skipUnless(CXX, 'no C++ compiler on this host')
class TestTangentBasis(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        tmp = Path(cls.temp.name)
        (tmp / 't.cpp').write_text(HARNESS)
        subprocess.run([CXX, '-std=c++17', '-Wall', '-Werror', '-I', str(SRC), '-o', str(tmp / 't'), str(tmp / 't.cpp')],
                       check=True)
        cls.exe = tmp / 't'

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def basis(self, positions, uv, triangles):
        """[((tx, ty, tz), (bx, by, bz))] per vertex, decoded the way the shader does."""
        text = f'{len(positions)} {len(triangles)}\n' + ' '.join(
            str(v) for row in (positions, uv, triangles) for item in row for v in item)
        out = subprocess.run([str(self.exe)], input=text, capture_output=True, text=True, check=True).stdout.split()
        values = [(int(b) - 128) / 127 for b in out]  # the shader reads b / 255 and computes v * 255 - 128
        return [(tuple(values[i:i + 3]), tuple(values[i + 4:i + 7])) for i in range(0, len(values), 8)]

    QUAD = [(0, 1, 0), (1, 1, 0), (1, 0, 0), (0, 0, 0)]  # a wall in the xy plane, facing -z as Blitz draws it
    UV = [(0, 0), (1, 0), (1, 1), (0, 1)]                # v grows downwards
    TRIS = [(0, 1, 2), (0, 2, 3)]

    def assertVector(self, got, want):
        for a, b in zip(got, want):
            self.assertAlmostEqual(a, b, delta=0.01, msg=f'{got} != {want}')

    def test_u_and_v_directions(self):
        for tangent, bitangent in self.basis(self.QUAD, self.UV, self.TRIS):
            self.assertVector(tangent, (1, 0, 0))
            self.assertVector(bitangent, (0, -1, 0))

    def test_mirrored_uvs_keep_their_direction(self):
        for tangent, bitangent in self.basis(self.QUAD, [(1 - u, v) for u, v in self.UV], self.TRIS):
            self.assertVector(tangent, (-1, 0, 0))
            self.assertVector(bitangent, (0, -1, 0))

    def test_degenerate_uvs_give_a_usable_pair(self):
        for tangent, bitangent in self.basis(self.QUAD, [(0.5, 0.5)] * 4, self.TRIS):
            self.assertAlmostEqual(math.hypot(*tangent), 1, delta=0.02)
            self.assertAlmostEqual(math.hypot(*bitangent), 1, delta=0.02)
            self.assertAlmostEqual(sum(a * b for a, b in zip(tangent, bitangent)), 0, delta=0.02)
            self.assertAlmostEqual(tangent[2], 0, delta=0.01)  # both in the face


LIGHT_HARNESS = r'''
#include "core/bump_light.h"
#include <cstdio>
int main() {
    core::Mat4 world;
    float shearX, shearZ;
    std::printf("%.9g %.9g\n", static_cast<double>(core::kBumpLightRise), static_cast<double>(core::kBumpLightW));
    while (std::scanf("%f %f", &shearX, &shearZ) == 2) {
        for (float &f : world.m) if (std::scanf("%f", &f) != 1) return 1;
        for (float f : core::BumpLightModel(world, shearX, shearZ).m) std::printf("%.9g ", static_cast<double>(f));
        std::printf("\n");
    }
}
'''


def dot3(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(a):
    length = math.sqrt(dot3(a, a))
    return [x / length for x in a]


def cross3(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def moved(matrix, v, w):
    """mul(float4(v, w), model) of the shader on a column-major array."""
    return [sum(matrix[c * 4 + r] * (v[c] if c < 3 else w) for c in range(4)) for r in range(3)]


def as_float(value, code):
    return struct.unpack(code, struct.pack(code, value))[0]


def floor_model(n):
    """CreateFloor: even floors at (0, -2n, 0), odd ones turned by 180 degrees at (8, -2n, -7); column-major."""
    s = 1.0 if n % 2 == 0 else -1.0
    shift = (0.0, 0.0) if n % 2 == 0 else (8.0, -7.0)
    return [s, 0, 0, 0, 0, 1, 0, 0, 0, 0, s, 0, shift[0], -2.0 * n, shift[1], 1]


WALL_SHEARS = ((0.7, 0.7), (0.0, 0.0))  # the two rows of the table
# (tangent, bitangent) in mesh space. Level walls of the game in x = const and z = const, mirrored ones, skewed ones
# (texture coordinates turned or sheared inside the wall's plane, as on the broken walls) ...
WALLS = {
    'z': ((1, 0, 0), (0, 1, 0)), 'z mirrored': ((-1, 0, 0), (0, -1, 0)), 'x': ((0, 0, -1), (0, 1, 0)),
    'x mirrored': ((0, 0, 1), (0, 1, 0)), 'z turned': ((0.8, 0.6, 0), (-0.6, 0.8, 0)), 'z skewed': ((0.98, -0.18, 0), (-0.9, 0.43, 0)),
    'x skewed': ((0, 0.5, -0.866), (0, 0.9, 0.436)), 'z upright u': ((0, 1, 0), (1, 0, 0)),
}
# ... and faces that are not level: brick floors, ceilings and a slope.
LEVEL_FACES = {'floor': ((1, 0, 0), (0, 0, 1)), 'floor turned': ((0, 0, -1), (1, 0, 0)), 'slope': ((1, 0, 0), (0, 0.4, 0.9165))}


@unittest.skipUnless(CXX, 'no C++ compiler on this host')
class TestTheLight(unittest.TestCase):
    """world_ffp_bump.vert's arithmetic with the matrix and the light the game hands it."""

    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        tmp = Path(temp.name)
        (tmp / 'l.cpp').write_text(LIGHT_HARNESS)
        subprocess.run([CXX, '-std=c++17', '-Wall', '-Werror', '-I', str(SRC), '-o', str(tmp / 'l'), str(tmp / 'l.cpp')], check=True)
        queries = [(shear, n) for shear in WALL_SHEARS for n in (2, 3, 199)]
        text = '\n'.join(f'{x} {z} ' + ' '.join(map(str, floor_model(n))) for (x, z), n in queries)
        out = subprocess.run([str(tmp / 'l')], input=text, capture_output=True, text=True, check=True).stdout.split()
        cls.rise, cls.w = float(out[0]), float(out[1])
        cls.models = {query: [float(v) for v in out[2 + 16 * i:18 + 16 * i]] for i, query in enumerate(queries)}

    def cameras(self, n, point, normal):
        """Camera positions in front of and behind a face, from touching it to across the room."""
        for distance in (0.2, 0.5, 1.0, 3.0, 10.0):
            for side in (1, -1):
                for slide in (-6.0, -1.5, 0.0, 2.0, 9.0):
                    at = [p + side * distance * m for p, m in zip(point, normal)]
                    yield [at[0] + slide * abs(normal[2]), at[1] + 0.05 * slide, at[2] + slide * abs(normal[0])]

    def light(self, model, camera, tangent, bitangent, position, code=None, w=None):
        """vlight normalised, as the fragment shader has it; `code`: the interpolants rounded to 'f' or 'e' (half)."""
        world = moved(model, position, 1)
        u, v = unit(moved(model, tangent, 0)), unit(moved(model, bitangent, 0))
        normal = unit(cross3(u, v))
        light = [camera[0], camera[1] + self.rise, camera[2]]
        towards = [light[0] - world[0], light[1] - (self.w if w is None else w) - world[1], light[2] - world[2]]
        if dot3(normal, towards) < 0:
            normal = [-x for x in normal]
        to_light = [a - b for a, b in zip(light, world)]
        vlight = [dot3(to_light, u), dot3(to_light, v), dot3(to_light, normal)]
        if code:
            vlight = [as_float(x, code) for x in vlight]
        return unit(vlight)

    def each_case(self, faces):
        for (shear, n), model in self.models.items():
            for name, (tangent, bitangent) in faces.items():
                position = [3.5, -1.0, -0.5]
                point = moved(floor_model(n), position, 1)
                normal = unit(cross3(moved(floor_model(n), tangent, 0), moved(floor_model(n), bitangent, 0)))
                yield (shear, n, name), model, tangent, bitangent, position, list(self.cameras(n, point, normal))

    def test_a_wall_is_never_darkened_and_its_light_does_not_move(self):
        for case, model, tangent, bitangent, position, cameras in self.each_case(WALLS):
            seen = [self.light(model, camera, tangent, bitangent, position) for camera in cameras]
            for direction in seen:
                # the only part that can darken: at 5e-3 it takes 0.5 * 0.11 (mean squared slope) * 5e-3 = 0.03 % off the wall
                self.assertLess(abs(direction[2]), 5e-3, case)
                self.assertAlmostEqual(direction[0], seen[0][0], delta=2e-3, msg=case)
                self.assertAlmostEqual(direction[1], seen[0][1], delta=2e-3, msg=case)

    def test_the_light_comes_from_above_and_on_the_first_wall_from_one_side(self):
        for (x, z), expected in (((0.7, 0.7), 0.7 / math.sqrt(1 + 0.7 ** 2)), ((0.0, 0.0), 0.0)):
            for n in (2, 3):
                for name in ('z', 'z mirrored', 'x', 'x mirrored'):
                    tangent, bitangent = WALLS[name]
                    u, v = moved(floor_model(n), tangent, 0), moved(floor_model(n), bitangent, 0)
                    lx, ly, _ = self.light(self.models[(x, z), n], [4.0, -2.0 * n - 0.7, -0.5], tangent, bitangent, [3.5, -1.0, 0.0])
                    world = [lx * a + ly * b for a, b in zip(u, v)]  # the direction in the room: the same whatever the UVs do
                    along = world[0] if abs(u[0]) > 0.5 else world[2]  # the level direction along this wall
                    length = math.hypot(expected, 1)
                    self.assertAlmostEqual(along, expected / length, delta=2e-3, msg=(x, n, name))
                    self.assertAlmostEqual(world[1], 1 / length, delta=2e-3, msg=(x, n, name))

    def test_a_face_that_is_not_level_does_not_change_with_the_camera(self):
        for case, model, tangent, bitangent, position, cameras in self.each_case(LEVEL_FACES):
            seen = [self.light(model, camera, tangent, bitangent, position) for camera in cameras]
            for direction in seen:
                self.assertLess(direction[2], 5e-3, case)  # turned away: the darkening term is off from everywhere
                self.assertAlmostEqual(direction[2], seen[0][2], delta=5e-3, msg=case)

    def test_why_w_is_not_the_rise(self):
        """With lightPos.w = the rise the normal of a brick floor turns with the camera position."""
        model = self.models[(0.7, 0.7), 2]
        tangent, bitangent = LEVEL_FACES['floor']
        seen = {round(self.light(model, [x, -4.7, -0.5], tangent, bitangent, [3.5, -2.0, -0.5], w=self.rise)[2], 1) for x in (-3.0, 6.0)}
        self.assertEqual(len(seen), 2, seen)

    def test_the_direction_survives_32_and_16_bit_interpolants(self):
        """The baker compiles with fast precision off (32-bit floats). Should the interpolants be halves all the same, the
        values (up to about 1e4, below the half's 65504) keep the direction to a tenth of a degree."""
        worst = {'f': 0.0, 'e': 0.0}
        for case, model, tangent, bitangent, position, cameras in self.each_case({**WALLS, **LEVEL_FACES}):
            for camera in cameras:
                exact = self.light(model, camera, tangent, bitangent, position)
                for code in worst:
                    rounded = self.light(model, camera, tangent, bitangent, position, code=code)
                    angle = math.degrees(math.acos(max(-1.0, min(1.0, dot3(exact, rounded)))))
                    worst[code] = max(worst[code], angle)
        self.assertLess(worst['f'], 0.001, worst)
        self.assertLess(worst['e'], 0.1, worst)


class TestWiring(unittest.TestCase):
    """The draw path is vitaGL code: checked as text."""

    def test_the_renderer_uses_the_program_for_a_texture_with_a_map(self):
        renderer = (SRC / 'engine/render/scene_renderer.cpp').read_text()
        self.assertIn('tex0->gpu->normalMap != nullptr', renderer)
        self.assertIn('!skinned && !lightmap && !fullbright', renderer)
        self.assertIn('BindBumpSurface(*surface)', renderer)
        game_set = (SRC / 'app/game_set.cpp').read_text()
        self.assertIn('for (const game::BumpMap &bump : game::kBumpMaps)', game_set)
        for _, normal, _, _ in bump_table():
            self.assertIn(f'"{normal}"', game_set)  # left out of the LOD bias

    def test_the_table_holds_the_owners_medium(self):
        """D-188: strength, tone and shear as chosen on 2026-12-22."""
        self.assertEqual({row[0]: row[4:] for row in bump_rows()},
                         {'gfx/brickwall.jpg.t9': (0.95, 0.987, 0.7, 0.7), 'gfx/brickwall_a2.jpg.t9': (1.2, 1.0, 0.0, 0.0)})

    def test_the_light_and_the_tone_reach_the_program(self):
        renderer = (SRC / 'engine/render/scene_renderer.cpp').read_text()
        self.assertIn('core::BumpLightModel(ToMat4(model), wall.bumpShearX, wall.bumpShearZ)', renderer)
        self.assertIn('glUniformMatrix4fv(prog.uniform[kNModel], 1, GL_FALSE, lit.m)', renderer)
        self.assertRegex(renderer, r'camera\.tform\.v\.y \+ core::kBumpLightRise, camera\.tform\.v\.z,\s+core::kBumpLightW')
        self.assertIn('brush.color[0] * wall.bumpTone', renderer)
        game_set = (SRC / 'app/game_set.cpp').read_text()
        self.assertRegex(game_set, r'bump\.strength,\s+bump\.tone,\s+bump\.shearX,\s+bump\.shearZ')
        vert = (SRC / 'engine/render/shaders/world_ffp_bump.vert').read_text()  # the arithmetic TestTheLight redoes
        self.assertIn('float3 toCamera = lightPos.xyz - float3(0.0f, lightPos.w, 0.0f) - world;', vert)
        self.assertIn('vlight = float3(dot(toLight, axisU), dot(toLight, axisV), dot(toLight, faceNormal));', vert)

    def test_no_switch_and_no_second_path(self):
        for path in list(SRC.rglob('*.cpp')) + list(SRC.rglob('*.h')):
            self.assertNotRegex(path.read_text(), r'(?i)\b(bumpEnabled|enableBump|bumpmappingEnabled)\b', str(path))

    def test_the_fragment_keeps_a_flat_texel_unchanged(self):
        frag = (SRC / 'engine/render/shaders/world_ffp_bump.frag').read_text()
        self.assertIn('dot(slope, toLight.xy) - 0.5f * dot(slope, slope) * max(toLight.z, 0.0f)', frag)
        self.assertIn('shaded.rgb * (1.0f + bumpStrength * relief)', frag)


if __name__ == '__main__':
    unittest.main()
