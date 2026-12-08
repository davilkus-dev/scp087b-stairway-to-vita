"""Streamed sounds made for the port (M7, D-159): the main menu's music.

A stream is an Ogg Vorbis file stored UNCHANGED as a ``raw`` pack entry named ``<path>.stream`` in the menu pack. It is not a
``pcm`` / ``ogg`` sound entry on purpose: the sound loader reads every sound entry of the packs into RAM at the first Play
(engine/audio/sound_bank.h), and a stream must not be in RAM. The engine reads it itself, a few KiB at a time, while it plays
(engine/audio/music_stream.h). The pipeline checks that the file is Ogg Vorbis at the mixer's 44.1 kHz with one or two channels
(no resampling at run time) and records its length in the manifest.
"""
from collections import namedtuple
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PortStream = namedtuple('PortStream', 'source what')

# entry name -> how it is made; ``source`` is relative to the repository root
PORT_STREAMS = {
    'music/menu_endless_staircase.ogg.stream': PortStream(
        source='assets/music/menu_endless_staircase.ogg',
        what='port: main menu music, Glenn Leroi "SCP-087-B song (Endless Staircase) (extended version)", CC BY-SA 3.0 (M7, D-159)'),
}

MIXER_RATE = 44100


def check(source):
    """(sample rate, channels, frames) of a stream source; raises audio.AudioError if it cannot be streamed as it is."""
    from . import audio
    codec, rate, channels = audio.probe(source)
    if codec != 'vorbis' or rate != MIXER_RATE or channels not in (1, 2):
        raise audio.AudioError(f'{source}: a stream must be Ogg Vorbis at {MIXER_RATE} Hz, 1 or 2 channels '
                               f'(found {codec}, {rate} Hz, {channels} channels)')
    frames = audio.decode(source).frames
    return rate, channels, frames
