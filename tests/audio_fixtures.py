"""Small real Ogg Vorbis files for the tests, made with ffmpeg's libvorbis encoder.

The pipeline only accepts real Ogg Vorbis (it decodes them), so the synthetic games in the tests
need real files. They are generated once per process into a temporary directory; the content is a
deterministic sine (a different pitch and level per channel).
"""
import atexit
import math
import shutil
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

_dir = None
_cache = {}


def _tmp():
    global _dir
    if _dir is None:
        _dir = Path(tempfile.mkdtemp(prefix='ogg_fixtures_'))
        atexit.register(shutil.rmtree, _dir, True)
    return _dir


def sine_frames(frames, channels, amplitude=8000):
    """Interleaved int16 values of the fixture signal."""
    out = []
    for i in range(frames):
        for c in range(channels):
            out.append(int(amplitude / (c + 1) * math.sin(i * (0.05 + 0.03 * c))))
    return out


def ogg_bytes(frames, rate=44100, channels=1, amplitude=8000):
    """An Ogg Vorbis file that decodes to exactly ``frames`` frames."""
    key = (frames, rate, channels, amplitude)
    if key not in _cache:
        d = _tmp()
        name = f'{frames}_{rate}_{channels}_{amplitude}'
        wav, ogg = d / f'{name}.wav', d / f'{name}.ogg'
        with wave.open(str(wav), 'wb') as f:
            f.setnchannels(channels)
            f.setsampwidth(2)
            f.setframerate(rate)
            f.writeframes(b''.join(struct.pack('<h', v)
                                   for v in sine_frames(frames, channels, amplitude)))
        subprocess.run(['ffmpeg', '-y', '-nostdin', '-loglevel', 'error', '-i', str(wav),
                        '-c:a', 'libvorbis', '-q:a', '3', str(ogg)], check=True)
        _cache[key] = ogg.read_bytes()
    return _cache[key]


def write_ogg(path, frames, rate=44100, channels=1, amplitude=8000):
    path = Path(path)
    path.write_bytes(ogg_bytes(frames, rate, channels, amplitude))
    return path
