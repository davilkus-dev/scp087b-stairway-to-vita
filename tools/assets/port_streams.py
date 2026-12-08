"""Streamed sounds made for the port (M7, D-159): the main menu's music.

A stream is an Ogg Vorbis file stored UNCHANGED as a ``raw`` pack entry named ``<path>.stream`` in the menu pack. It is not a
``pcm`` / ``ogg`` sound entry on purpose: the sound loader reads every sound entry of the packs into RAM at the first Play
(engine/audio/sound_bank.h), and a stream must not be in RAM. The engine reads it itself, a few KiB at a time, while it plays
(engine/audio/music_stream.h). The pipeline checks that the file is Ogg Vorbis at the mixer's 44.1 kHz with one or two channels
(no resampling at run time) and records its length in the manifest.

A stream may also START LATER in its source (``start`` seconds): the main menu's first pass begins where the music itself begins
(MENU_MUSIC_START_SECONDS). SoLoud 111's WavStream cannot seek a streamed Ogg without decoding everything before the point under the
mixer's lock, and it ends or loops only when it has played the stream's length (taken from the last page's granule position), so the
start cannot be faked inside the engine's file either. Instead ffmpeg copies the Vorbis packets from ``start`` on into a second,
complete Ogg file (``-c:a copy``: no re-encoding, the same audio bits; the granule positions are rebased by ffmpeg so the decoder
trims to the exact sample). The build checks that its last granule position is the source's minus ``start`` (to one sample): that
is the length the engine's decoder will play.
"""
import struct
import tempfile
from collections import namedtuple
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PortStream = namedtuple('PortStream', 'source what start')

# M7 (D-159): where the music of the main menu's track begins. Measured on the file (owner/maintainer, 2026-12-08, EBU R128): the first
# ~38 s are a quiet hum, short-term loudness about -25 LUFS from 0 to 38 s; it rises at 38.5 s (-19.6 LUFS momentary), -20 at 40 s,
# -16 at 46 s, about -13 LUFS from 56 s on. The menu's first pass starts here; every later pass loops from 0:00.
MENU_MUSIC_START_SECONDS = 38.0

# entry name -> how it is made; ``source`` is relative to the repository root
PORT_STREAMS = {
    'music/menu_endless_staircase.ogg.stream': PortStream(
        source='assets/music/menu_endless_staircase.ogg',
        what='port: main menu music, Glenn Leroi "SCP-087-B song (Endless Staircase) (extended version)", CC BY-SA 3.0 (M7, D-159)',
        start=None),
    'music/menu_endless_staircase_from38.ogg.stream': PortStream(
        source='assets/music/menu_endless_staircase.ogg',
        what='port: the same track from 38.0 s (the main menu\'s first pass), Vorbis packets copied by ffmpeg (M7, D-159)',
        start=MENU_MUSIC_START_SECONDS),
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
    """(bytes, sample rate, channels, frames) of the stream entry ``key``."""
    from . import audio
    spec = PORT_STREAMS[key]
    source = ROOT / spec.source
    rate, channels, frames = check(source)
    if spec.start is None:
        data = source.read_bytes()
        if last_granule(data) != frames:
            raise audio.AudioError(f'{source}: last granule {last_granule(data)} != {frames} decoded frames')
        return data, rate, channels, frames
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / 'cut.ogg'
        audio._run([audio._tool('ffmpeg'), '-v', 'error', '-y', '-ss', f'{spec.start:.3f}', '-i', str(source), '-c:a', 'copy',
                    '-map_metadata', '-1', '-fflags', '+bitexact', str(out)], f'cut {source} at {spec.start} s')
        data = out.read_bytes()
    want = frames - round(spec.start * rate)
    got = last_granule(data)
    if abs(got - want) > 1:
        raise audio.AudioError(f'{key}: the cut is {got} samples long, wanted {want} (the source minus {spec.start} s)')
    return data, rate, channels, got
