"""Tests for the audio converter (M2 step 3): downmix, resampler, int16, pcm entries, the 5 s split,
call-site classification and the real tree."""
import io
import math
import os
import shutil
import struct
import sys
import tempfile
import unittest
from fractions import Fraction
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import asset_inventory  # noqa: E402
from assets import audio, cli, pack, plan, sounds  # noqa: E402
import audio_report  # noqa: E402
from audio_fixtures import ogg_bytes, sine_frames, write_ogg  # noqa: E402
from test_assets import make_game  # noqa: E402


def ogg_granules(path):
    """(first, last) granule position of an Ogg file, read from the page headers."""
    blob = Path(path).read_bytes()
    pos, first, last = 0, None, None
    while pos + 27 <= len(blob):
        if blob[pos:pos + 4] != b'OggS':
            raise ValueError(f'{path}: not an Ogg page at {pos}')
        granule = struct.unpack_from('<q', blob, pos + 6)[0]
        segments = blob[pos + 27:pos + 27 + blob[pos + 26]]
        if granule >= 0:
            first = granule if first is None else first
            last = granule
        pos += 27 + blob[pos + 26] + sum(segments)
    return first, last


def sine(freq, rate, frames, amplitude):
    return [amplitude * math.sin(2 * math.pi * freq * i / rate) for i in range(frames)]


def rms(x):
    return math.sqrt(math.fsum(v * v for v in x) / len(x))


class TestDownmix(unittest.TestCase):
    def test_average_of_the_two_channels(self):
        # interleaved L R L R ...; float32-exact values, so the double result is exact
        self.assertEqual(audio.downmix_mono([1.0, 0.0, 0.5, -0.5, -1.0, -1.0, 0.25, 0.75]),
                         [0.5, 0.0, -1.0, 0.5])

    def test_does_not_clip_or_scale(self):
        # full scale on both channels stays full scale (the plain average, not 1/sqrt(2))
        self.assertEqual(audio.downmix_mono([1.0, 1.0, -1.0, -1.0]), [1.0, -1.0])

    def test_opposite_channels_cancel(self):
        self.assertEqual(audio.downmix_mono([0.7, -0.7, -0.3, 0.3]), [0.0, 0.0])

    def test_deinterleave_roundtrip(self):
        x = [float(i) for i in range(12)]
        self.assertEqual(audio.interleave(audio.deinterleave(x, 2)), x)
        self.assertEqual(audio.interleave(audio.deinterleave(x, 1)), x)


class TestResampler(unittest.TestCase):
    def test_frame_count_rule(self):
        for n in list(range(0, 400)) + [1000, 59094, 60000, 240000, 240001]:
            self.assertEqual(audio.out_frames(n, 22050), 2 * n)
            want = math.floor(Fraction(n * 147, 160) + Fraction(1, 2))     # halves round up
            self.assertEqual(audio.out_frames(n, 48000), want, n)
            self.assertEqual(audio.out_frames(n, 44100), n)
        # a half: 80 frames at 48 kHz = 73.5 frames at 44.1 kHz -> 74
        self.assertEqual(audio.out_frames(80, 48000), 74)
        self.assertEqual(len(audio.resample([0.0] * 80, 48000)), 74)
        self.assertEqual(len(audio.resample([0.0] * 1001, 22050)), 2002)
        self.assertEqual(audio.resample([0.1, 0.2], 44100), [0.1, 0.2])    # same rate: untouched

    def test_filter_bank_properties(self):
        for rate in (48000, 22050):
            period_in, period_out, base, taps = audio.filter_bank(rate, 44100)
            self.assertEqual(period_out, {48000: 147, 22050: 2}[rate])
            self.assertEqual(len(taps), period_out)
            self.assertEqual(len(base), period_out)
            for phase in taps:
                self.assertEqual(len(phase), 2 * audio.HALF_WIDTH)
                self.assertEqual(sum(phase), 1.0)               # exact unity gain at DC
                self.assertTrue(all(v * (1 << audio.COEF_BITS) == int(v * (1 << audio.COEF_BITS))
                                    for v in phase))          # on the 2**-32 grid
            # phase 0 sits on an input sample: symmetric, last tap (x = W) is the window's zero
            w = audio.HALF_WIDTH
            p0 = taps[0]
            self.assertEqual(p0[-1], 0.0)
            for k in range(1, w):
                self.assertAlmostEqual(p0[w - 1 + k], p0[w - 1 - k], delta=2.0 ** -32 * 2)

    def test_dc_level_is_kept(self):
        # Interior frames only: outside the file the input counts as silence (zero padding), so
        # the first and last W / ratio frames ramp.
        for rate in (48000, 22050):
            x = [0.5] * 3000
            y = audio.resample(x, rate)
            margin = 2 * audio.HALF_WIDTH
            interior = y[margin:-margin]
            self.assertGreater(len(interior), 2000)
            self.assertLess(max(abs(v - 0.5) for v in interior), 1e-12, rate)
            self.assertTrue(0.4 < y[0] < 0.55, y[0])    # edge: the window centred on frame 0 is half silence

    def test_1khz_sine_keeps_its_level(self):
        tol = 5e-5          # about -86 dB re full scale; the stopband design is about -90 dB
        for rate in (48000, 22050):
            n_in = 6000
            y = audio.resample(sine(1000, rate, n_in, 0.5), rate)
            want = sine(1000, 44100, len(y), 0.5)
            margin = 2 * audio.HALF_WIDTH
            err = max(abs(a - b) for a, b in zip(y[margin:-margin], want[margin:-margin]))
            self.assertLess(err, tol, rate)
            # level (RMS) over exactly 100 cycles (4410 frames) within 0.001 dB of 0.5 / sqrt(2)
            level = 20 * math.log10(rms(y[margin:margin + 4410]) / (0.5 / math.sqrt(2)))
            self.assertLess(abs(level), 0.001, rate)

    def test_passband_edge_and_stopband(self):
        # 48 kHz -> 44.1 kHz: 19 kHz passes (< 0.01 dB), 23 kHz (above the new Nyquist, 22.05 kHz)
        # is removed instead of folding back to 21.1 kHz (> 80 dB down).
        n = 8000
        margin = 2 * audio.HALF_WIDTH
        y = audio.resample(sine(19000, 48000, n, 1.0), 48000)
        self.assertLess(abs(20 * math.log10(rms(y[margin:-margin]) * math.sqrt(2))), 0.01)
        z = audio.resample(sine(23000, 48000, n, 1.0), 48000)
        self.assertLess(max(abs(v) for v in z[margin:-margin]), 1e-4)

    def test_deterministic(self):
        x = sine(440, 48000, 2000, 0.8)
        self.assertEqual(audio.resample(x, 48000), audio.resample(x, 48000))
        audio.filter_bank.cache_clear()
        self.assertEqual(audio.resample(x, 48000), audio.resample(list(x), 48000))

    def test_overshoot_is_clipped_to_full_scale(self):
        # A full-scale square wave overshoots after a band-limiting filter (Gibbs): the float
        # result exceeds 1, and the int16 stage clips it. Nothing leaves the int16 range.
        x = [1.0 if (i // 8) % 2 == 0 else -1.0 for i in range(4000)]
        y = audio.resample(x, 48000)
        self.assertGreater(max(y), 1.0)
        q, clipped = audio.quantise(y)
        self.assertGreater(clipped, 0)
        self.assertEqual((max(q), min(q)), (32767, -32768))


class TestQuantise(unittest.TestCase):
    def test_round_half_to_even(self):
        # x * 32768 is exact in double for these values, so the halves are real ties
        halves = [0.5, 1.5, 2.5, 3.5, -0.5, -1.5, -2.5, -3.5]
        q, clipped = audio.quantise([h / 32768.0 for h in halves])
        self.assertEqual(q, [0, 2, 2, 4, 0, -2, -2, -4])
        self.assertEqual(clipped, 0)

    def test_nearest_otherwise(self):
        q, _ = audio.quantise([0.4 / 32768, 0.6 / 32768, -0.4 / 32768, -0.6 / 32768,
                               100.2 / 32768, 100.8 / 32768])
        self.assertEqual(q, [0, 1, 0, -1, 100, 101])

    def test_clipping_and_scale(self):
        q, clipped = audio.quantise([1.0, -1.0, 1.5, -1.5, 32767.4 / 32768, 32767.5 / 32768,
                                     -32768.0 / 32768])
        # +1.0 would be 32768: clipped to 32767; -1.0 is exactly -32768 (not clipped);
        # 32767.5 ties to even = 32768 -> clipped
        self.assertEqual(q, [32767, -32768, 32767, -32768, 32767, 32767, -32768])
        self.assertEqual(clipped, 4)

    def test_no_dither(self):
        x = [0.123456] * 50
        self.assertEqual(len(set(audio.quantise(x)[0])), 1)


class TestPcmEntry(unittest.TestCase):
    def test_header_roundtrip(self):
        ints = [0, 1, -1, 32767, -32768, 12345]
        blob = audio.build_pcm(ints, 44100, 2, 48000, 2)
        self.assertEqual(len(blob), 16 + 12)
        head, back = audio.parse_pcm(blob)
        self.assertEqual(back, ints)
        self.assertEqual(head, {'rate': 44100, 'frames': 3, 'channels': 2, 'format': 0,
                                'source_channels': 2, 'source_rate': 48000})
        # layout: u32 rate, u32 frames, u8 channels, u8 format, u16 src channels, u32 src rate
        self.assertEqual(blob[:16].hex(), '44ac0000' '03000000' '02' '00' '0200' '80bb0000')
        self.assertEqual(blob[16:20], bytes([0, 0, 1, 0]))        # 0, 1 little endian

    def test_mono_from_stereo_source_is_recorded(self):
        head, _ = audio.parse_pcm(audio.build_pcm([5, 6], 44100, 1, 22050, 2))
        self.assertEqual((head['channels'], head['source_channels'], head['source_rate']),
                         (1, 2, 22050))

    def test_rejects_damage(self):
        blob = audio.build_pcm([1, 2, 3, 4], 44100, 2, 44100, 2)
        for bad in (blob[:10], blob[:-1], blob + b'\0\0', blob[:8] + b'\x03' + blob[9:],
                    blob[:9] + b'\x01' + blob[10:]):
            with self.assertRaises(audio.AudioError):
                audio.parse_pcm(bad)
        with self.assertRaises(audio.AudioError):
            audio.build_pcm([1, 2, 3], 44100, 2, 44100, 2)

    def test_pack_type_value(self):
        self.assertEqual(pack.TYPE_PCM, 2)
        self.assertEqual(pack.TYPE_NAMES[2], 'pcm')
        self.assertEqual(len(set(pack.TYPE_NAMES)), len(pack.TYPE_NAMES))


class TestDecodeAndSplit(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.dir = Path(temp.name)

    def test_decode_native_format(self):
        for rate, ch in ((44100, 1), (48000, 1), (22050, 2), (44100, 2)):
            f = write_ogg(self.dir / f'a{rate}{ch}.ogg', 4000, rate, ch)
            d = audio.decode(f)
            # (tiny files made with ffmpeg's own libvorbis encoder decode to a few hundred
            # frames more or fewer than were encoded; the real game files match their Ogg
            # granule position exactly, see TestRealTree)
            self.assertEqual((d.rate, d.channels), (rate, ch))
            self.assertGreater(d.frames, 3000)
            self.assertEqual(len(d.samples), d.frames * ch)
            # the decoded signal is the encoded sine (lossy codec: same level, not equal)
            want = [v / 32768 for v in sine_frames(4000, ch)]
            self.assertAlmostEqual(rms(d.samples[0:3000 * ch:ch]) / rms(want[0:3000 * ch:ch]),
                                   1.0, delta=0.03)

    def test_five_second_boundary(self):
        # <= 5.0 s of decoded frames is short; one frame more is not (per sample rate)
        for rate, ch in ((44100, 1), (48000, 1), (22050, 2)):
            for delta, short in ((-1, True), (0, True), (1, False)):
                f = write_ogg(self.dir / f'b{rate}_{delta}.ogg', 5 * rate + delta, rate, ch)
                d = audio.decode(f)
                self.assertEqual(d.frames, 5 * rate + delta)
                self.assertEqual(d.short, short, (rate, delta))
                self.assertEqual(d.samples is not None, short)
        # the conversion follows it: pcm at 5.0 s, the original Ogg bytes above
        at = write_ogg(self.dir / 'at.ogg', 5 * 44100)
        over = write_ogg(self.dir / 'over.ogg', 5 * 44100 + 1)
        self.assertEqual(audio.convert_file((str(at), 'x.ogg', ['2d']))[0]['type'], 'pcm')
        e = audio.convert_file((str(over), 'x.ogg', ['2d']))[0]
        self.assertEqual((e['type'], e['data']), ('ogg', over.read_bytes()))

    def test_groups(self):
        class D:
            def __init__(self, frames, rate):
                self.frames, self.rate = frames, rate
            short = property(lambda s: s.frames <= 5 * s.rate)
        self.assertEqual([audio.group_of(D(f, 44100)) for f in (1, 220500, 220501, 882000, 882001)],
                         ['short', 'short', 'medium', 'medium', 'music'])

    def test_convert_stereo_2d_and_3d(self):
        f = write_ogg(self.dir / 's.ogg', 3000, 44100, 2)
        both = audio.convert_file((str(f), 'sfx/s.ogg', ['2d', '3d']))
        self.assertEqual([e['path'] for e in both], ['sfx/s.ogg.2d', 'sfx/s.ogg.3d'])
        two, one = (audio.parse_pcm(e['data']) for e in both)
        self.assertEqual((two[0]['channels'], one[0]['channels']), (2, 1))
        d = audio.decode(f)
        self.assertEqual((one[0]['source_channels'], one[0]['frames']), (2, d.frames))
        # the 3D version is the (L + R) / 2 of the decoded floats, then int16 (no resample)
        mono, _ = audio.quantise(audio.downmix_mono(d.samples))
        self.assertEqual(one[1], mono)
        want2d, _ = audio.quantise(d.samples)
        self.assertEqual(two[1], want2d)

    def test_resampled_entry_has_the_documented_frame_count(self):
        f = write_ogg(self.dir / 'r.ogg', 4800, 48000, 1)
        e = audio.convert_file((str(f), 'r.ogg', ['3d']))[0]
        head, ints = audio.parse_pcm(e['data'])
        n = audio.decode(f).frames
        self.assertEqual((head['rate'], head['frames'], head['source_rate']),
                         (44100, audio.out_frames(n, 48000), 48000))
        self.assertEqual(len(ints), head['frames'])
        self.assertEqual(head['frames'], round(n * 147 / 160))

    def test_deterministic(self):
        f = write_ogg(self.dir / 'd.ogg', 7000, 48000, 2)
        a = audio.convert_file((str(f), 'd.ogg', ['2d', '3d']))
        b = audio.convert_file((str(f), 'd.ogg', ['2d', '3d']))
        self.assertEqual([e['data'] for e in a], [e['data'] for e in b])

    def test_errors_are_loud(self):
        bad = self.dir / 'bad.ogg'
        bad.write_bytes(b'not an ogg file')
        with self.assertRaises(audio.AudioError):
            audio.decode(bad)
        with self.assertRaises(audio.AudioError):
            audio.decode(self.dir / 'missing.ogg')
        # no ffmpeg: a clear message, no fallback (D-015)
        audio.ffmpeg_info.cache_clear()
        with mock.patch.object(shutil, 'which', return_value=None):
            with self.assertRaisesRegex(audio.AudioError, 'ffmpeg not found'):
                audio.ffmpeg_info()
            with self.assertRaisesRegex(audio.AudioError, 'not found'):
                audio.decode(self.dir / 'x.ogg')
        audio.ffmpeg_info.cache_clear()
        info = audio.ffmpeg_info()
        self.assertTrue(info['version'] and info['libavcodec'] != 'unknown')


class TestSoundClassification(unittest.TestCase):
    """sounds.collect on small synthetic games."""

    def game(self, bb, files):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        game = Path(temp.name) / 'game'
        (game / 'source').mkdir(parents=True)
        (game / 'source/game.bb').write_bytes(bb.encode('cp1252').replace(b'\n', b'\r\n'))
        for rel in files:
            p = game / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(b'x')
        return asset_inventory.analyse(game)

    def test_modes_and_dynamic_names(self):
        inv = self.game('''a = LoadSound("SFX\\One.ogg")
For i = 0 To 1 : s(i) = Load3DSound("SFX\\Step"+(i+1)+".ogg") : Next
b = LoadSound("SFX\\Both.ogg") : c = Load3DSound("SFX\\Both.ogg")
x = Load3DSound("SFX\\StepEnding.ogg")
;y = LoadSound("SFX\\Comment.ogg")
''', ['SFX/One.ogg', 'SFX/Step1.ogg', 'SFX/Step2.ogg', 'SFX/StepEnding.ogg', 'SFX/Both.ogg',
      'SFX/Comment.ogg'])
        got = {f: sorted({u.mode for u in v}) for f, v in sounds.collect(inv).items()}
        # the glob SFX/Step*.ogg also matches StepEnding.ogg, but "Step"+(i+1) means digits only
        self.assertEqual(got, {'SFX/One.ogg': ['2d'], 'SFX/Step1.ogg': ['3d'],
                               'SFX/Step2.ogg': ['3d'], 'SFX/StepEnding.ogg': ['3d'],
                               'SFX/Both.ogg': ['2d', '3d']})
        self.assertEqual(sounds.collect(inv)['SFX/Step1.ogg'][0].where, 'game.bb:2 Load3DSound')

    def test_unknown_ways_to_reach_a_sound_stop_the_build(self):
        inv = self.game('f = ReadFile("SFX\\A.ogg")\n', ['SFX/A.ogg'])
        with self.assertRaisesRegex(ValueError, 'not LoadSound or Load3DSound'):
            sounds.collect(inv)
        inv = self.game('a = LoadSound("SFX\\Step"+name$+".ogg")\n', ['SFX/Step1.ogg'])
        with self.assertRaisesRegex(ValueError, 'cannot tell'):
            sounds.collect(inv)

    def test_pipeline_rejects_a_shipped_sound_without_a_load_site(self):
        # The glob Step*.ogg marks StepEnding.ogg as used, but "Step"+i means digits only, so no
        # load site reaches it: the build stops instead of guessing a mode.
        with tempfile.TemporaryDirectory() as t:
            game, overlay = make_game(t, with_overlay=False)
            bb = game / 'source/game.bb'
            bb.write_bytes(bb.read_bytes() + b'z = LoadSound("SFX\\Zed"+i+".ogg")\r\n')
            (game / 'SFX/Zed1.ogg').write_bytes(ogg_bytes(500))
            (game / 'SFX/ZedEnding.ogg').write_bytes(ogg_bytes(500))
            with self.assertRaisesRegex(ValueError, 'ZedEnding.ogg: shipped sound'):
                cli.build(game, overlay, Path(t) / 'o')

    def test_command_line_stops_with_a_message_without_ffmpeg(self):
        with tempfile.TemporaryDirectory() as t:
            game, overlay = make_game(t, with_overlay=False)
            audio.ffmpeg_info.cache_clear()
            err = io.StringIO()
            with mock.patch.object(shutil, 'which', return_value=None), \
                    mock.patch('sys.stderr', err):
                code = cli.main(['build', '--game', str(game), '--overlay', str(overlay),
                                 '--out', str(Path(t) / 'o')])
            audio.ffmpeg_info.cache_clear()
            self.assertEqual(code, 1)
            self.assertIn('[ERROR] audio: ffmpeg not found', err.getvalue())
            self.assertFalse((Path(t) / 'o/manifest.json').exists())

    def test_bad_ogg_stops_the_build(self):
        with tempfile.TemporaryDirectory() as t:
            game, overlay = make_game(t, with_overlay=False)
            (game / 'SFX/Button.ogg').write_bytes(b'OggS-not-vorbis')
            with self.assertRaises(audio.AudioError):
                cli.build(game, overlay, Path(t) / 'o')


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealTree(unittest.TestCase):
    """Converts every shipped sound once (about 10 s on 4 cores) and checks the results."""

    @classmethod
    def setUpClass(cls):
        cls.rows = audio_report.measure_all(min(4, os.cpu_count() or 1))
        print('\n' + audio_report.format_report(cls.rows), file=sys.stderr)
        cls.items, cls.report = plan.build_plan()

    def test_every_shipped_sound_has_a_load_site(self):
        ogg = [i for i in self.items if i.path.endswith('.ogg')]
        for it in ogg:
            self.assertIn(it.original, self.report['sound_uses'], it.original)
        self.assertEqual(len(self.report['sound_uses']), 110)
        both = sorted(f for f, v in self.report['sound_uses'].items()
                      if len({u.mode for u in v}) > 1)
        self.assertEqual(both, ['SFX/Monsters/dontlook.ogg', 'SFX/Monsters/dontlook_reverb.ogg'])
        # glob over-match: radioEnding / radioMusic are not loaded by radio"+(i+1)+".ogg"
        self.assertEqual({u.mode for u in self.report['sound_uses']['SFX/Radio/radioMusic.ogg']},
                         {'3d'})
        self.assertEqual({u.mode for u in self.report['sound_uses']['SFX/Radio/radioEnding.ogg']},
                         {'2d'})

    def test_decoded_length_is_the_ogg_length(self):
        # The 5 s rule counts ffmpeg's decoded frames. For every shipped file that equals the
        # final granule position stored in the Ogg stream (the length the encoder wrote), and the
        # first granule is 0, so ffmpeg trims nothing at either end.
        for it in self.items:
            if it.path.endswith('.ogg'):
                first, last = ogg_granules(it.source)
                self.assertEqual(first, 0, it.source)
                self.assertEqual(audio.decode(it.source).frames, last, it.source)

    def test_missing_sounds_stay_missing(self):
        names = {it.path for it in self.items}
        self.assertFalse({'sfx/monsters/act_radio6.ogg', 'sfx/events/transision.ogg'} & names)
        self.assertFalse(any('act_radio6' in u or 'transision' in u
                             for u in self.report['sound_uses']))

    def test_split_and_counts(self):
        self.assertEqual(len(self.rows), 57)                   # pcm entries over all packs
        # every pcm entry is at most 5.0 s of decoded frames, resampled to 44.1 kHz
        for r in self.rows:
            self.assertLessEqual(r['frames'], 5 * 44100 + 1, r['path'])
        resampled = [r for r in self.rows if r['source_rate'] != 44100]
        self.assertEqual(len(resampled), 21)                   # 20 mono 48 kHz + 1 stereo 48 kHz
        self.assertEqual(sum(1 for r in self.rows if r['use'] == '3d'), 33)
        for r in self.rows:
            want_channels = 1 if r['use'] == '3d' else r['source_channels']
            self.assertEqual(r['channels'], want_channels, r['path'])
            if r['source_rate'] == 48000:
                self.assertAlmostEqual(r['frames'], r['ffmpeg_frames'], delta=1, msg=r['path'])

    def test_snr_against_ffmpeg(self):
        worst, median, mean = audio_report.summarize(self.rows)
        self.assertGreater(median, 65.0)
        self.assertGreater(worst[0][0], 55.0)
        for r in self.rows:
            if r['source_rate'] == 44100:
                self.assertEqual(r['frames'], r['ffmpeg_frames'], r['path'])
            # never more than 4 dB below the int16 limit of that sound
            self.assertGreater(r['snr_db'], min(r['limit_db'], 200.0) - 4.0, r['path'])

    def test_unprocessed_entry_is_plain_int16_of_the_decode(self):
        src = plan.GAME_DIR / 'SFX/Button.ogg'
        d = audio.decode(src)
        want, _ = audio.quantise(d.samples)
        e = audio.convert_file((str(src), 'sfx/button.ogg', ['2d']))[0]
        self.assertEqual(audio.parse_pcm(e['data'])[1], want)


if __name__ == '__main__':
    unittest.main()
