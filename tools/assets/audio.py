"""Audio converter: Ogg Vorbis -> ``pcm`` entries (short sounds) or ``ogg`` entries (D-121).

Plan 12.2 and D-121: a sound of 5.0 s or less (counted in *decoded* frames) is decoded offline to
16-bit PCM; longer sounds and music keep the original Ogg bytes, renamed only. Vorbis is never
re-encoded. No fallback (D-015): if ``ffmpeg``/``ffprobe`` are missing, or fail, or a file is not
what we expect, the build stops with a message.

Pipeline for a short sound (every step is our own code except the decode)::

    ffmpeg decode (bit-exact flags, native rate and channels, 32-bit float)
      -> [3D use only] stereo to mono, (L + R) / 2
      -> [48 kHz and 22.05 kHz only] windowed-sinc resample to 44.1 kHz   (resample())
      -> int16: x * 32768, round half to even, clip, no dither            (quantise())

All arithmetic is IEEE double; every sum is ``math.fsum`` (exactly rounded, so the result does not
depend on the Python version, unlike ``sum`` which changed in 3.12), and the filter taps are
rounded to a 2**-32 grid, so the few ``sin`` calls cannot change a result between C libraries.
Same input, same ffmpeg build -> identical bytes.

Entry names: ``<normalised path>.2d`` (``LoadSound``) or ``.3d`` (``Load3DSound``), one entry per
distinct use of a file (D-128). See docs/ASSETS.md for the ``pcm`` layout.
"""
import array
import functools
import json
import math
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from operator import mul
from pathlib import Path

from . import music_streams

OUT_RATE = 44100
SHORT_SECONDS = 5          # D-121: decoded length <= 5.0 s -> pcm
MUSIC_SECONDS = 20         # report-only group: longer than this = "music" (plan 12.2: 17 tracks)
KAISER_BETA = 9.0          # about 90 dB stopband
HALF_WIDTH = 64            # taps either side of the centre, in input samples
COEF_BITS = 32             # filter taps are multiples of 2**-32
PCM_S16LE = 0              # sample format code in the pcm header
PCM_HEADER = struct.Struct('<IIBBHI')   # rate, frames, channels, format, src channels, src rate
assert PCM_HEADER.size == 16


class AudioError(ValueError):
    """The audio converter cannot continue; the message tells the user what to fix."""


# --------------------------------------------------------------------------------------------
# ffmpeg
# --------------------------------------------------------------------------------------------

def _tool(name):
    path = shutil.which(name)
    if path is None:
        raise AudioError(f'{name} not found. The audio converter needs ffmpeg (decoding Ogg '
                         'Vorbis) and has no fallback (D-015): install it, e.g. '
                         '`sudo apt install ffmpeg`.')
    return path


def _run(cmd, what):
    try:
        res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except OSError as exc:
        raise AudioError(f'{what}: cannot run {cmd[0]}: {exc}') from exc
    if res.returncode != 0:
        raise AudioError(f'{what}: {Path(cmd[0]).name} failed ({res.returncode}): '
                         f'{res.stderr.decode("utf-8", "replace").strip()}')
    return res.stdout.decode('utf-8', 'replace')


@functools.lru_cache(maxsize=None)
def ffmpeg_info():
    """Version of the ffmpeg build that decodes our sounds, for the manifest (and so the build
    cache key): the program version and the three libraries that decide the decoded samples."""
    text = _run([_tool('ffmpeg'), '-hide_banner', '-version'], 'ffmpeg -version')
    m = re.match(r'ffmpeg version (\S+)', text)
    if not m:
        raise AudioError(f'unrecognised ffmpeg version output: {text[:80]!r}')
    info = {'version': m.group(1)}
    for lib in ('libavcodec', 'libavformat', 'libavutil'):
        mm = re.search(rf'^{lib}\s+(\d+)\.\s*(\d+)\.\s*(\d+)', text, re.M)
        info[lib] = '.'.join(mm.groups()) if mm else 'unknown'
    _tool('ffprobe')
    return info


def probe(path):
    """(codec, sample rate, channels) of the first audio stream, from ``ffprobe``."""
    out = _run([_tool('ffprobe'), '-v', 'error', '-select_streams', 'a:0', '-show_entries',
                'stream=codec_name,sample_rate,channels', '-of', 'json', str(path)],
               f'probe {path}')
    streams = json.loads(out).get('streams') or []
    if not streams:
        raise AudioError(f'{path}: no audio stream')
    s = streams[0]
    return s['codec_name'], int(s['sample_rate']), int(s['channels'])


class Decoded:
    """Result of ``decode``: ``frames`` always; ``samples`` (list of doubles, interleaved) only
    when the sound is short enough to be converted."""
    __slots__ = ('frames', 'rate', 'channels', 'samples')

    def __init__(self, frames, rate, channels, samples):
        self.frames, self.rate, self.channels, self.samples = frames, rate, channels, samples

    @property
    def short(self):
        return self.frames <= SHORT_SECONDS * self.rate

    @property
    def seconds(self):
        return self.frames / self.rate


def decode(path):
    """Decode an Ogg Vorbis file with ffmpeg to 32-bit float at its native rate and channels.

    ``-fflags +bitexact -flags:a +bitexact`` keep the output independent of build-time options
    that would otherwise change metadata or dithering. The samples of a long sound are counted,
    not kept (only its frame count matters: it stays Ogg). The frame count is what ffmpeg
    outputs, so it is the "decoded samples" length the 5.0 s rule uses.
    """
    codec, rate, channels = probe(path)
    if codec != 'vorbis':
        raise AudioError(f'{path}: codec {codec}, expected vorbis')
    if channels not in (1, 2):
        raise AudioError(f'{path}: {channels} channels (only mono and stereo are supported)')
    frame_bytes = 4 * channels
    keep_limit = SHORT_SECONDS * rate * frame_bytes
    cmd = [_tool('ffmpeg'), '-nostdin', '-hide_banner', '-loglevel', 'error',
           '-fflags', '+bitexact', '-flags:a', '+bitexact', '-i', str(path), '-map', '0:a:0',
           '-f', 'f32le', '-acodec', 'pcm_f32le', '-']
    kept, total = bytearray(), 0
    with tempfile.TemporaryFile() as err:
        try:
            proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=err)
        except OSError as exc:
            raise AudioError(f'decode {path}: cannot run ffmpeg: {exc}') from exc
        with proc:
            while True:
                chunk = proc.stdout.read(1 << 20)
                if not chunk:
                    break
                total += len(chunk)
                if total <= keep_limit:
                    kept += chunk
        err.seek(0)
        message = err.read().decode('utf-8', 'replace').strip()
        if proc.returncode != 0 or message:
            raise AudioError(f'decode {path}: ffmpeg reported '
                             f'{message or "exit status " + str(proc.returncode)}')
    if total % frame_bytes:
        raise AudioError(f'decode {path}: {total} bytes is not a whole number of frames')
    frames = total // frame_bytes
    if frames == 0:
        raise AudioError(f'decode {path}: no samples')
    samples = None
    if total <= keep_limit:
        raw = array.array('f')
        raw.frombytes(bytes(kept))
        if sys.byteorder == 'big':
            raw.byteswap()
        samples = list(raw)
    return Decoded(frames, rate, channels, samples)


# --------------------------------------------------------------------------------------------
# Own conversion code
# --------------------------------------------------------------------------------------------

def downmix_mono(samples):
    """Interleaved stereo -> mono, (L + R) / 2 in double (the sum of two float32 values and the
    halving are exact enough that this is just IEEE double arithmetic, no extra rounding rule)."""
    return [(l + r) * 0.5 for l, r in zip(samples[0::2], samples[1::2])]


def deinterleave(samples, channels):
    return [samples[c::channels] for c in range(channels)]


def interleave(planes):
    if len(planes) == 1:
        return list(planes[0])
    out = [0.0] * (len(planes[0]) * len(planes))
    for c, p in enumerate(planes):
        out[c::len(planes)] = p
    return out


def out_frames(n_in, rate_in, rate_out=OUT_RATE):
    """Frame-count rule of the resampler: ``round(n_in * rate_out / rate_in)``, halves up, in
    exact integer arithmetic. 22.05 kHz doubles the count exactly; 48 kHz gives
    ``round(n * 147 / 160)``."""
    return (2 * n_in * rate_out + rate_in) // (2 * rate_in)


def _bessel_i0(x):
    """Modified Bessel function of the first kind, order 0, by its power series (pure
    arithmetic: no libm call, so the same value everywhere)."""
    term = total = 1.0
    q = x * x / 4.0
    k = 1
    while term > 1e-17 * total:
        term *= q / (k * k)
        total += term
        k += 1
    return total


@functools.lru_cache(maxsize=None)
def filter_bank(rate_in, rate_out, half_width=HALF_WIDTH, beta=KAISER_BETA):
    """Polyphase windowed-sinc filter for a rational rate change.

    Returns ``(period_in, period_out, base, taps)``: output frame ``m`` sits at input position
    ``m * rate_in / rate_out``. With ``q, p = divmod(m, period_out)`` its integer part is
    ``q * period_in + base[p]`` and its fractional part selects ``taps[p]``, ``2 * half_width``
    coefficients for the input samples ``i0 - half_width + 1 .. i0 + half_width``.

    Design (justification in docs/ASSETS.md): impulse response ``2 fc sinc(2 fc x) * w(x / W)``
    with a Kaiser window ``w``, beta 9 (about 90 dB stopband), W = 64 input samples. The
    transition band of that window is ``(A - 8) / (2.285 * 2 * 2pi * W)`` of the input rate, about
    2.1 kHz at 48 kHz and 1.0 kHz at 22.05 kHz. The cut-off ``fc`` is placed so the stopband
    begins exactly at the output Nyquist (downsampling, no aliasing at all) or at the input
    Nyquist (upsampling, no imaging). Each phase is normalised to sum to exactly 1, so DC passes
    unchanged for every sub-sample position.
    """
    g = math.gcd(rate_in, rate_out)
    period_in, period_out = rate_in // g, rate_out // g
    nyquist = min(rate_in, rate_out) / 2.0
    atten = 90.0
    transition = (atten - 8.0) / (2.285 * 2.0 * math.pi * 2.0 * half_width) * rate_in
    cutoff = (nyquist - transition / 2.0) / rate_in          # cycles per input sample
    i0_beta = _bessel_i0(beta)
    scale = 1 << COEF_BITS
    base, taps = [], []
    for p in range(period_out):
        base.append(p * rate_in // rate_out)
        frac = (p * rate_in % rate_out) / rate_out            # 0 <= frac < 1
        ints = []
        for k in range(-half_width + 1, half_width + 1):
            x = k - frac
            r = x / half_width
            if abs(r) >= 1.0:
                h = 0.0
            else:
                arg = 2.0 * math.pi * cutoff * x
                sinc = 1.0 if x == 0 else math.sin(arg) / arg
                h = 2.0 * cutoff * sinc * _bessel_i0(beta * math.sqrt(1.0 - r * r)) / i0_beta
            ints.append(round(h * scale))
        ints[ints.index(max(ints))] += scale - sum(ints)      # exact unity gain at DC
        taps.append([v / scale for v in ints])
    return period_in, period_out, base, taps


def resample(x, rate_in, rate_out=OUT_RATE):
    """Resample one channel (list of floats) from ``rate_in`` to ``rate_out``.

    Input outside the file counts as silence (zero padding), and the filter is symmetric, so
    there is no delay: output frame 0 is centred on input frame 0. The output has
    ``out_frames(len(x), rate_in, rate_out)`` frames.
    """
    if rate_in == rate_out:
        return list(x)
    period_in, period_out, base, taps = filter_bank(rate_in, rate_out)
    width = len(taps[0])
    n_out = out_frames(len(x), rate_in, rate_out)
    padded = [0.0] * (width // 2 - 1) + list(x) + [0.0] * (width // 2 + 2)
    out = []
    append = out.append
    for m in range(n_out):
        q, p = divmod(m, period_out)
        i0 = q * period_in + base[p]
        append(math.fsum(map(mul, padded[i0:i0 + width], taps[p])))
    return out


def quantise(x):
    """Floats in [-1, 1] -> int16: ``round(x * 32768)`` half to even (Python's ``round``), clipped
    to [-32768, 32767], no dither. Returns ``(list of int, number of clipped samples)``."""
    out, clipped = [], 0
    append = out.append
    for v in x:
        q = round(v * 32768.0)
        if q > 32767:
            q, clipped = 32767, clipped + 1
        elif q < -32768:
            q, clipped = -32768, clipped + 1
        append(q)
    return out, clipped


def to_pcm_planes(decoded, mono):
    """The converted samples of one short sound as interleaved doubles at 44.1 kHz plus the
    channel count: downmix first (3D use), then resample each channel.

    DEVIATION(D-128): the original lets FMOD 3 decode the file when it loads it, force it to mono
    for ``Load3DSound`` (gxaudio.cpp:217: FSOUND_FORCEMONO) and resample at play time to the
    mixer's 44.1 kHz (gxruntime.cpp:678). We do the same jobs offline with ffmpeg's decoder and
    our own code, so the samples are not bit-identical to FMOD's; FMOD's mono mix (plain average
    assumed here) could not be checked, there is no FMOD in reference/.
    """
    samples = decoded.samples
    channels = decoded.channels
    if mono and channels == 2:
        samples, channels = downmix_mono(samples), 1
    planes = deinterleave(samples, channels)
    return interleave([resample(p, decoded.rate) for p in planes]), channels


# --------------------------------------------------------------------------------------------
# Entry format
# --------------------------------------------------------------------------------------------

def build_pcm(ints, rate, channels, src_rate, src_channels):
    """Header + int16 little-endian interleaved samples (docs/ASSETS.md)."""
    if len(ints) % channels:
        raise AudioError('sample count is not a multiple of the channel count')
    body = array.array('h', ints)
    if sys.byteorder == 'big':
        body.byteswap()
    header = PCM_HEADER.pack(rate, len(ints) // channels, channels, PCM_S16LE, src_channels,
                             src_rate)
    return header + body.tobytes()


def parse_pcm(blob):
    """Inverse of ``build_pcm``: ``(header dict, list of int samples)``; validates the size."""
    if len(blob) < PCM_HEADER.size:
        raise AudioError('pcm entry shorter than its header')
    rate, frames, channels, fmt, src_channels, src_rate = PCM_HEADER.unpack_from(blob, 0)
    if fmt != PCM_S16LE or channels not in (1, 2):
        raise AudioError(f'unsupported pcm format {fmt} / {channels} channels')
    if len(blob) != PCM_HEADER.size + frames * channels * 2:
        raise AudioError('pcm entry size does not match its frame count')
    body = array.array('h')
    body.frombytes(blob[PCM_HEADER.size:])
    if sys.byteorder == 'big':
        body.byteswap()
    return ({'rate': rate, 'frames': frames, 'channels': channels, 'format': fmt,
             'source_channels': src_channels, 'source_rate': src_rate}, list(body))


def group_of(decoded):
    """Report-only group of a sound: ``short`` (becomes pcm), ``medium`` or ``music``."""
    if decoded.short:
        return 'short'
    return 'music' if decoded.frames > MUSIC_SECONDS * decoded.rate else 'medium'


def convert_file(job):
    """Worker: every distinct use of one sound file.

    ``job`` = (source path, normalised base path, [use ...][, pack name]) with uses ``'2d'`` / ``'3d'``.
    Returns a list of dicts: path, type (``'pcm'``, ``'ogg'`` or, for the music of music_streams.py, ``'ogg_stream'``), data, use, group, frames,
    sample_rate, channels, source_rate, source_channels, source_frames, clipped.
    """
    source, base, wanted = job[:3]
    pack_name = job[3] if len(job) > 3 else None   # the pack the entry goes to (only music_streams.check needs it)
    decoded = decode(source)
    streamed = music_streams.is_streamed(base)
    if streamed:   # D-176: the bytes are the same Ogg, kept on the card; a sound that cannot be streamed stops the build
        music_streams.check(base, pack_name, set(wanted), decoded)
    out = []
    for use in wanted:
        entry = {'path': f'{base}.{use}', 'use': use, 'group': group_of(decoded),
                 'source_rate': decoded.rate, 'source_channels': decoded.channels,
                 'source_frames': decoded.frames, 'clipped': 0}
        if decoded.short:
            # gxaudio.cpp:217: Load3DSound loads with FSOUND_FORCEMONO, LoadSound keeps channels.
            planes, channels = to_pcm_planes(decoded, mono=(use == '3d'))
            ints, clipped = quantise(planes)
            entry.update(type='pcm', data=build_pcm(ints, OUT_RATE, channels, decoded.rate,
                                                    decoded.channels),
                         frames=len(ints) // channels, sample_rate=OUT_RATE, channels=channels,
                         clipped=clipped)
        else:
            # DEVIATION(D-128): a 3D sound that stays Ogg is not mixed to mono here (Vorbis is
            # never re-encoded); the engine plays it as mono.
            entry.update(type='ogg_stream' if streamed else 'ogg', data=Path(source).read_bytes(), frames=decoded.frames,
                         sample_rate=decoded.rate, channels=decoded.channels)
        out.append(entry)
    return out
