"""D-187: a slow or failing memory card never reaches SoLoud's mixer thread (nor the audio control thread).

The REAL mixer_soloud.cpp and stream_cache.cpp over a fake SoLoud and a fake card (tests/mixer_host.py). In every
scenario: no card access on the mixer or control thread, the decoder is never given a short or wrong read, and, where
the card is out for no longer than what is read ahead, not one buffer of silence. Nothing here ran on a Vita.
"""
import re
import unittest

import mixer_host
from assets import music_streams, paths


@unittest.skipIf(mixer_host.CXX is None, 'no host C++ compiler')
class TestStreams(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.harness = mixer_host.Harness()

    @classmethod
    def tearDownClass(cls):
        cls.harness.close()

    def test_menu_music_over_a_3_s_stall(self):
        self.harness.run('menu_stall')

    def test_a_3_s_stall_at_any_moment(self):
        self.harness.run('every_stall_point')

    def test_a_longer_stall_is_silence_then_a_fade_back_in(self):
        self.harness.run('long_stall')

    def test_a_card_that_is_gone_ends_no_voice(self):
        self.harness.run('card_gone')

    def test_one_failure_at_any_read(self):
        self.harness.run('every_failure_point')

    def test_streamed_sounds_start_while_the_card_stands(self):
        self.harness.run('start_during_stall')

    def test_the_menu_crossfade_over_a_stall(self):
        self.harness.run('crossfade_stall')

    def test_a_stall_across_a_loop_point(self):
        self.harness.run('loop_stall')

    def test_quick_trips_in_a_row(self):
        self.harness.run('quick_trips')

    def test_waking_with_a_card_that_answers_after_2_to_5_s(self):
        self.harness.run('wake')

    def test_lanes_are_reused(self):
        self.harness.run('stop_and_replay')


def header_end(data):
    """The file offset just behind the page that ends the third Vorbis header: where the audio pages begin."""
    at = packets = 0
    while packets < 3:
        assert data[at:at + 4] == b'OggS', at
        table = data[at + 27:at + 27 + data[at + 26]]
        packets += sum(1 for lace in table if lace < 255)
        at += 27 + len(table) + sum(table)
    return at


class TestRealStreams(unittest.TestCase):
    def test_a_voice_of_every_streamed_file_starts_from_the_head_in_ram(self):
        # stb_vorbis parses these headers for every voice: they, and the first seconds, must lie in kStreamHeadBytes
        cpp = (mixer_host.ROOT / 'src/engine/audio/stream_cache.h').read_text()
        head = int(re.search(r'kStreamHeadBytes = (\d+) \* 1024', cpp).group(1)) * 1024
        game = mixer_host.ROOT / 'reference/original/scp087b-ee-v4.1'
        found = {paths.normalise(f.relative_to(game).as_posix()): f for f in (game / 'SFX').rglob('*.ogg')}
        files = [found[key] for key in music_streams.STREAMED_MUSIC]
        files.append(mixer_host.ROOT / 'assets/music/menu_endless_staircase.ogg')
        for f in files:
            self.assertLess(header_end(f.read_bytes()), head // 2, f.name)


if __name__ == '__main__':
    unittest.main()
