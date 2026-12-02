"""Build cache of the asset pipeline (M2 step 7, tools/assets/cache.py): hit, miss on a changed
input, miss on a changed tool version, and the ways an output folder can be stale or damaged."""
import contextlib
import io
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cache, cli, manifest as mf, pack, plan  # noqa: E402
from test_assets import image_bytes, make_game  # noqa: E402

PACKS = tuple(f'{n}.pak' for n in pack.PACK_NAMES)


def run(game, overlay, out, versions=None):
    """cli.main(['build', ...]) -> (exit code, stdout). ``versions``: replacement tool versions."""
    argv = ['build', '--game', str(game), '--overlay', str(overlay), '--out', str(out), '--jobs', '1']
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        if versions is None:
            code = cli.main(argv)
        else:
            with mock.patch.object(mf, 'tool_versions', return_value=versions):
                code = cli.main(argv)
    return code, buf.getvalue()


def snapshot(out):
    return {n: ((Path(out) / n).stat().st_mtime_ns, (Path(out) / n).read_bytes())
            for n in PACKS + ('manifest.json',)}


class TestCache(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.game, self.overlay = make_game(self.root)
        self.out = self.root / 'out'

    def first_build(self):
        code, text = run(self.game, self.overlay, self.out)
        self.assertEqual(code, 0, text)
        self.assertIn('[INFO] rebuilding all assets: no manifest.json', text)
        return snapshot(self.out)

    def assert_rebuilds(self, reason, before, versions=None):
        code, text = run(self.game, self.overlay, self.out, versions)
        self.assertEqual(code, 0, text)
        self.assertNotIn('up to date', text)
        self.assertIn(f'[INFO] rebuilding all assets: {reason}', text)
        self.assertIn('[OK]', text)
        return snapshot(self.out)

    def test_hit(self):
        before = self.first_build()
        recorded = json.loads((self.out / 'manifest.json').read_text())
        self.assertEqual(recorded['manifest_version'], mf.MANIFEST_VERSION)
        self.assertEqual(set(recorded['cache']['packs']), set(pack.PACK_NAMES))
        self.assertEqual(len(recorded['cache']['key']), 64)
        with mock.patch.object(cli, 'build', side_effect=AssertionError('converted again')):
            code, text = run(self.game, self.overlay, self.out)
        self.assertEqual((code, text), (0, '[OK] assets up to date\n'))
        self.assertEqual(snapshot(self.out), before)      # not even re-written (the VPK step keys on it)

    def test_miss_on_changed_input(self):
        before = self.first_build()
        wall = self.game / 'GFX/Wall.JPG'
        original = wall.read_bytes()
        for label, change in (
                ('media file', lambda: wall.write_bytes(original + b'\0')),
                ('source code', lambda: (self.game / 'source/game.bb').write_bytes(
                    (self.game / 'source/game.bb').read_bytes() + b'; edit\r\n')),
                ('unused file', lambda: (self.game / 'GFX/unused.jpg').write_bytes(b'changed')),
                ('new file', lambda: (self.game / 'GFX/extra.png').write_bytes(b'new')),
                ('overlay file', lambda: (self.overlay / 'GFX/nothere.jpg').write_bytes(b'changed'))):
            with self.subTest(change=label):
                change()
                after = self.assert_rebuilds('inputs or tool versions changed', before)
                self.assertEqual(run(self.game, self.overlay, self.out)[1], '[OK] assets up to date\n')
                before = after

    def test_changed_media_changes_the_packs(self):
        before = self.first_build()
        (self.game / 'GFX/Wall.JPG').write_bytes(image_bytes('JPEG', (200, 10, 10)))
        after = self.assert_rebuilds('inputs or tool versions changed', before)
        self.assertNotEqual(after['en.pak'][1], before['en.pak'][1])
        self.assertEqual(after['menu.pak'][1], before['menu.pak'][1])     # same bytes, rewritten

    def test_miss_on_changed_tool_version(self):
        before = self.first_build()
        base = mf.tool_versions()
        edits = {
            'pipeline': lambda v: v.update(pipeline=v['pipeline'] + 1),
            'pack format': lambda v: v.update(pack_format=v['pack_format'] + 1),
            'converter': lambda v: v['converters'].update(texture=v['converters']['texture'] + 1),
            'pillow': lambda v: v.update(pillow='0.0.1'),
            'freetype': lambda v: v.update(freetype='0.0.1'),
            'ffmpeg': lambda v: v['ffmpeg'].update(version='0.0.1'),
            'ffmpeg libavcodec': lambda v: v['ffmpeg'].update(libavcodec='0.0.1'),
        }
        for label, edit in edits.items():
            with self.subTest(version=label):
                changed = json.loads(json.dumps(base))
                edit(changed)
                self.assertNotEqual(changed, base)
                before = self.assert_rebuilds('inputs or tool versions changed', before, changed)
                # Back on the real versions it is a miss again (the key is not "latest wins").
                before = self.assert_rebuilds('inputs or tool versions changed', before)
        self.assertEqual(run(self.game, self.overlay, self.out)[1], '[OK] assets up to date\n')

    def test_miss_on_changed_pipeline_code(self):
        fake = self.root / 'fake_converter.py'
        fake.write_text('x = 1\n')
        versions = mf.tool_versions()
        with mock.patch.object(cache, 'code_files', return_value=[('code/assets/fake.py', fake)]):
            a, _ = cache.compute_key(self.game, self.overlay, versions)
            fake.write_text('x = 2\n')
            b, _ = cache.compute_key(self.game, self.overlay, versions)
        self.assertNotEqual(a, b)
        # The real code files are hashed: the converters and the inventory that decides what ships.
        labels = [label for label, _ in cache.code_files()]
        self.assertIn('code/assets/cache.py', labels)
        self.assertIn('code/assets/textures.py', labels)
        self.assertIn('code/asset_inventory.py', labels)

    def test_key_ignores_where_the_tree_lives_and_file_times(self):
        versions = mf.tool_versions()
        a = cache.compute_key(self.game, self.overlay, versions)
        other = self.root / 'elsewhere'
        shutil.copytree(self.game, other / 'g')
        shutil.copytree(self.overlay, other / 'o')
        (other / 'g/GFX/Wall.JPG').touch()
        self.assertEqual(cache.compute_key(other / 'g', other / 'o', versions), a)
        labels = [label for label, _ in cache.input_files(self.game, self.overlay)]
        self.assertIn('game/source/game.bb', labels)
        self.assertIn('overlay/GFX/wall.jpg', labels)
        self.assertIn('font/LiberationMono-Regular.ttf', labels)
        self.assertEqual(labels, sorted(labels))

    def test_stale_or_damaged_output_is_rebuilt(self):
        before = self.first_build()
        recorded = (self.out / 'manifest.json').read_text()
        damage = {
            'a missing manifest': (lambda: (self.out / 'manifest.json').unlink(), 'no manifest.json'),
            'a corrupt manifest': (lambda: (self.out / 'manifest.json').write_text('{'),
                                   'manifest.json has no usable cache record'),
            'an empty manifest': (lambda: (self.out / 'manifest.json').write_text('{}'),
                                  'manifest.json has no usable cache record'),
            'a manifest without cache record': (
                lambda: (self.out / 'manifest.json').write_text(json.dumps(
                    {k: v for k, v in json.loads(recorded).items() if k != 'cache'})),
                'manifest.json has no usable cache record'),
            'an old manifest version': (
                lambda: (self.out / 'manifest.json').write_text(json.dumps(
                    {**json.loads(recorded), 'manifest_version': 1})),
                'manifest.json is from another pipeline version'),
            'a missing pack': (lambda: (self.out / 'en.pak').unlink(), 'en.pak is missing'),
            'a truncated pack': (lambda: (self.out / 'game.pak').write_bytes(
                (self.out / 'game.pak').read_bytes()[:-4096]), 'game.pak does not match the manifest'),
            'a flipped byte': (lambda: (self.out / 'ru.pak').write_bytes(
                bytes([(self.out / 'ru.pak').read_bytes()[0] ^ 1]) +
                (self.out / 'ru.pak').read_bytes()[1:]), 'ru.pak does not match the manifest'),
        }
        for label, (change, reason) in damage.items():
            with self.subTest(damage=label):
                change()
                before = self.assert_rebuilds(reason, before)
                self.assertEqual(json.loads((self.out / 'manifest.json').read_text())['cache']['key'],
                                 json.loads(recorded)['cache']['key'])

    def test_failed_build_leaves_no_manifest(self):
        self.first_build()
        (self.game / 'GFX/Wall.JPG').write_bytes(b'not an image')
        with self.assertRaises(Exception):
            run(self.game, self.overlay, self.out)
        self.assertFalse((self.out / 'manifest.json').exists())
        self.assertFalse((self.out / 'manifest.json.tmp').exists())
        # Back to the old input: the old key, but there is no manifest, so it is rebuilt.
        (self.game / 'GFX/Wall.JPG').write_bytes(image_bytes('JPEG', (16, 16, 16)))
        code, text = run(self.game, self.overlay, self.out)
        self.assertEqual(code, 0)
        self.assertIn('no manifest.json', text)

    def test_missing_ffmpeg_stops_the_build(self):
        with mock.patch('shutil.which', return_value=None):
            code, _ = run(self.game, self.overlay, self.out)
        self.assertEqual(code, 1)
        self.assertFalse((self.out / 'manifest.json').exists())

    def test_real_tree_key_is_stable_and_cheap(self):
        if not plan.GAME_DIR.is_dir():
            self.skipTest('reference/original not present')
        versions = mf.tool_versions()
        a = cache.compute_key(plan.GAME_DIR, plan.OVERLAY_DIR, versions)
        self.assertEqual(cache.compute_key(plan.GAME_DIR, plan.OVERLAY_DIR, versions), a)
        self.assertGreater(a[1], 250)


if __name__ == '__main__':
    unittest.main()
