"""Tests for the texture converter (M2 step 2): DXT encoder, resizing, mips, flags, entries."""
import math
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, dxt, normal_maps, pack, plan, port_images, resize, textures, uses  # noqa: E402
import dxt_decode  # noqa: E402
import psnr_report  # noqa: E402
from test_assets import make_game  # noqa: E402


def rgba(pixels):
    """List of (r, g, b[, a]) tuples -> RGBA bytes (alpha 255 when missing)."""
    return b''.join(bytes(p if len(p) == 4 else tuple(p) + (255,)) for p in pixels)


def enc1(pixels, fmt=dxt.FORMAT_DXT1):
    """Encode one 4x4 block."""
    return dxt.encode_level(rgba(pixels), 4, 4, fmt)


def png_file(directory, name, mode, size, pixel):
    path = Path(directory) / name
    Image.new(mode, size, pixel).save(path)
    return path


def gradient_png(path, w, h, mode='RGB'):
    img = Image.new(mode, (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            v = (x * 255 // max(1, w - 1), y * 255 // max(1, h - 1), (x + y) * 255 // max(1, w + h - 2))
            px[x, y] = v + (200,) if mode == 'RGBA' else v
    img.save(path)
    return path


class TestTestDecoder(unittest.TestCase):
    """The reference decoder is checked against hand-made blocks, so PSNR figures mean
    something independent of the encoder."""

    def test_four_colour_block(self):
        block = bytes.fromhex('00f81f0050505050')   # c0 red, c1 blue, left half 0, right half 1
        px = dxt_decode.decode_level(block, 4, 4, 'dxt1')
        self.assertEqual(px[0:4], bytes([255, 0, 0, 255]))
        self.assertEqual(px[8:12], bytes([0, 0, 255, 255]))

    def test_interpolated_colours(self):
        # c0 = white, c1 = black; indices 2 and 3 are 2/3 and 1/3 white (integer division)
        block = struct.pack('<HHI', 0xFFFF, 0x0000, 0b11100100)   # pixels 0..3 = 0, 1, 2, 3
        px = dxt_decode.decode_level(block, 4, 4, 'dxt1')
        self.assertEqual([px[i] for i in (0, 4, 8, 12)], [255, 0, 170, 85])

    def test_three_colour_mode_and_transparency(self):
        block = struct.pack('<HHI', 0x0000, 0xFFFF, 0b11100100)   # c0 <= c1: 0, 1, mid, clear
        px = dxt_decode.decode_level(block, 4, 4, 'dxt1a')
        self.assertEqual([px[i] for i in (0, 4, 8, 12)], [0, 255, 127, 0])
        self.assertEqual([px[i] for i in (3, 7, 11, 15)], [255, 255, 255, 0])
        opaque = dxt_decode.decode_level(block, 4, 4, 'dxt1')   # RGB_S3TC_DXT1: index 3 is black
        self.assertEqual(opaque[15], 255)

    def test_alpha_modes(self):
        def block(a0, a1, idx):
            bits = sum(k << (3 * i) for i, k in enumerate(idx))
            return bytes([a0, a1]) + bits.to_bytes(6, 'little')
        idx = list(range(8)) * 2
        # a0 > a1: eight levels, index k >= 2 is ((8-k)*a0 + (k-1)*a1) / 7
        self.assertEqual(dxt_decode.decode_alpha_block(block(200, 100, idx))[:8],
                         [200, 100, 185, 171, 157, 142, 128, 114])
        # a0 <= a1: six levels, index 6 = 0 and 7 = 255
        self.assertEqual(dxt_decode.decode_alpha_block(block(50, 150, idx))[:8],
                         [50, 150, 70, 90, 110, 130, 0, 255])

    def test_psnr(self):
        self.assertEqual(dxt_decode.psnr(b'abc', b'abc'), float('inf'))
        self.assertAlmostEqual(dxt_decode.psnr(bytes([10] * 4), bytes([11] * 4)),
                               10 * math.log10(255 * 255), places=6)


class TestDxtBlocks(unittest.TestCase):
    def test_solid_blocks_give_exact_bytes(self):
        # c0 == c1 and all indices 0 when the colour is representable in RGB565
        for colour, c in (((255, 0, 0), 0xF800), ((0, 255, 0), 0x07E0), ((0, 0, 255), 0x001F),
                          ((255, 255, 255), 0xFFFF), ((0, 0, 0), 0x0000)):
            self.assertEqual(enc1([colour] * 16), struct.pack('<HHI', c, c, 0), colour)

    def test_solid_blocks_decode_within_one_step(self):
        worst = 0
        for v in range(256):
            for colour in ((v, v, v), (v, 255 - v, (v * 7) % 256), ((v * 13) % 256, v, 0)):
                got = dxt_decode.decode_level(enc1([colour] * 16), 4, 4, 'dxt1')
                worst = max(worst, max(abs(got[i] - colour[i]) for i in range(3)))
        self.assertLessEqual(worst, 1)

    def test_two_colour_blocks_give_exact_bytes(self):
        red, blue, white, black = (255, 0, 0), (0, 0, 255), (255, 255, 255), (0, 0, 0)
        # left half red, right half blue: c0 = red (0xF800) > c1 = blue (0x001F);
        # red = index 0, blue = index 1; per row pixels 0..3 = 0, 0, 1, 1 -> 0b01010000
        self.assertEqual(enc1([red, red, blue, blue] * 4),
                         bytes.fromhex('00f8' '1f00' '50505050'))
        # top two rows red, bottom two blue
        self.assertEqual(enc1([red] * 8 + [blue] * 8), bytes.fromhex('00f8' '1f00' '00005555'))
        # checkerboard of white (index 0) and black (index 1): row = 0b01000100
        self.assertEqual(enc1([white, black] * 8), bytes.fromhex('ffff' '0000' '44444444'))
        # the two-colour blocks decode back losslessly
        for pixels in ([red, red, blue, blue] * 4, [white, black] * 8):
            self.assertEqual(dxt_decode.decode_level(enc1(pixels), 4, 4, 'dxt1'), rgba(pixels))

    def test_four_level_ramp_is_exact(self):
        # the four palette colours of c0 = red, c1 = blue: (2*c0+c1)/3 and (c0+2*c1)/3
        ramp = [(255, 0, 0), (170, 0, 85), (85, 0, 170), (0, 0, 255)] * 4
        self.assertEqual(dxt_decode.decode_level(enc1(ramp), 4, 4, 'dxt1'), rgba(ramp))
        # per row: red = 0, 2/3 red = 2, 1/3 red = 3, blue = 1 -> 0b01_11_10_00 = 0x78
        self.assertEqual(enc1(ramp), bytes.fromhex('00f8' '1f00' '78787878'))

    def test_ramp_with_many_steps_is_reasonable(self):
        pixels = [(i * 16, 255 - i * 8, 40 + i * 4) for i in range(16)]
        got = dxt_decode.decode_level(enc1(pixels), 4, 4, 'dxt1')
        self.assertGreater(dxt_decode.psnr(rgba(pixels), got), 25)

    def test_never_writes_three_colour_block_for_opaque_data(self):
        # c0 <= c1 with an index-3 pixel would read as black/transparent in RGB_S3TC_DXT1
        import random
        rng = random.Random(7)
        for _ in range(300):
            pixels = [tuple(rng.randrange(256) for _ in range(3)) for _ in range(16)]
            c0, c1, bits = struct.unpack('<HHI', enc1(pixels))
            if c0 <= c1:
                self.assertEqual(c0, c1)
                self.assertEqual(bits, 0)

    def test_one_bit_alpha_keeps_masked_pixels_transparent(self):
        colour = (200, 100, 50)
        pixels = [colour + (255,)] * 8 + [(0, 0, 0, 0)] * 8      # lower two rows masked out
        block = enc1(pixels, dxt.FORMAT_DXT1A)
        # nearest RGB565 of (200,100,50) is 0xC326 = (24, 25, 6); opaque 0, transparent 3
        self.assertEqual(block, bytes.fromhex('26c3' '26c3' '0000ffff'))
        out = dxt_decode.decode_level(block, 4, 4, 'dxt1a')
        self.assertEqual(out[3::4], bytes([255] * 8 + [0] * 8))
        # a mixed pattern, two colours and holes: transparent pixels stay clear, others opaque
        mixed = [(200, 40, 40, 255), (0, 0, 0, 0), (40, 40, 200, 255), (0, 0, 0, 0)] * 4
        out = dxt_decode.decode_level(enc1(mixed, dxt.FORMAT_DXT1A), 4, 4, 'dxt1a')
        self.assertEqual(out[3::4], bytes([255, 0, 255, 0] * 4))
        self.assertGreater(dxt_decode.psnr_rgba(rgba(mixed), out, 'dxt1a')[0], 40)

    def test_one_bit_alpha_special_blocks(self):
        self.assertEqual(enc1([(9, 9, 9, 0)] * 16, dxt.FORMAT_DXT1A),
                         bytes.fromhex('0000' '0000' 'ffffffff'))
        opaque = [(10, 20, 30, 255), (200, 100, 0, 255)] * 8
        self.assertEqual(enc1(opaque, dxt.FORMAT_DXT1A), enc1(opaque, dxt.FORMAT_DXT1))

    def test_dxt5_alpha_extremes_and_gradient(self):
        zero_or_full = [(5, 5, 5, 0), (5, 5, 5, 255)] * 8
        out = dxt_decode.decode_level(enc1(zero_or_full, dxt.FORMAT_DXT5), 4, 4, 'dxt5')
        self.assertEqual(out[3::4], rgba(zero_or_full)[3::4])        # exact 0 and 255
        # eight alpha values that are exactly the 8-level palette of a0 = 245, a1 = 0
        ramp = [(9, 9, 9, a) for a in (245, 0, 210, 175, 140, 105, 70, 35) * 2]
        out = dxt_decode.decode_level(enc1(ramp, dxt.FORMAT_DXT5), 4, 4, 'dxt5')
        self.assertEqual(out[3::4], rgba(ramp)[3::4])
        flat = [(8, 16, 24, 77)] * 16      # exactly representable in RGB565
        self.assertEqual(dxt_decode.decode_level(enc1(flat, dxt.FORMAT_DXT5), 4, 4, 'dxt5'),
                         rgba(flat))

    def test_dxt5_colours_under_transparent_pixels_are_ignored(self):
        pixels = [(255, 0, 0, 255), (0, 0, 255, 255), (3, 200, 90, 0), (99, 1, 1, 0)] * 4
        out = dxt_decode.decode_level(enc1(pixels, dxt.FORMAT_DXT5), 4, 4, 'dxt5')
        self.assertEqual(out[3::4], rgba(pixels)[3::4])
        for i in range(0, 64, 16):          # the visible red and blue pixels come back exactly
            self.assertEqual(out[i:i + 8], rgba(pixels)[i:i + 8])

    def test_sizes_not_multiple_of_four_are_padded(self):
        for w, h in ((1, 1), (2, 2), (3, 5), (1, 4), (6, 2)):
            src = rgba([(10 + x * 20, 90, 200 - y * 30) for y in range(h) for x in range(w)])
            data = dxt.encode_level(src, w, h, dxt.FORMAT_DXT1)
            self.assertEqual(len(data), dxt.level_size(w, h, dxt.FORMAT_DXT1))
            self.assertEqual(len(data), ((w + 3) // 4) * ((h + 3) // 4) * 8)
            got = dxt_decode.decode_level(data, w, h, 'dxt1')
            self.assertGreater(dxt_decode.psnr(src, got), 30, (w, h))
        with self.assertRaises(ValueError):
            dxt.encode_level(rgba([(0, 0, 0)] * 16), 4, 4, 99)

    def test_encoder_is_deterministic_and_order_independent(self):
        import random
        rng = random.Random(3)
        src = bytes(rng.randrange(256) for _ in range(16 * 16 * 4))
        first = dxt.encode_level(src, 16, 16, dxt.FORMAT_DXT5)
        self.assertEqual(first, dxt.encode_level(src, 16, 16, dxt.FORMAT_DXT5))
        # the block cache must not change results: encode each block alone
        blocks = []
        for by in range(4):
            for bx in range(4):
                blk = b''.join(src[((by * 4 + j) * 16 + bx * 4) * 4:((by * 4 + j) * 16 + bx * 4 + 4) * 4]
                               for j in range(4))
                blocks.append(dxt.encode_level(blk, 4, 4, dxt.FORMAT_DXT5))
        self.assertEqual(b''.join(blocks), first)


class TestResize(unittest.TestCase):
    def test_next_pot_and_sizes(self):
        self.assertEqual([resize.next_pot(n) for n in (1, 2, 3, 74, 567, 1024, 1025)],
                         [1, 2, 4, 128, 1024, 1024, 2048])
        self.assertEqual(textures.texture_size(567, 567), (512, 512))        # D-118
        self.assertEqual(textures.texture_size(74, 202), (128, 256))         # Blitz: next POT
        self.assertEqual(textures.texture_size(434, 529), (512, 512))        # D-124 glimpse4
        self.assertEqual(textures.texture_size(1024, 1024), (1024, 1024))
        self.assertEqual(textures.texture_size(2500, 640), (1024, 1024))     # cap at 1024

    def test_nearest_stretch_matches_blitz_copy(self):
        # ddutil.cpp:228-250: dest(x, y) = src(x * sw / dw, y * sh / dh), integer division
        w, h, dw, dh = 3, 2, 8, 5
        src = rgba([(x * 10 + y * 100, 0, 0) for y in range(h) for x in range(w)])
        out = resize.stretch_nearest(src, w, h, dw, dh)
        for y in range(dh):
            for x in range(dw):
                want = src[((y * h // dh) * w + x * w // dw) * 4:][:4]
                self.assertEqual(out[(y * dw + x) * 4:][:4], want)
        self.assertEqual(resize.stretch_nearest(src, w, h, w, h), src)

    def test_area_shrink_hand_computed(self):
        # 3 -> 2 wide: dest 0 = (s0 + s1/2) / 1.5, dest 1 = (s1/2 + s2) / 1.5
        row = rgba([(0, 0, 0), (30, 60, 90), (60, 0, 255)])
        out = resize.resample_area(row, 3, 1, 2, 1)
        self.assertEqual(out[0:3], bytes([10, 20, 30]))
        self.assertEqual(out[4:7], bytes([50, 20, 200]))
        # 2:1 takes the fast path: mean of four, rounded half up
        px = rgba([(0, 0, 0), (0, 0, 0), (0, 0, 0), (2, 5, 255)])
        self.assertEqual(resize.resample_area(px, 2, 2, 1, 1)[:3], bytes([1, 1, 64]))
        # the general path agrees with the fast path on 2:1
        big = rgba([((x * 37 + y * 11) % 256, (x * 5) % 256, (y * 91) % 256)
                    for y in range(8) for x in range(8)])
        fast = resize.resample_area(big, 8, 8, 4, 4)
        planes = [resize._resample_cols(resize._resample_rows(big[c::4], 8, 8, 4), 4, 8, 4)
                  for c in range(4)]
        general = bytearray(len(fast))
        for c, rows in enumerate(planes):
            general[c::4] = bytes([(v + 32) // 64 for r in rows for v in r])
        self.assertEqual(fast, bytes(general))

    def test_area_shrink_keeps_flat_images_flat_and_mean(self):
        flat = rgba([(200, 100, 17, 255)] * (23 * 19))
        out = resize.resample_area(flat, 23, 19, 16, 8)
        self.assertEqual(out, rgba([(200, 100, 17, 255)] * (16 * 8)))
        src = rgba([((x * 11 + y * 3) % 256, (x * y) % 256, (x + y) % 256)
                    for y in range(40) for x in range(50)])
        out = resize.resample_area(src, 50, 40, 32, 32)
        for c in range(3):
            self.assertAlmostEqual(sum(src[c::4]) / (50 * 40), sum(out[c::4]) / (32 * 32), delta=1.5)
        with self.assertRaises(ValueError):
            resize.resample_area(src, 50, 40, 60, 40)

    def test_mip_chain_sizes_and_counts(self):
        def chain(w, h):
            return [(lw, lh) for _, lw, lh in resize.mip_chain(bytes(w * h * 4), w, h)]
        self.assertEqual(len(chain(1024, 1024)), 11)
        self.assertEqual(chain(1024, 1024)[:3] + chain(1024, 1024)[-2:],
                         [(1024, 1024), (512, 512), (256, 256), (2, 2), (1, 1)])
        self.assertEqual(len(chain(512, 1024)), 11)
        self.assertEqual(chain(512, 1024)[-3:], [(2, 4), (1, 2), (1, 1)])
        self.assertEqual(len(chain(512, 512)), 10)
        self.assertEqual(len(chain(128, 256)), 9)
        self.assertEqual(chain(4, 1), [(4, 1), (2, 1), (1, 1)])
        self.assertEqual(chain(1, 1), [(1, 1)])

    def test_glimpse4_mixed_resize_order(self):
        # D-124: width stretched (nearest) first, then the height area average, one axis.
        w, h = 434, 529
        src = bytes((x * 7 + y * 13 + c * 29) & 255 for y in range(h) for x in range(w)
                    for c in range(4))
        out = textures.fit(src, w, h, 512, 512)
        wide = resize.stretch_nearest(src, w, h, 512, h)
        self.assertEqual(out, resize.resample_area(wide, 512, h, 512, 512))
        self.assertEqual(len(out), 512 * 512 * 4)
        # a constant column pattern survives the height average unchanged
        flat = bytes([10, 20, 30, 40]) * (w * h)
        self.assertEqual(textures.fit(flat, w, h, 512, 512), bytes([10, 20, 30, 40]) * (512 * 512))
        with self.assertRaises(textures.ConversionError):      # width shrinking, height growing
            textures.fit(bytes(8 * 4 * 4), 8, 4, 4, 8)

    def test_glimpse4_entry_size_and_mips(self):
        # grey alpha is computed on the source pixels, before any resize (D-124)
        w, h = 434, 529
        img = Image.new('RGB', (w, h))
        px = img.load()
        for y in range(h):
            for x in range(w):
                px[x, y] = ((x * 3) & 255, (y * 5) & 255, (x + y) & 255)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'glimpse4.png'
            img.save(path)
            res = textures.convert_texture(path, 11)
        self.assertEqual((res['width'], res['height'], res['mips']), (512, 512, 10))
        self.assertEqual((res['source_width'], res['source_height']), (434, 529))
        self.assertEqual(res['format'], dxt.FORMAT_DXT5)
        head, body = textures.parse_entry(res['data'])
        self.assertEqual(head['mips'], 10)
        self.assertEqual(len(body), sum(
            dxt.level_size(max(1, 512 >> i), max(1, 512 >> i), dxt.FORMAT_DXT5) for i in range(10)))

    def test_mip_is_floor_of_the_mean_like_blitz(self):
        # ddutil.cpp:155-235: floor((p1+p2+p3+p4)/4) per channel, alpha included
        px = rgba([(1, 255, 0, 255), (0, 255, 1, 255), (0, 254, 1, 255), (0, 255, 1, 254)])
        out, w, h = resize.mip_down(px, 2, 2)
        self.assertEqual((w, h), (1, 1))
        self.assertEqual(out, bytes([0, 254, 0, 254]))     # 1/4 -> 0, 1019/4 -> 254, 3/4 -> 0
        # 1-wide and 1-high levels average pairs, floor too
        col = rgba([(1, 0, 0), (2, 0, 0), (5, 0, 0), (6, 0, 0)])
        out, w, h = resize.mip_down(col, 1, 4)
        self.assertEqual((w, h, out[0], out[4]), (1, 2, 1, 5))
        out, w, h = resize.mip_down(col, 4, 1)
        self.assertEqual((w, h, out[0], out[4]), (2, 1, 1, 5))

    def test_mip_chain_ends_in_the_mean_colour(self):
        src = rgba([((x * 40) % 256, (y * 60) % 256, 128) for y in range(8) for x in range(8)])
        last, w, h = resize.mip_chain(src, 8, 8)[-1]
        self.assertEqual((w, h, len(last)), (1, 1, 4))
        for c in range(3):
            self.assertLessEqual(abs(last[c] - sum(src[c::4]) / 64), 3)    # floor drift


class TestFlagsAndAlpha(unittest.TestCase):
    def test_effective_flags_match_blitz(self):
        # texture.cpp:79-83 + bbblitz3d.cpp:1938: every texture gets RGB|MIPMAP; mask adds RGB|ALPHA
        self.assertEqual([uses.effective_flags(f) for f in (0, 1, 2, 3, 4)], [9, 9, 11, 11, 15])
        self.assertEqual(uses.effective_flags(0x10031), 57)      # lightmap brush: 1|16|32 (+8)
        self.assertEqual(uses.effective_flags(8 | 16), 25)
        for bad in (64, 128, 256, 512):
            with self.assertRaises(ValueError):
                uses.effective_flags(bad)

    def test_entry_names(self):
        self.assertEqual(uses.entry_path('GFX/npc/173.jpg', 'texture', 9), 'gfx/npc/173.jpg.t9')
        self.assertEqual(uses.entry_path('GFX/endingScene_LightMap0.jpg', 'texture', 57),
                         'gfx/endingscene_lightmap0.jpg.t57')
        self.assertEqual(uses.entry_path('GFX/intro1.jpg', 'image', 0), 'gfx/intro1.jpg.img')
        self.assertEqual(uses.entry_path('SFX/Music/Deep Hell.jpg', 'image', 0),
                         'sfx/music/deep_hell.jpg.img')

    def test_apply_alpha_rules(self):
        src = rgba([(0, 0, 0, 0), (30, 60, 90, 128), (255, 255, 255, 255), (0, 0, 1, 10)])
        # no ALPHA flag: forced opaque, file alpha ignored (radio.png loaded through a model)
        self.assertEqual(textures.apply_alpha(src, 9, True)[3::4], bytes([255] * 4))
        # MASK: black is transparent, everything else opaque, file alpha ignored
        self.assertEqual(textures.apply_alpha(src, 15, True)[3::4], bytes([0, 255, 255, 255]))
        # ALPHA, file has alpha: keep it
        self.assertEqual(textures.apply_alpha(src, 11, True)[3::4], bytes([0, 128, 255, 10]))
        # ALPHA, file has no alpha (glimpse4.png): (R+G+B)/3, colours untouched
        out = textures.apply_alpha(src, 11, False)
        self.assertEqual(out[3::4], bytes([0, 60, 255, 0]))
        self.assertEqual(out[0:3], bytes([0, 0, 0]))

    def test_call_site_parsing(self):
        cases = {
            'a = LoadTexture("GFX\\a.png")': ['"GFX\\a.png"'],
            'a(1)= LoadTexture("GFX\\a.png",1+2) ; c': ['"GFX\\a.png"', '1+2'],
            'EntityTexture x,LoadTexture("GFX\\a,b.png", 1)': ['"GFX\\a,b.png"', '1'],
        }
        for line, args in cases.items():
            self.assertEqual(uses._call_args(line.split(';')[0], 'LoadTexture'), args)
        self.assertEqual(uses._eval_flags('1+2', 'x'), 3)
        self.assertEqual(uses._eval_flags(' 4 ', 'x'), 4)
        with self.assertRaises(ValueError):
            uses._eval_flags('flags', 'x')

    def test_b3d_texture_flags(self):
        def texs(*entries):
            body = b''
            for name, flags in entries:
                body += name.encode() + b'\0' + struct.pack('<ii', flags, 2) + struct.pack(
                    '<5f', 0, 0, 1, 1, 0)
            return b'TEXS' + struct.pack('<I', len(body)) + body
        chunk = texs(('a.jpg', 1), ('C:\\x\\Lm.jpg', 0x10031))
        blob = b'BB3D' + struct.pack('<II', 4 + len(chunk), 1) + chunk
        with tempfile.TemporaryDirectory() as t:
            f = Path(t) / 'm.b3d'
            f.write_bytes(blob)
            self.assertEqual(uses.b3d_texture_flags(f), {'a.jpg': 1, 'lm.jpg': 0x31})
            f.write_bytes(b'XXXX' + blob[4:])
            with self.assertRaises(ValueError):
                uses.b3d_texture_flags(f)

    def test_collect_from_a_synthetic_game(self):
        import asset_inventory
        with tempfile.TemporaryDirectory() as t:
            game = Path(t) / 'game'
            (game / 'source').mkdir(parents=True)
            (game / 'GFX').mkdir()
            (game / 'source/game.bb').write_bytes(
                b'a = LoadTexture("GFX\\mask.png", 4)\r\n'
                b'b = LoadImage("GFX\\pic.jpg")\r\n'
                b'ScaleImage(b, GraphicsWidth() / 1920.0, GraphicsHeight() / 1080.0)\r\n'
                b'c = LoadTexture("GFX\\both.jpg")\r\n'
                b'd = LoadImage("GFX\\both.jpg")\r\n'
                b'e = LoadTexture("GFX\\a_alpha.png", 1+2)\r\n')
            for n in ('mask.png', 'pic.jpg', 'both.jpg', 'a_alpha.png'):
                (game / 'GFX' / n).write_bytes(b'x')
            found, screen = uses.collect(game, asset_inventory.analyse(game))
            self.assertEqual({k: sorted((u.kind, u.flags) for u in v) for k, v in found.items()}, {
                'GFX/mask.png': [('texture', 15)], 'GFX/pic.jpg': [('image', 0)],
                'GFX/both.jpg': [('image', 0), ('texture', 9)],
                'GFX/a_alpha.png': [('texture', 11)]})
            self.assertEqual(screen, {'GFX/pic.jpg': uses.SCREEN_SIZE})


class TestConversion(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)

    def check_levels(self, entry, w, h):
        head, body = textures.parse_entry(entry['data'])
        self.assertEqual(head['reserved'], (0, 0))
        sizes, pos = [], 0
        lw, lh = w, h
        for _ in range(head['mips']):
            n = dxt.level_size(lw, lh, head['format'])
            sizes.append((lw, lh, body[pos:pos + n]))
            pos += n
            lw, lh = max(1, lw // 2), max(1, lh // 2)
        self.assertEqual(pos, len(body))
        return head, sizes

    def test_opaque_texture_entry(self):
        src = gradient_png(self.dir / 'g.png', 64, 32)
        entry = textures.convert_texture(src, uses.effective_flags(1))
        head, levels = self.check_levels(entry, 64, 32)
        self.assertEqual((entry['width'], entry['height'], entry['mips']), (64, 32, 7))
        self.assertEqual((head['format'], head['mips'], head['flags'], head['source_width'],
                          head['source_height']), (dxt.FORMAT_DXT1, 7, 9, 64, 32))
        self.assertEqual([(w, h) for w, h, _ in levels],
                         [(64, 32), (32, 16), (16, 8), (8, 4), (4, 2), (2, 1), (1, 1)])
        # level 0 decodes to something close to the source
        want = Image.open(src).convert('RGBA').tobytes()
        got = dxt_decode.decode_level(levels[0][2], 64, 32, 'dxt1')
        self.assertGreater(dxt_decode.psnr(want, got), 33)

    def test_non_power_of_two_texture_is_stretched_up_blitz_style(self):
        src = gradient_png(self.dir / 'n.png', 10, 6)
        entry = textures.convert_texture(src, 9)
        self.assertEqual((entry['width'], entry['height'], entry['mips']), (16, 8, 5))
        self.assertEqual((entry['source_width'], entry['source_height']), (10, 6))
        rgba_px, w, h = textures.prepare_texture(textures.decode(src), 9)
        base = Image.open(src).convert('RGBA').tobytes()
        for x, y in ((0, 0), (5, 3), (15, 7), (9, 4)):
            self.assertEqual(rgba_px[(y * w + x) * 4:][:3],
                             base[((y * 6 // 8) * 10 + x * 10 // 16) * 4:][:3])

    def test_567_square_becomes_512(self):
        src = gradient_png(self.dir / 'npc.png', 567, 567)
        entry = textures.convert_texture(src, 9)
        self.assertEqual((entry['width'], entry['height'], entry['mips']), (512, 512, 10))
        self.assertEqual(textures.parse_entry(entry['data'])[0]['source_width'], 567)

    def test_masked_texture_makes_black_transparent(self):
        img = Image.new('RGB', (8, 8), (0, 0, 0))
        for x in range(8):
            for y in range(4):
                img.putpixel((x, y), (230, 40 + x, 20))
        img.save(self.dir / 'm.png')
        entry = textures.convert_texture(self.dir / 'm.png', uses.effective_flags(4))
        head, levels = self.check_levels(entry, 8, 8)
        self.assertEqual((head['format'], head['flags']), (dxt.FORMAT_DXT1A, 15))
        out = dxt_decode.decode_level(levels[0][2], 8, 8, 'dxt1a')
        self.assertEqual(out[3::4], bytes([255] * 32 + [0] * 32))       # black rows are clear
        # every mip keeps a clean 0/255 edge: top half opaque, bottom half clear
        out = dxt_decode.decode_level(levels[1][2], 4, 4, 'dxt1a')
        self.assertEqual(out[3::4], bytes([255] * 8 + [0] * 8))

    def test_alpha_texture_keeps_file_alpha(self):
        img = Image.new('RGBA', (8, 8), (10, 200, 30, 255))
        for x in range(8):
            img.putpixel((x, 0), (10, 200, 30, 0))
        img.save(self.dir / 'a.png')
        entry = textures.convert_texture(self.dir / 'a.png', 11)
        head, levels = self.check_levels(entry, 8, 8)
        self.assertEqual(head['format'], dxt.FORMAT_DXT5)
        out = dxt_decode.decode_level(levels[0][2], 8, 8, 'dxt5')
        self.assertEqual(out[3::4], bytes([0] * 8 + [255] * 56))

    def test_rgba_file_without_alpha_flag_is_opaque(self):
        Image.new('RGBA', (8, 8), (10, 200, 30, 0)).save(self.dir / 'r.png')    # like radio.png
        entry = textures.convert_texture(self.dir / 'r.png', 9)
        self.assertEqual(textures.parse_entry(entry['data'])[0]['format'], dxt.FORMAT_DXT1)
        head, levels = self.check_levels(entry, 8, 8)
        out = dxt_decode.decode_level(levels[0][2], 8, 8, 'dxt1')
        self.assertEqual(out[3::4], bytes([255] * 64))
        self.assertTrue(all(abs(out[i + c] - v) <= 2
                            for i in range(0, 256, 4) for c, v in enumerate((10, 200, 30))))

    def test_image_entries_have_no_mips_and_can_be_scaled(self):
        src = gradient_png(self.dir / 'i.png', 32, 16)
        entry = textures.convert_image(src)
        self.assertEqual((entry['width'], entry['height'], entry['mips']), (32, 16, 1))
        head, levels = self.check_levels(entry, 32, 16)
        self.assertEqual(head['flags'], textures.IMAGE_FLAG)
        small = textures.convert_image(src, size=(16, 8))
        self.assertEqual((small['width'], small['height'], small['mips']), (16, 8, 1))
        self.assertEqual(len(textures.parse_entry(small['data'])[1]), dxt.level_size(16, 8, 0))

    def test_image_default_does_not_bake_the_black_colour_key(self):
        # DEVIATION(D-124): DrawImage's black colour key is not baked in by default
        img = Image.new('RGB', (8, 8), (0, 0, 0))
        img.putpixel((3, 3), (200, 200, 200))
        img.save(self.dir / 'k.png')
        plain = textures.convert_image(self.dir / 'k.png')
        self.assertEqual(plain['format'], dxt.FORMAT_DXT1)
        keyed = textures.convert_image(self.dir / 'k.png', mask=True)
        self.assertEqual((keyed['format'], keyed['flags']),
                         (dxt.FORMAT_DXT1A, textures.IMAGE_FLAG | uses.TEX_MASK))
        _, levels = self.check_levels(keyed, 8, 8)
        out = dxt_decode.decode_level(levels[0][2], 8, 8, 'dxt1a')
        self.assertEqual(out[3::4].count(255), 1)           # only the non-black pixel is opaque

    def test_deterministic_across_runs_and_process_counts(self):
        src = gradient_png(self.dir / 'd.png', 40, 24, 'RGBA')
        a = textures.convert_texture(src, 11)['data']
        self.assertEqual(a, textures.convert_texture(src, 11)['data'])
        game, overlay = make_game(self.dir)
        out1, out2 = self.dir / 'o1', self.dir / 'o2'
        cli.build(game, overlay, out1, jobs=1)
        cli.build(game, overlay, out2, jobs=2)
        for n in ('menu.pak', 'game.pak', 'en.pak', 'ru.pak', 'manifest.json'):
            self.assertEqual((out1 / n).read_bytes(), (out2 / n).read_bytes(), n)

    def test_unusable_images_fail_loudly(self):
        (self.dir / 'bad.jpg').write_bytes(b'not an image')
        with self.assertRaises(Exception):
            textures.decode(self.dir / 'bad.jpg')
        Image.new('I;16', (4, 4)).save(self.dir / 'deep.png')
        with self.assertRaises(textures.ConversionError):
            textures.decode(self.dir / 'deep.png')
        with self.assertRaises(textures.ConversionError):
            textures.fit(bytes(4 * 8 * 8), 8, 8, 4, 16)    # width shrinks, height grows

    def test_pack_roundtrip_of_texture_entries(self):
        src = gradient_png(self.dir / 'p.png', 16, 16)
        entry = textures.convert_texture(src, 9)
        f = self.dir / 'game.pak'
        pack.write_pack(f, 'game', [('a.png.t9', pack.TYPE_TEXTURE, entry['data'], 5, 16, 16)])
        _, entries = pack.read_pack(f)
        self.assertEqual((entries[0]['type'], entries[0]['meta0'], entries[0]['meta1']),
                         (pack.TYPE_TEXTURE, 16, 16))
        self.assertEqual(entries[0]['data'], entry['data'])
        self.assertEqual(pack.TYPE_NAMES[pack.TYPE_TEXTURE], 'texture')


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealTreeFlags(unittest.TestCase):
    """The flag table derived from game.bb and the models (no conversion needed)."""

    @classmethod
    def setUpClass(cls):
        cls.items, cls.report = plan.build_plan()

    def test_every_shipped_image_has_a_use(self):
        for it in self.items:
            if plan.pack_type(it.path) == 'texture' and it.path not in port_images.PORT_IMAGES:   # M6 step 6.6: made for the port
                if it.path in normal_maps.NORMAL_MAPS:   # OB-002 (D-183): the original ships it and never loads it
                    self.assertIn(it.original, self.report['unused'], it.path)
                else:
                    self.assertIn(it.original, self.report['uses'], it.path)

    def test_flag_table(self):
        table = {}
        for f, found in self.report['uses'].items():
            for u in found:
                table.setdefault((u.kind, u.flags), set()).add(f)
        shipped = {it.original for it in self.items if plan.pack_type(it.path) == 'texture'}
        got = {k: sorted(v & shipped) for k, v in table.items()}
        images = ['GFX/intro%d.jpg' % i for i in range(1, 6)] + [
            'GFX/scp.jpg', 'GFX/scplogo.png', 'GFX/sign.jpg']        # scpdone.jpg is not shipped (D-140)
        lightmaps = ['GFX/endingScene_LightMap%d.jpg' % i for i in range(5)]
        glimpses = ['GFX/npc/glimpse%d.png' % i for i in range(1, 5)]
        self.assertEqual(got[('image', 0)], sorted(images))
        self.assertEqual(got[('texture', 57)], sorted(lightmaps))     # RGB|MIPMAP|CLAMPU|CLAMPV
        self.assertEqual(got[('texture', 11)], sorted(glimpses))      # RGB|ALPHA|MIPMAP
        self.assertEqual(set(got), {('image', 0), ('texture', 9), ('texture', 11), ('texture', 57)})
        self.assertEqual(len(got[('texture', 9)]), 21)               # sign.jpg is both kinds
        self.assertIn('GFX/sign.jpg', got[('texture', 9)])
        # not a single call site uses the mask flag
        self.assertFalse([k for k in got if k[0] == 'texture' and k[1] & uses.TEX_MASK])

    def test_screen_scaled_images(self):
        self.assertEqual(sorted(self.report['screen_images']),
                         ['GFX/intro%d.jpg' % i for i in range(1, 6)] + ['GFX/scplogo.png'])


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealTreeConversion(unittest.TestCase):
    """Converts every shipped JPG/PNG once (a few seconds per CPU core) and checks the results."""

    @classmethod
    def setUpClass(cls):
        cls.rows = psnr_report.measure_all(min(4, os.cpu_count() or 1))
        print('\n' + psnr_report.format_report(cls.rows), file=sys.stderr)

    def test_entry_counts_and_formats(self):
        by_format = {}
        for r in self.rows:
            by_format[r['format']] = by_format.get(r['format'], 0) + 1
        self.assertEqual(by_format, {'dxt1': 40, 'dxt5': 4})       # no call site uses flag 4
        self.assertEqual(len(self.rows), 44)                       # 47 before the shared logo (M4 step 4.2, D-140)

    def test_sizes_follow_the_rules(self):
        by_path = {(r['pack'], r['path']): r for r in self.rows}
        for r in self.rows:
            if r['kind'] == 'texture':
                for n in (r['width'], r['height']):
                    self.assertEqual(n & (n - 1), 0, r['path'])
                    self.assertLessEqual(n, 1024)
        for n in ('173', 'clothwander', 'eyekiller', 'mental', 'unknown'):
            r = by_path[('game', f'gfx/npc/{n}.jpg.t9')]
            self.assertEqual((r['width'], r['height']), (512, 512))
        g4 = by_path[('game', 'gfx/npc/glimpse4.png.t11')]
        self.assertEqual((g4['width'], g4['height']), (512, 512))                  # D-124
        for pk in ('en', 'ru'):
            for i in range(1, 6):
                r = by_path[(pk, f'gfx/intro{i}.jpg.img')]
                self.assertEqual((r['width'], r['height']), (960, 540))
            self.assertNotIn((pk, 'gfx/scp.jpg.img'), by_path)         # the shared logo is in game.pak (D-140)
            self.assertNotIn((pk, 'gfx/scpdone.jpg.img'), by_path)
        r = by_path[('game', 'gfx/scp.jpg.img')]
        self.assertEqual((r['width'], r['height']), (640, 480))
        self.assertNotIn(('game', 'gfx/scpdone.jpg.img'), by_path)
        r = by_path[('game', 'gfx/scplogo.png.img')]
        self.assertEqual((r['width'], r['height']), (960, 540))

    def test_psnr_floor(self):
        worst, median, mean, low = psnr_report.summarize(self.rows)
        self.assertGreater(low, 28.0)
        self.assertGreater(median, 38.0)
        for r in self.rows:
            if r['alpha_psnr'] is not None:
                self.assertGreater(r['alpha_psnr'], 40.0, r['path'])

    def test_unresized_entries_compare_against_the_decoded_file(self):
        # the PSNR reference of an entry that is not resized is the file Pillow decodes
        path = plan.GAME_DIR / 'GFX/sign.jpg'
        ref, w, h = textures.prepare_texture(textures.decode(path), 9)
        want = Image.open(path).convert('RGBA').tobytes()
        self.assertEqual((w, h), (512, 512))
        self.assertEqual(ref, want)


if __name__ == '__main__':
    unittest.main()


GAME_DIR_GFX = ROOT / 'reference/original/scp087b-ee-v4.1/GFX'
RU_DIR_GFX = ROOT / 'reference/original/scp087b-ee-v4.1-ru-overlay/GFX'
# (entry base path, English file, Russian overlay file): the two pictures whose label line the converter covers.
# gfx/scpdone.jpg: D-123 option A ("Press SPACEBAR to continue"); gfx/scp.jpg: M4 step 4.2, D-140 ("Creating stairwell . . .").
LOGO_FILES = (('gfx/scpdone.jpg', GAME_DIR_GFX / 'scpdone.jpg', RU_DIR_GFX / 'scpdone.jpg'),
              ('gfx/scp.jpg', GAME_DIR_GFX / 'scp.jpg', RU_DIR_GFX / 'scp.jpg'))


@unittest.skipUnless(all(p.is_file() for _, a, b in LOGO_FILES for p in (a, b)), 'reference/original not present')
class TestPromptCover(unittest.TestCase):
    """D-123 option A and D-140: the label line of scpdone.jpg ("Press SPACEBAR to continue") and of scp.jpg ("Creating
    stairwell . . .", Russian "Генерация лестницы ...") is covered with black, in English and in the Russian overlay."""

    def covered(self, path, base):
        decoded = textures.decode(path)
        return decoded, textures.cover_prompt(decoded, base)

    def test_rectangle_is_black_and_everything_else_is_unchanged(self):
        for base, en, ru in LOGO_FILES:
            (size, (x0, y0, x1, y1)) = textures.PROMPT_COVERS[base]
            self.assertEqual((x0 % 4, y0 % 4, x1 % 4, y1 % 4), (0, 0, 0, 0))     # whole DXT blocks
            for path in (en, ru):               # English and the Russian overlay
                before, after = self.covered(path, base)
                self.assertEqual(after[1:], before[1:])
                self.assertEqual((before[1], before[2]), size)
                w = before[1]
                inside = outside = 0
                for y in range(before[2]):
                    for x in range(w):
                        o = (y * w + x) * 4
                        px_before, px_after = before[0][o:o + 4], after[0][o:o + 4]
                        if x0 <= x < x1 and y0 <= y < y1:
                            self.assertEqual(px_after, b'\x00\x00\x00\xff', (base, path.parent.parent.name, x, y))
                            inside += 1
                        else:
                            self.assertEqual(px_after, px_before, (base, path.name, x, y))
                            outside += 1
                self.assertEqual(inside, (x1 - x0) * (y1 - y0))
                self.assertEqual(inside + outside, 640 * 480)

    def test_it_covers_every_inked_pixel_of_the_label_and_nothing_of_the_logo(self):
        for base, en, ru in LOGO_FILES:
            (_, (x0, y0, x1, y1)) = textures.PROMPT_COVERS[base]
            for path in (en, ru):
                rgba_, w, h, _ = textures.decode(path)
                inked = [(x, y) for y in range(h) for x in range(w)
                         if max(rgba_[(y * w + x) * 4:(y * w + x) * 4 + 3]) > 8]
                label = [(x, y) for x, y in inked if y >= 330]               # below the logo and its tagline
                logo = [(x, y) for x, y in inked if y < 330]
                self.assertTrue(label and logo, (base, path))
                self.assertTrue(all(x0 <= x < x1 and y0 <= y < y1 for x, y in label), (base, path))
                self.assertLess(max(y for _, y in logo), y0)                 # the tagline stays whole
                self.assertEqual(min(y for _, y in label) >= 340, True)

    def test_the_stored_image_has_a_black_rectangle(self):
        for base, en, ru in LOGO_FILES:
            (_, (x0, y0, x1, y1)) = textures.PROMPT_COVERS[base]
            for path in (en, ru):
                res = textures.convert_file((str(path), base, [('image', 0, None)]))[0]
                head, body = textures.parse_entry(res['data'])
                fmt = dxt.FORMAT_NAMES[head['format']]
                level0 = dxt_decode.decode_level(body[:dxt.level_size(640, 480, head['format'])], 640, 480, fmt)
                rows = {bytes(level0[(y * 640 + x0) * 4:(y * 640 + x1) * 4]) for y in range(y0, y1)}
                self.assertEqual(rows, {b'\x00\x00\x00\xff' * (x1 - x0)})
                self.assertEqual((res['width'], res['height']), (640, 480))

    def test_other_images_are_untouched_and_a_wrong_size_stops(self):
        decoded = (b'\x01\x02\x03\xff' * 4, 2, 2, False)
        self.assertIs(textures.cover_prompt(decoded, 'gfx/sign.jpg'), decoded)
        for base in ('gfx/scp.jpg', 'gfx/scpdone.jpg'):
            with self.assertRaises(textures.ConversionError):
                textures.cover_prompt(decoded, base)

    def test_converter_versions_were_bumped(self):
        from assets import manifest
        converters = manifest.tool_versions()['converters']
        self.assertGreaterEqual(converters['texture'], 4)     # 4: the scp.jpg cover (M4 step 4.2)
        self.assertGreaterEqual(converters['font'], 2)
        self.assertGreaterEqual(manifest.PIPELINE_VERSION, 7)
