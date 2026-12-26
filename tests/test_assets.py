import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, pack, paths, plan, textures  # noqa: E402
import dxt_decode  # noqa: E402
from audio_fixtures import ogg_bytes  # noqa: E402


def image_bytes(fmt, color, size=(8, 8)):
    """A tiny solid-colour JPEG or PNG file."""
    out = io.BytesIO()
    Image.new('RGB', size, color).save(out, fmt)
    return out.getvalue()


# A real TrueType file stands in for Pretext.TTF (the pipeline reads its tables and rasterises it).
FONT_FILE = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'

BB = (b'Global a = LoadSound("SFX\\Button.ogg")\r\n'
      b'tex = LoadTexture("GFX\\Wall.JPG")\r\n'
      b'b = LoadSound("SFX\\Gone.ogg")\r\n'
      b'f = LoadFont("GFX\\pretext.ttf", 18)\r\n'
      b'For i = 1 To 2 : s = LoadSound("SFX\\Step"+i+".ogg") : Next\r\n'
      b'l = LoadImage("GFX\\launcher.jpg")\r\n'
      b'm = LoadMesh("GFX\\room.x")\r\n'
      b'c = Load3DSound("SFX\\Long.ogg")\r\n'
      b'd = LoadSound("SFX\\Both.ogg") : e = Load3DSound("SFX\\Both.ogg")\r\n')


ROOM_X = (b'xof 0302txt 0032\r\n'
          b'Material Floor { 1;1;1;1;;0.0;0;0;0;;0;0;0;;\r\n TextureFileName { "Floor Tex.png"; }\r\n}\r\n'
          b'Mesh Room {\r\n 3;\r\n 0;0;0;,\r\n 1;0;0;,\r\n 0;0;1;;\r\n 1;\r\n 3;0,1,2;;\r\n'
          b' MeshMaterialList {\r\n  1;\r\n  1;\r\n  0;\r\n  { Floor }\r\n }\r\n}\r\n')


def make_game(root, with_overlay=True):
    game = Path(root) / 'game'
    (game / 'source').mkdir(parents=True)
    (game / 'source/game.bb').write_bytes(BB)
    # Sounds are real Ogg Vorbis (the pipeline decodes them): Button, Step1 and Step2 are short
    # (pcm), Long.ogg is 6 s (stays ogg), Both.ogg is stereo, short and loaded both ways.
    files = {'SFX/Button.ogg': ogg_bytes(4410), 'GFX/Wall.JPG': image_bytes('JPEG', (16, 16, 16)),
             'GFX/Pretext.TTF': FONT_FILE.read_bytes(), 'SFX/Step1.ogg': ogg_bytes(2205),
             'SFX/Step2.ogg': ogg_bytes(2205, channels=2), 'SFX/Long.ogg': ogg_bytes(6 * 44100),
             'SFX/Both.ogg': ogg_bytes(3000, channels=2),
             'GFX/launcher.jpg': b'launcher', 'GFX/room.x': ROOM_X,
             'GFX/Floor Tex.png': image_bytes('PNG', (255, 0, 0)), 'GFX/unused.jpg': b'u',
             'SFX/Music/Deep Hell.ogg': ogg_bytes(1000)}
    for rel, data in files.items():
        p = game / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    overlay = Path(root) / 'overlay'
    if with_overlay:
        for rel, data in {'GFX/wall.jpg': image_bytes('JPEG', (248, 248, 248)),
                          'GFX/launcher.jpg': b'l-ru', 'GFX/nothere.jpg': b'x'}.items():
            p = overlay / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
    return game, overlay


class TestPaths(unittest.TestCase):
    def test_normalise(self):
        self.assertEqual(paths.normalise('GFX\\npc\\173.jpg'), 'gfx/npc/173.jpg')
        self.assertEqual(paths.normalise('SFX/Music/Deep Hell.ogg'), 'sfx/music/deep_hell.ogg')
        self.assertEqual(paths.normalise('GFX\\pretext.ttf'), paths.normalise('GFX/Pretext.TTF'))
        self.assertEqual(paths.blitz_path('GFX/npc/173.jpg'), 'GFX\\npc\\173.jpg')

    def test_reject(self):
        for bad in ('', 'a;b.png', 'a=b.png', '../x.png', 'gfx/../x', 'gfx//x', 'gfx/é.png', '/x'):
            with self.assertRaises(ValueError, msg=bad):
                paths.normalise(bad)


class TestPack(unittest.TestCase):
    def test_roundtrip_layout(self):
        with tempfile.TemporaryDirectory() as t:
            f = Path(t) / 'game.pak'
            items = [('b/z.bin', pack.TYPE_RAW, b'z' * 5000, 5000),
                     ('a.ogg', pack.TYPE_OGG, b'OggS', 4), ('empty', pack.TYPE_RAW, b'', 0)]
            placed = pack.write_pack(f, 'game', items)
            self.assertEqual(f.stat().st_size % pack.ALIGN, 0)
            self.assertEqual([e['path'] for e in placed], ['a.ogg', 'b/z.bin', 'empty'])
            self.assertTrue(all(e['offset'] % pack.ALIGN == 0 for e in placed))
            name, entries = pack.read_pack(f)
            self.assertEqual(name, 'game')
            self.assertEqual({e['path']: e['data'] for e in entries},
                             {'a.ogg': b'OggS', 'b/z.bin': b'z' * 5000, 'empty': b''})
            self.assertEqual(entries[0]['type'], pack.TYPE_OGG)
            first = f.read_bytes()
            pack.write_pack(f, 'game', list(reversed(items)))   # input order must not matter
            self.assertEqual(f.read_bytes(), first)

    def test_reject_corruption_and_duplicates(self):
        with tempfile.TemporaryDirectory() as t:
            f = Path(t) / 'x.pak'
            pack.write_pack(f, 'menu', [('a', pack.TYPE_RAW, b'data', 4)])
            good = f.read_bytes()
            bad_crc = bytearray(good); bad_crc[pack.ALIGN] ^= 1
            cases = [good[:10], good[:-1], b'XXXX' + good[4:], bytes(bad_crc)]
            for blob in cases:
                f.write_bytes(blob)
                with self.assertRaises(pack.PackError):
                    pack.read_pack(f)
            with self.assertRaises(ValueError):
                pack.write_pack(f, 'menu', [('a', 0, b'', 0), ('a', 0, b'', 0)])


class TestSyntheticBuild(unittest.TestCase):
    def test_plan_and_build(self):
        with tempfile.TemporaryDirectory() as t:
            game, overlay = make_game(t)
            out1, out2 = Path(t) / 'o1', Path(t) / 'o2'
            m = cli.build(game, overlay, out1)
            cli.build(game, overlay, out2)
            for n in ('menu.pak', 'game.pak', 'en.pak', 'ru.pak', 'manifest.json'):
                self.assertEqual((out1 / n).read_bytes(), (out2 / n).read_bytes(), n)
            where = {(e['pack'], e['path']) for e in m['entries']}
            # JPG/PNG become texture entries named <path>.t<flags> (LoadTexture, model brush).
            # Sounds are named <path>.2d (LoadSound) or .3d (Load3DSound), one entry per use.
            self.assertEqual(where, {
                ('menu', 'sfx/button.ogg.2d'), ('en', 'gfx/wall.jpg.t9'), ('ru', 'gfx/wall.jpg.t9'),
                ('menu', 'gfx/menu.ttf.f30'), ('menu', 'gfx/menu.ttf.f24'),     # the port's menu font (M6 step 6.1)
                ('menu', 'gfx/scp_emblem.png.img'),                          # the credits card's emblem (M6 step 6.6)
                ('menu', 'gfx/menu_background.png.img'),                     # the main menu's background (M7, D-159)
                ('menu', 'gfx/calibration_smiler.png.img'),                  # the calibration screen's Smiler (post-port batch 2, D-170)
                ('menu', 'gfx/save_icon.png.img'),                           # the save icon (tests/test_save_icon.py)
                ('menu', 'music/menu_endless_staircase.ogg.stream'),         # the main menu's music, streamed (M7, D-159)
                ('game', 'gfx/pretext.ttf.f18'), ('game', 'sfx/step1.ogg.2d'),
                ('game', 'sfx/step2.ogg.2d'), ('game', 'sfx/long.ogg.3d'),
                ('game', 'sfx/both.ogg.2d'), ('game', 'sfx/both.ogg.3d'),
                ('game', 'gfx/room.x.m'), ('game', 'gfx/floor_tex.png.t9')})
            types = {e['path']: e['type'] for e in m['entries']}
            self.assertEqual((types['sfx/button.ogg.2d'], types['sfx/long.ogg.3d'],
                              types['sfx/both.ogg.3d']), ('pcm', 'ogg', 'pcm'))
            # Not shipped: unused files, the replaced launcher image, the missing file.
            self.assertNotIn('gfx/launcher.jpg', {e['path'] for e in m['entries']})
            self.assertEqual(m['missing'], ['SFX\\Gone.ogg'])
            self.assertEqual(m['not_shipped']['overlay_without_english_file'],
                             ['GFX/launcher.jpg', 'GFX/nothere.jpg'])
            self.assertEqual(cli.verify(out1), [])
            for pack_name, grey in (('ru', 248), ('en', 16)):
                _, entries = pack.read_pack(out1 / f'{pack_name}.pak')
                self.assertEqual(entries[0]['type'], pack.TYPE_TEXTURE)
                self.assertEqual((entries[0]['meta0'], entries[0]['meta1']), (8, 8))
                head, body = textures.parse_entry(entries[0]['data'])
                self.assertEqual((head['format'], head['mips'], head['flags']), (0, 4, 9))
                level0 = dxt_decode.decode_level(body[:32], 8, 8, 'dxt1')   # four 8-byte blocks
                self.assertTrue(all(abs(level0[i] - grey) <= 2
                                    for i in range(len(level0)) if i % 4 != 3))
            room = next(e for e in m['entries'] if e['path'] == 'gfx/room.x.m')
            self.assertEqual((room['type'], room['kind'], room['load'], room['vertices'],
                              room['triangles'], room['textures'], room['uses']),
                             ('mesh', 'mesh', 'LoadMesh', 3, 1, ['gfx/floor_tex.png.t9'],
                              ['game.bb:7 LoadMesh']))
            self.assertEqual(m['tools']['converters']['mesh'], 2)
            self.assertEqual(m['tools']['converters']['font'], 4)   # 4: M6 step 6.1 (the menu font and its symbols); 3: M3 step 3.6 (the Start symbol); 2: step 3.5 (Cyrillic, Cross and Circle)
            self.assertIn('freetype', m['tools'])
            font = next(e for e in m['entries'] if e['type'] == 'font' and e['pack'] == 'game')   # the menu font is the port's (M6 6.1)
            self.assertEqual((font['kind'], font['load_height'], font['blitz'], font['uses'],
                              font['code_spellings']),
                             ('font', 18, 'GFX\\Pretext.TTF', ['game.bb:4 LoadFont'],
                              ['GFX\\pretext.ttf']))
            self.assertEqual(m['substituted'], {})
            self.assertIn('version', m['tools']['ffmpeg'])
            wall = next(e for e in m['entries'] if e['pack'] == 'en')
            self.assertEqual(wall['blitz'], 'GFX\\Wall.JPG')
            self.assertEqual(wall['source_size'], (game / 'GFX/Wall.JPG').stat().st_size)
            self.assertEqual(len(wall['source_sha256']), 64)
            self.assertEqual((wall['kind'], wall['width'], wall['height'], wall['format'],
                              wall['mips'], wall['flags']), ('texture', 8, 8, 'dxt1', 4, 9))
            self.assertEqual(wall['uses'], ['game.bb:2 LoadTexture'])
            self.assertEqual(m['tools']['pipeline'], 8)
            self.assertIn('pillow', m['tools'])
            self.assertNotIn('gfx/gone.ogg', {e['path'] for e in m['entries']})

    def test_verify_detects_damage(self):
        with tempfile.TemporaryDirectory() as t:
            game, overlay = make_game(t)
            out = Path(t) / 'o'
            cli.build(game, overlay, out)
            blob = bytearray((out / 'game.pak').read_bytes())
            blob[pack.ALIGN] ^= 1
            (out / 'game.pak').write_bytes(bytes(blob))
            self.assertTrue(cli.verify(out))

    def test_cli_entry_point(self):
        with tempfile.TemporaryDirectory() as t:
            game, overlay = make_game(t)
            out = Path(t) / 'o'
            self.assertEqual(cli.main(['build', '--game', str(game), '--overlay', str(overlay),
                                       '--out', str(out)]), 0)
            self.assertEqual(cli.main(['verify', '--out', str(out)]), 0)
            self.assertEqual(cli.main(['build', '--game', str(Path(t) / 'nope'),
                                       '--out', str(out)]), 1)


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealTree(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.items, cls.report = plan.build_plan()

    def test_counts_match_inventory(self):
        by = {}
        for it in self.items:
            by.setdefault(it.pack, []).append(it)
        # 239 files - 33 unused - 9 replaced (7 launcher images, player.jpg, scpdone.jpg: the shared logo, D-140)
        # = 197 distinct paths, plus the substitute for the missing GFX\\Courier.ttf (D-103) = 198 items, plus the port's
        # own menu font (M6 step 6.1, D-148 item 2: one item, two entries f30 and f24) = 199, plus the credits card's emblem drawn
        # from the owner's SVG (M6 step 6.6, D-154) = 200, plus the main menu's background render and its streamed music (M7, D-159) = 202, plus the calibration screen's Smiler, the original's glimpse1.png over black
        # (post-port batch 2, D-170) = 203, plus the two normal maps the original ships but never loads, drawn by the port's bump
        # shader (OB-002, D-183; still counted in 'unused' below) = 205, plus the save icon = 206; 26 of
        # them also exist in the Russian overlay (35 minus 7 launcher images minus scp.jpg and scpdone.jpg: the
        # logo ships once, from the English file, in game.pak).
        self.assertEqual(len(by['menu']) + len(by['game']) + len(by['en']), 206)
        self.assertEqual((len(by['menu']), len(by['en']), len(by['ru'])), (7, 26, 26))   # menu: button.ogg, the menu font, the emblem, the background, the music, the calibration Smiler, the save icon
        self.assertEqual(len(self.report['unused']), 33)
        self.assertEqual(len(self.report['excluded']), 9)
        self.assertEqual(len([i for i in by['game'] if i.path.endswith('.x')]), 47)

    def test_missing_and_odd_names(self):
        paths_ = {(i.pack, i.path) for i in self.items}
        self.assertIn(('game', 'gfx/pretext.ttf'), paths_)          # code says pretext.ttf
        self.assertIn(('game', 'gfx/courier.ttf'), paths_)          # missing file: Liberation Mono (D-103)
        self.assertIn(('game', 'sfx/music/deep_hell.ogg'), paths_)       # plan names (no suffix yet)
        self.assertIn(('menu', 'sfx/button.ogg'), paths_)
        self.assertEqual({p for _, p in paths_} & {'sfx/monsters/act_radio6.ogg',
                                                    'sfx/events/transision.ogg'}, set())
        self.assertEqual(self.report['missing'], ['SFX\\Events\\transision.ogg',
                                                  'SFX\\Monsters\\act_radio6.ogg'])
        self.assertEqual(list(self.report['substituted']), ['GFX\\Courier.ttf'])
        self.assertEqual(self.report['code_spellings']['gfx/pretext.ttf'], ['GFX\\pretext.ttf'])

    def test_real_files_roundtrip(self):
        pick = [i for i in self.items if i.path in ('sfx/button.ogg', 'gfx/npc/173.jpg')]   # raw bytes
        self.assertEqual(len(pick), 2)
        with tempfile.TemporaryDirectory() as t:
            f = Path(t) / 'game.pak'
            pack.write_pack(f, 'game', [(i.path, pack.TYPE_RAW, i.source.read_bytes(),
                                         i.source.stat().st_size) for i in pick])
            _, entries = pack.read_pack(f)
            for e, i in zip(sorted(entries, key=lambda e: e['path']),
                            sorted(pick, key=lambda i: i.path)):
                self.assertEqual(e['data'], i.source.read_bytes())


if __name__ == '__main__':
    unittest.main()
