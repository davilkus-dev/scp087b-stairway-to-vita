"""D-190: the broken-room radio plays the port's own file; the original's commercial song is in no pack.

The file (assets/sfx/radio_music.ogg, tools/make_radio_song.py) must keep the shape measured on the original: its exact length and
format, static / song / burst / static, the radio's band, the levels. The numbers below are measurements, not samples.
"""
import array
import math
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

from assets import audio, cache, cli, manifest, pack, plan, port_sounds  # noqa: E402

KEY = 'sfx/radio/radiomusic.ogg'
SOURCE = ROOT / 'assets/sfx/radio_music.ogg'
RATE = 22050


def original_sha256():
    for line in (ROOT / 'reference/original/SHA256SUMS').read_text(encoding='utf-8').splitlines():
        digest, name = line.split(None, 1)
        if name.endswith('scp087b-ee-v4.1/SFX/Radio/radioMusic.ogg'):
            return digest
    raise AssertionError('radioMusic.ogg is not in SHA256SUMS')


class TestPackEntry(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.items, cls.report = plan.build_plan()

    def test_the_port_file_ships_under_the_original_name(self):
        item, = [i for i in self.items if i.path == KEY]
        self.assertEqual((item.pack, Path(item.source), item.original, item.overlay), ('game', SOURCE, 'SFX/Radio/radioMusic.ogg', False))
        entry, = audio.convert_file(cli._sound_job(item, self.report))
        self.assertEqual((entry['path'], entry['type'], entry['frames'], entry['sample_rate'], entry['channels']),
                         (KEY + '.3d', 'ogg', 5514044, RATE, 2))
        with tempfile.TemporaryDirectory() as tmp:
            packed = Path(tmp) / 'game.pak'
            pack.write_pack(packed, 'game', [(entry['path'], pack.TYPE_OGG, entry['data'], len(entry['data']), 5514044, RATE)])
            _, entries = pack.read_pack(packed)
        self.assertEqual(entries[0]['data'], SOURCE.read_bytes())

    def test_no_shipped_file_is_the_original_song(self):
        song = original_sha256()
        self.assertEqual([i.path for i in self.items if cache.file_sha256(i.source) == song], [])
        # the VPK takes every other file of assets/ as it is
        self.assertEqual([str(p) for p in (ROOT / 'assets').rglob('*') if p.is_file() and cache.file_sha256(p) == song], [])

    def test_every_replacement_is_used_and_in_the_cache_key(self):
        inputs = {Path(p) for _, p in cache.input_files(plan.GAME_DIR, plan.OVERLAY_DIR)}
        for key, spec in port_sounds.PORT_SOUNDS.items():
            self.assertEqual(sum(i.path == key for i in self.items), 1)
            self.assertIn(port_sounds.ROOT / spec.source, inputs)

    def test_a_built_pack_never_holds_it(self):
        built = ROOT / 'build/assets'
        versions = manifest.tool_versions()
        key = cache.compute_key(plan.GAME_DIR, plan.OVERLAY_DIR, versions)[0]
        if cache.stale_reason(built, key) is not None:
            self.skipTest('no up-to-date packs in build/assets')
        song = original_sha256()
        for name in pack.PACK_NAMES:
            _, entries = pack.read_pack(built / f'{name}.pak')
            self.assertEqual([e['path'] for e in entries if manifest.sha256(e['data']) == song], [])

    def test_the_vpk_does_not_carry_a_second_copy(self):
        text = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
        self.assertIn('OR path MATCHES "^assets/(sfx|music)/")\n    continue()', text)


class TestShape(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.full = cls.mono('anull')
        cls.low = cls.mono('lowpass=f=150,lowpass=f=150')
        cls.high = cls.mono('highpass=f=6000,highpass=f=6000')

    @staticmethod
    def mono(chain):
        """The sum the console plays, (L + R) / 2 (D-128), through a filter."""
        raw = subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-i', str(SOURCE), '-af', f'pan=mono|c0=0.5*c0+0.5*c1,{chain}',
                              '-f', 'f32le', '-'], check=True, stdout=subprocess.PIPE).stdout
        out = array.array('f')
        out.frombytes(raw)
        return out

    @staticmethod
    def level(samples, start, end):
        part = samples[int(start * RATE):int(end * RATE)]
        return 10 * math.log10(math.fsum(v * v for v in part) / len(part) + 1e-14)

    def test_levels_over_time(self):
        self.assertEqual(len(self.full), 5514044)
        for start, end, measured in ((0, 17.3, -31.8), (20.6, 241.9, -25.5), (242.25, 242.75, -22.5), (243.6, 249.7, -31.9),
                                     (249.9, 250.05, -64.5)):   # the original's levels, dBFS
            self.assertAlmostEqual(self.level(self.full, start, end), measured, delta=1.5, msg=f'{start} to {end} s')

    def test_static_is_steady(self):
        levels = [self.level(self.full, t, t + 1) for t in range(17)]
        self.assertLess(max(levels) - min(levels), 1.0)

    def test_radio_band(self):
        for start, end in ((0, 17.3), (20.6, 241.9)):
            whole = self.level(self.full, start, end)
            self.assertLess(self.level(self.low, start, end), whole - 18)
            self.assertLess(self.level(self.high, start, end), whole - 28)


class TestCredit(unittest.TestCase):
    def test_every_place_names_track_licence_and_edit(self):
        for name in ('README.md', 'THIRD_PARTY_NOTICES.md', 'tools/manual/en.txt', 'tools/manual/ru.txt', 'assets/strings/en.txt',
                     'assets/strings/ru.txt'):
            text = re.sub(r'\s+', ' ', (ROOT / name).read_text(encoding='utf-8'))
            at = text.find('Your Call')
            self.assertGreater(at, 0, name)
            near = text[max(0, at - 200):at + 420]
            self.assertIn('MacLeod', near, name)
            self.assertRegex(near, r'4\.0', name)
            self.assertRegex(near, r'(?i)edited|с изменениями', name)
        self.assertIn('"ui.credits.p.music.radio"', (ROOT / 'src/app/screens/credits_screen.cpp').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
