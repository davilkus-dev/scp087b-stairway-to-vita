"""Streamed sounds made for the port (M7, D-159): the main menu's music.

A stream is an Ogg Vorbis file stored UNCHANGED as a ``raw`` pack entry named ``<path>.stream`` in the menu pack. It is not a
``pcm`` / ``ogg`` sound entry on purpose: the sound loader reads every sound entry of the packs into RAM at the first Play
(engine/audio/sound_bank.h), and a stream must not be in RAM. The engine reads it itself, a few KiB at a time, while it plays
(engine/audio/music_stream.h). The pipeline checks that the file is Ogg Vorbis at the mixer's 44.1 kHz with one or two channels
(no resampling at run time) and records its length in the manifest.

The main menu's track (assets/music/README.md) is already cut to where its music begins (38.0 s of the maintainer's file, Vorbis
packets copied, no re-encoding); it is packed as it is. The build checks its last page's granule position (the length that
stb_vorbis, and so SoLoud's WavStream, will play) against the samples ffmpeg decodes: SoLoud 111 ends a streamed Ogg only once it has
played that length, so the file must hold at least that many.
"""
import struct
from collections import namedtuple
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PortStream = namedtuple('PortStream', 'source what')


# entry name -> how it is made; ``source`` is relative to the repository root
PORT_STREAMS = {
    'music/menu_endless_staircase.ogg.stream': PortStream(
        source='assets/music/menu_endless_staircase.ogg',
        what='port: music of the main menu and the ending-2 credits, Glenn Leroi "SCP-087-B song (Endless Staircase) (extended '
             'version)" from 38.0 s, CC BY-SA 3.0 (M7, D-159)'),
}

MIXER_RATE = 44100


def last_granule(data):
    """Granule position of the last Ogg page of ``data`` (the stream's length in samples as stb_vorbis reads it)."""
    i, last = 0, None
    while i < len(data):
        if data[i:i + 4] != b'OggS':
            raise ValueError(f'not an Ogg page at byte {i}')
        last = struct.unpack_from('<q', data, i + 6)[0]
        nseg = data[i + 26]
        i += 27 + nseg + sum(data[i + 27:i + 27 + nseg])
    return last


def check(source):
    """(sample rate, channels, frames) of a stream source; raises audio.AudioError if it cannot be streamed as it is."""
    from . import audio
    codec, rate, channels = audio.probe(source)
    if codec != 'vorbis' or rate != MIXER_RATE or channels not in (1, 2):
        raise audio.AudioError(f'{source}: a stream must be Ogg Vorbis at {MIXER_RATE} Hz, 1 or 2 channels '
                               f'(found {codec}, {rate} Hz, {channels} channels)')
    frames = audio.decode(source).frames
    return rate, channels, frames


def build(key):
    """(bytes, sample rate, channels, frames) of the stream entry ``key``: the source file, unchanged."""
    from . import audio
    source = ROOT / PORT_STREAMS[key].source
    rate, channels, frames = check(source)
    data = source.read_bytes()
    length = last_granule(data)
    # stb_vorbis plays exactly `length` samples (it trims the start by the first audio page's granule position, which ffmpeg's
    # decoder does not: a cut file decodes a few thousand samples longer there). The stream must hold at least that many samples, or
    # SoLoud 111's WavStream would wait for samples that never come.
    if not 0 <= frames - length < rate:
        raise audio.AudioError(f'{source}: last granule {length} does not fit the {frames} decoded frames')
    return data, rate, channels, length
