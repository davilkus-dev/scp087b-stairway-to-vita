#!/usr/bin/env python3
"""Make assets/sfx/radio_music.ogg, the port's song of the broken-room radio (D-190).

It replaces the original's SFX/Radio/radioMusic.ogg (a commercial song under radio static). NOTHING here reads the original file: the
numbers below were measured on it (lengths, levels, a coarse frequency curve; docs/DECISIONS.md D-190) and the static is generated.

Music: "Your Call" by Kevin MacLeod (incompetech.com), ISRC USUAN1500010, CC BY 4.0. The MP3 is not in the repository; download it from
    https://incompetech.com/music/royalty-free/mp3-royaltyfree/Your%20Call.mp3
Usage:  python3 tools/make_radio_song.py "Your Call.mp3" [output.ogg]
The same MP3 and the same ffmpeg build give the same bytes. Python standard library and ffmpeg only.
"""
import array
import hashlib
import random
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'assets/sfx/radio_music.ogg'
MUSIC_SHA256 = '0dd7f6592a0e66a234f9a2c0afc0ff5583e200bcb9aa2950e7b5bc4066a04041'

RATE = 22050
FRAMES = 5514044                 # 250.070 s, the original's length
MUSIC_START = 17.36              # the static stops and the song starts
STATIC_FADE = 0.12               # the first static dies away under the song's first notes
MUSIC_FADE = (241.9, 0.25)       # start, length: only the track's own last tail is left there
BURST = (242.23, 242.77)         # a loud noise burst after the song ...
BURST_TAIL_END = 243.51          # ... with a decaying tail until the static is back
STATIC_END = 249.79              # the static stops; the rest is almost silent
BURST_TAIL_DB = (-15.0, -32.5)   # the tail, relative to the burst
REST_DB = -33.0                  # the end, relative to the static
SIDE_DB = -5.8                   # difference channel of the static, relative to the sum (Vorbis takes some of it away) ...
BURST_SIDE_DB = -20.0            # ... the burst is almost mono

STATIC_DB = -27.7               # white noise level before the band filter
BURST_DB = -11.4
MUSIC_DB = 4.7
MUSIC_RATE = 43990               # the 44.1 kHz track played 0.25 % slower (4 cents), so that it ends where the original's song did
MUSIC_LOW_CUT = 260              # Hz; the track has much more bass than the original's song had
# An evenly loud song with rounded peaks: a slow compressor, then soft clipping (tanh). Both come before the band filter.
COMPRESSOR = 'acompressor=threshold=-32dB:ratio=2.2:attack=30:release=600:makeup=2'
CLIP = 0.27

# The radio's band: (Hz, dB). 300 to 3400 Hz, steep on both sides.
RADIO_BAND = ((0, -70), (100, -36), (150, -22), (200, -13), (250, -7), (300, -4), (400, -2.3), (600, -0.8), (900, 0), (2600, 0),
              (3000, -1.2), (3400, -2.5), (3800, -4.3), (4200, -8.8), (4600, -14.3), (5000, -21), (5500, -30), (6000, -38), (6400, -44),
              (7000, -60), (11025, -80))
# The burst is brighter and has its weight between 300 and 1000 Hz.
BURST_BAND = ((0, -60), (100, -27), (150, -19), (200, -8), (300, 0), (450, 0), (600, -4.5), (1000, -3.5), (1500, -8), (2500, -10),
              (3400, -14.5), (4200, -19.5), (5000, -26), (6000, -32), (7000, -38), (8000, -43), (9000, -46), (11025, -55))


def gain(db):
    return 10.0 ** (db / 20.0)


def static_gain(t):
    """Level of the static at ``t`` seconds (1 = full)."""
    if t < MUSIC_START:
        return 1.0
    if t < MUSIC_START + STATIC_FADE:
        return 1.0 - (t - MUSIC_START) / STATIC_FADE
    if t < BURST_TAIL_END:
        return 0.0
    return 1.0 if t < STATIC_END else gain(REST_DB)


def burst_gain(t):
    if t < BURST[0] or t >= BURST_TAIL_END:
        return 0.0
    if t < BURST[1]:
        return 1.0
    a, b = BURST_TAIL_DB
    return gain(a + (b - a) * (t - BURST[1]) / (BURST_TAIL_END - BURST[1]))


def noise(path, level, side_level, envelope, seed):
    """Stereo white noise (a common part and a weaker difference) under ``envelope``, as raw 32-bit float."""
    rng = random.Random(seed)
    level, side = gain(level), gain(side_level)
    out = array.array('f', bytes(8 * FRAMES))
    for i in range(FRAMES):
        g = envelope(i / RATE)
        if g:
            m, s = rng.gauss(0.0, level) * g, rng.gauss(0.0, level * side) * g
            out[2 * i], out[2 * i + 1] = m + s, m - s
    if sys.byteorder == 'big':
        out.byteswap()
    path.write_bytes(out.tobytes())


def equaliser(curve):
    entries = ';'.join(f'entry({f},{db})' for f, db in curve)
    return f"firequalizer=gain_entry='{entries}':delay=0.05:zero_phase=on"


def build(music, output):
    digest = hashlib.sha256(Path(music).read_bytes()).hexdigest()
    if digest != MUSIC_SHA256:
        raise SystemExit(f'{music}: SHA-256 {digest}, expected {MUSIC_SHA256}')
    fade, length = MUSIC_FADE
    graph = (
        f'[0:a]asetrate={MUSIC_RATE},aresample={RATE},highpass=f={MUSIC_LOW_CUT},{COMPRESSOR},volume={MUSIC_DB}dB,asoftclip=type=tanh:threshold={CLIP},{equaliser(RADIO_BAND)},'
        f'adelay={round(MUSIC_START * 1000)}:all=1,afade=t=out:st={fade}:d={length},apad=whole_len={FRAMES}[music];'
        f'[1:a]{equaliser(RADIO_BAND)}[static];[2:a]{equaliser(BURST_BAND)}[burst];'
        f'[music][static][burst]amix=inputs=3:normalize=0,atrim=end_sample={FRAMES},asetpts=N/SR/TB[out]')
    with tempfile.TemporaryDirectory() as tmp:
        static, burst = Path(tmp, 'static.f32'), Path(tmp, 'burst.f32')
        noise(static, STATIC_DB, SIDE_DB, static_gain, 'static')
        noise(burst, BURST_DB, BURST_SIDE_DB, burst_gain, 'burst')
        raw = ['-f', 'f32le', '-ar', str(RATE), '-ac', '2', '-i']
        subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-y', '-i', str(music), *raw, str(static), *raw, str(burst),
                        '-filter_complex', graph, '-map', '[out]', '-map_metadata', '-1', '-c:a', 'libvorbis', '-q:a', '2.9',
                        '-fflags', '+bitexact', '-flags:a', '+bitexact',
                        '-metadata', 'TITLE=Your Call (edited: radio filter and static)', '-metadata', 'ARTIST=Kevin MacLeod',
                        '-metadata', 'LICENSE=http://creativecommons.org/licenses/by/4.0/', str(output)], check=True)


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        raise SystemExit(__doc__)
    build(sys.argv[1], Path(sys.argv[2]) if len(sys.argv) == 3 else OUTPUT)
