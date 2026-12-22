"""D-176: the game's long music streams from the pack (TODO post-port D1).

The pipeline half (tools/assets/music_streams.py: which sounds, the build-time checks, the ``ogg_stream`` entry type) is tested on
host data; the engine half (loader, bank, mixer lanes) is C++ that never runs on a host (no PC build, D-110), so its rules are pinned by
text checks of the source, like tests/test_loader_74.py. Nothing here ran on a Vita.
"""
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import asset_inventory  # noqa: E402
from assets import audio, music_streams, pack, paths, sounds  # noqa: E402
from audio_fixtures import write_ogg  # noqa: E402

SRC = ROOT / 'src'
HAVE_FFMPEG = shutil.which('ffmpeg') is not None and shutil.which('ffprobe') is not None


def text(rel):
    return (SRC / rel).read_text()


def function_body(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 0
    for i in range(brace, len(source)):
        depth += source[i] == '{'
        depth -= source[i] == '}'
        if depth == 0:
            return source[brace:i + 1]
    raise AssertionError(signature)


class TestSelection(unittest.TestCase):
    def test_names_are_normalised_and_unique(self):
        music_streams.check_names()
        self.assertEqual(len(music_streams.STREAMED_MUSIC), 10)

    def test_entry_type_is_new_and_never_reused(self):
        self.assertEqual(pack.TYPE_OGG_STREAM, 6)
        self.assertEqual(pack.TYPE_NAMES[6], 'ogg_stream')
        self.assertEqual(len(set(pack.TYPE_NAMES)), len(pack.TYPE_NAMES))

    def test_every_streamed_sound_is_a_2d_sound_of_game_pack_in_the_original(self):
        found = sounds.collect(asset_inventory.analyse(asset_inventory.DEFAULT_GAME))
        by_path = {paths.normalise(f): (f, {u.mode for u in uses}) for f, uses in found.items()}
        for key in music_streams.STREAMED_MUSIC:
            self.assertIn(key, by_path, key)
            self.assertEqual(by_path[key][1], {'2d'}, key)

    def test_streamed_sounds_have_no_russian_overlay(self):
        # a language pack is swapped in place at a language change (SoundBank::Reload): it holds no stream
        overlay = Path(asset_inventory.DEFAULT_GAME).parent / 'scp087b-ee-v4.1-ru-overlay'
        if not overlay.is_dir():
            self.skipTest('no overlay')
        shipped = {paths.normalise(p.relative_to(overlay).as_posix()) for p in overlay.rglob('*.ogg')}
        self.assertEqual(shipped & set(music_streams.STREAMED_MUSIC), set())


@unittest.skipUnless(HAVE_FFMPEG, 'needs ffmpeg')
class TestConversion(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.dir = Path(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_streamed_sound_keeps_the_original_bytes(self):
        f = write_ogg(self.dir / 'm.ogg', 25 * 44100, 44100, 2)
        music_streams.STREAMED_MUSIC['sfx/test/m.ogg'] = ('test', 'test')
        try:
            e = audio.convert_file((str(f), 'sfx/test/m.ogg', ['2d'], 'game'))[0]
        finally:
            del music_streams.STREAMED_MUSIC['sfx/test/m.ogg']
        self.assertEqual((e['type'], e['path'], e['data']), ('ogg_stream', 'sfx/test/m.ogg.2d', f.read_bytes()))
        self.assertEqual((e['sample_rate'], e['channels']), (44100, 2))

    def test_a_sound_that_is_not_listed_stays_ogg(self):
        f = write_ogg(self.dir / 'o.ogg', 25 * 44100, 44100, 2)
        e = audio.convert_file((str(f), 'sfx/test/o.ogg', ['2d'], 'game'))[0]
        self.assertEqual(e['type'], 'ogg')

    def test_refusals_stop_the_build(self):
        music_streams.STREAMED_MUSIC['sfx/test/r.ogg'] = ('test', 'test')
        try:
            ok = write_ogg(self.dir / 'r.ogg', 25 * 44100, 44100, 2)
            short = write_ogg(self.dir / 'short.ogg', 10 * 44100, 44100, 2)
            other_rate = write_ogg(self.dir / 'rate.ogg', 25 * 22050, 22050, 2)
            for source, modes, pack_name, why in ((ok, ['3d'], 'game', 'LoadSound only'),
                                                  (ok, ['2d', '3d'], 'game', 'LoadSound only'),
                                                  (ok, ['2d'], 'en', 'game.pak'),
                                                  (short, ['2d'], 'game', 'shorter'),
                                                  (other_rate, ['2d'], 'game', '44.1 kHz')):
                with self.assertRaisesRegex(audio.AudioError, why):
                    audio.convert_file((str(source), 'sfx/test/r.ogg', modes, pack_name))
        finally:
            del music_streams.STREAMED_MUSIC['sfx/test/r.ogg']

    def test_pack_round_trip_of_the_new_type(self):
        out = self.dir / 'p.pak'
        pack.write_pack(out, 'game', [('a.ogg.2d', pack.TYPE_OGG_STREAM, b'OggS' * 100, 400, 44100, 2),
                                      ('b.ogg.2d', pack.TYPE_OGG, b'OggS', 4, 4, 44100)])
        name, entries = pack.read_pack(out)
        got = {e['path']: (e['type'], e['meta0'], e['meta1'], e['size']) for e in entries}
        self.assertEqual(got['a.ogg.2d'], (6, 44100, 2, 400))
        self.assertEqual(got['b.ogg.2d'][0], 3)


class TestEngineRules(unittest.TestCase):
    """The C++ rules of D-176, pinned by text (the code is never run on a host)."""

    def test_loader_reads_nothing_of_a_streamed_entry(self):
        header, cpp = text('engine/assets/pack_loader.h'), text('engine/assets/pack_loader.cpp')
        self.assertIn('kSoundTypes = TypeBit(2) | TypeBit(3) | TypeBit(kTypeOggStream)', header)
        self.assertIn('kTypeOggStream = 6', header)
        run = function_body(cpp, 'void PackLoader::Run()')
        branch = run[run.index('entry.type == kTypeOggStream'):]
        stream_branch = branch[:branch.index('} else {')]
        self.assertNotIn('ReadEntry', stream_branch)           # no read
        self.assertNotIn('new (std::nothrow)', stream_branch)  # no storage
        self.assertNotIn('blob.reset', stream_branch)
        # an empty blob goes to the bank: declared empty before the branch, handed on after it
        self.assertLess(run.index('std::unique_ptr<std::uint8_t[]> blob;'), run.index('entry.type == kTypeOggStream'))
        self.assertIn('NextSlot(index).blob = std::move(blob);', branch)
        self.assertIn('kTypeSlots', cpp)

    def test_resource_set_counts_no_stream_bytes_as_sound_bytes(self):
        cpp = text('engine/render/resource_set.cpp')
        self.assertIn('type != assets::kTypeOggStream', cpp)
        self.assertIn('streamed ogg sounds (nothing read)', cpp)

    def test_bank_accepts_streams_only_where_the_engine_can_serve_them(self):
        cpp = text('engine/audio/sound_bank.cpp')
        add = function_body(cpp, 'bool SoundBank::Add(')
        self.assertIn('is3d || StreamPackPath(packIndex) == nullptr || blob != nullptr', add)
        self.assertIn('data.stream = true', add)
        self.assertIn('sourceInfo.rate != e->meta0 || sourceInfo.channels != e->meta1', add)
        self.assertRegex(cpp, r'StreamPackPath\(unsigned packIndex\)[^}]*menu\.pak[^}]*game\.pak')
        # the language reload never touches a stream: it only replaces pcm and ogg entries
        reload_body = function_body(cpp, 'bool SoundBank::Reload(')
        self.assertNotIn('kEntryOggStream', reload_body)
        end = function_body(cpp, 'bool SoundBank::End(')
        self.assertIn('streamed=%u', end)

    def test_mixer_gives_each_simultaneous_voice_its_own_file(self):
        mixer = text('engine/audio/mixer_soloud.cpp')
        header = text('engine/audio/mixer.h')
        self.assertIn('struct StreamLane', mixer)
        self.assertIn('kMaxLanesPerSource', header)
        play = function_body(mixer, 'Voice Mixer::Play(')
        # an idle lane is one whose last voice is no longer valid; a new lane only when none is idle; refused at the cap
        self.assertIn('candidate->voice == 0 || !d.soloud.isValidVoiceHandle(candidate->voice)', play)
        self.assertIn('entry.lanes.size() >= kMaxLanesPerSource', play)
        self.assertIn('AddLane(', play)
        self.assertIn('lane->wav->setLooping(entry.loop)', play)
        loop = function_body(mixer, 'void Mixer::LoopSource(')
        self.assertIn('s.loop = true', loop)
        self.assertIn('lane->wav->setLooping(true)', loop)
        voice_loop = function_body(mixer, 'void Mixer::LoopVoice(')
        self.assertIn('s.streamed', voice_loop)
        replace = function_body(mixer, 'bool Mixer::ReplaceSource(')
        self.assertIn('a streamed sound cannot be replaced', replace)

    def test_stream_files_check_the_entry_type(self):
        mixer = text('engine/audio/mixer_soloud.cpp')
        self.assertIn('e->type != type_', text('engine/audio/stream_cache.cpp'))
        self.assertIn('sound.packPath, sound.packId, sound.entryName, 6,', mixer)
        self.assertIn('packPath, packId, entryName, 0, nullptr, error)', mixer)   # the menu track is still a raw entry

    def test_logs_that_show_the_saving(self):
        self.assertIn('AUDIO: game streams (%s)', text('engine/audio/audio.cpp'))
        self.assertIn('DescribeGameStreams(line, sizeof line, "run ended, back in the main menu")', text('app/app_flow.cpp'))
        self.assertIn('DescribeGameStreams(line, sizeof line, "quit")', text('main.cpp'))

    def test_streamed_voices_keep_every_channel_semantic(self):
        # the engine's channel code never looks at how a sound is stored: Play / Stop / volume / loop go through the same mixer calls
        audio_cpp = text('engine/audio/audio.cpp')
        self.assertNotIn('info->stream', audio_cpp)
        self.assertNotIn('.stream', re.sub(r'GameStreams|DescribeGameStreams|g\.', '', audio_cpp))


if __name__ == '__main__':
    unittest.main()
