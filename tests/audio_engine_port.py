"""Python port of the engine audio rules (src/engine/audio/), rule for rule.

The C++ cannot run on a host (no PC build, D-110), so the parts of src/engine/audio/ that need no SoLoud and no
Vita are written down a second time here: the channel handle, the command queue, the channel table with the mirror,
the 3D model and the path rule. tests/test_audio_engine.py runs this port (the sound-bank classification on the real
packs, interleavings of the simulation and audio threads, curves at sample distances) and keeps the numbers in step
with the C++ text. Float32 arithmetic is not reproduced: the tests compare with a tolerance.
"""
import math
import struct

# --- types.h -------------------------------------------------------------------------------------------------------
CHANNEL_SLOTS = 256
SLOT_BITS = 8
SERIAL_MASK = 0x7FFFFF
MAX_SOUNDS = 256


def make_channel_id(slot, serial):
    return ((serial & SERIAL_MASK) << SLOT_BITS) | slot


def slot_of(channel):
    return channel & (CHANNEL_SLOTS - 1)


def serial_of(channel):
    return (channel >> SLOT_BITS) & SERIAL_MASK


def next_serial(serial):
    return 1 if (serial & SERIAL_MASK) == SERIAL_MASK else (serial & SERIAL_MASK) + 1


def f32(x):
    return struct.unpack('f', struct.pack('f', x))[0]


def to_volume255(volume):
    """types.h ToVolume255: `volume * 255.0f` truncated toward zero, clamped to 0..255, NaN is 0."""
    scaled = f32(f32(volume) * 255.0)
    if not scaled > 0.0:
        return 0
    return 255 if scaled >= 255.0 else int(scaled)


# --- path.h (and tools/assets/paths.py normalise) ---------------------------------------------------------------------
def normalise_sound_path(path, suffix, capacity=64):
    """path.h NormaliseSoundPath: None when it does not fit or the path is empty."""
    while path.startswith('./'):
        path = path[2:]
    out = []
    for c in path:
        if c == '\\':
            c = '/'
        elif c == ' ':
            c = '_'
        elif 'A' <= c <= 'Z':
            c = c.lower()
        out.append(c)
    if not out:
        return None
    text = ''.join(out) + suffix
    return text if len(text) < capacity else None


# --- pcm_entry.h -------------------------------------------------------------------------------------------------------
PCM_HEADER_BYTES = 16


def parse_pcm_entry(data, toc_frames, toc_rate):
    """Returns (error text or None, header dict)."""
    if len(data) < PCM_HEADER_BYTES:
        return 'pcm entry shorter than its header', None
    rate, frames, channels, fmt, src_channels, src_rate = struct.unpack_from('<IIBBHI', data, 0)
    h = dict(rate=rate, frames=frames, channels=channels, source_channels=src_channels, source_rate=src_rate)
    if fmt != 0:
        return 'pcm sample format is not signed 16-bit', h
    if channels not in (1, 2):
        return 'pcm channel count is not 1 or 2', h
    if src_channels not in (1, 2):
        return 'pcm source channel count is not 1 or 2', h
    if frames == 0 or rate < 8000 or rate > 96000:
        return 'pcm frame count or sample rate out of range', h
    if frames > (0x7FFFFFFF - PCM_HEADER_BYTES) // (channels * 2):
        return 'pcm frame count too large', h
    if len(data) != PCM_HEADER_BYTES + frames * channels * 2:
        return 'pcm entry size differs from its header', h
    if frames != toc_frames or rate != toc_rate:
        return 'pcm header differs from the table of contents', h
    return None, h


# --- command_queue.h -----------------------------------------------------------------------------------------------------
class CommandQueue:
    CAPACITY = 512
    POSITION_HEADROOM = 128

    def __init__(self):
        self.slots = [None] * self.CAPACITY
        self.head = 0
        self.published = 0
        self.tail = 0
        self.pushed = 0
        self.high_water = 0
        self.overflows = 0
        self.positions_dropped = 0

    def _push_checked(self, command, reserve):
        used = self.head - self.tail
        if self.CAPACITY - used < reserve:
            if reserve == 1:
                self.overflows += 1
            return False
        self.slots[self.head % self.CAPACITY] = command
        self.head += 1
        self.pushed += 1
        self.high_water = max(self.high_water, used + 1)
        return True

    def push(self, command):
        return self._push_checked(command, 1)

    def push_position(self, command):
        if self._push_checked(command, self.POSITION_HEADROOM):
            return True
        self.positions_dropped += 1
        return False

    def publish(self):
        self.published = self.head

    def pop(self):
        if self.tail == self.published:
            return None
        command = self.slots[self.tail % self.CAPACITY]
        self.tail += 1
        return command

    def has_published(self):
        return self.tail != self.published


# --- channel_table.h -------------------------------------------------------------------------------------------------------
class Mirror:
    def __init__(self):
        self.ended = [0] * CHANNEL_SLOTS

    def mark_ended(self, slot, serial):
        self.ended[slot] = serial


class ChannelTable:
    def __init__(self, mirror):
        self.mirror = mirror
        self.serial_of_slot = [0] * CHANNEL_SLOTS
        self.sound_of_slot = [0] * CHANNEL_SLOTS
        self.live = [False] * CHANNEL_SLOTS
        self.next = 0
        self.serial = 0
        self.no_slot = 0

    def _live_at(self, slot):
        return self.live[slot] and self.mirror.ended[slot] != self.serial_of_slot[slot]

    def allocate(self, sound):
        for i in range(CHANNEL_SLOTS):
            slot = (self.next + i) % CHANNEL_SLOTS
            if self._live_at(slot):
                continue
            self.next = (slot + 1) % CHANNEL_SLOTS
            self.serial = next_serial(self.serial)
            self.serial_of_slot[slot] = self.serial
            self.sound_of_slot[slot] = sound
            self.live[slot] = True
            return make_channel_id(slot, self.serial)
        self.no_slot += 1
        return 0

    def release(self, channel):
        r = self.resolve(channel)
        if r:
            self.live[r[0]] = False

    def resolve(self, channel):
        if channel <= 0:
            return None
        slot, serial = slot_of(channel), serial_of(channel)
        if serial == 0 or self.serial_of_slot[slot] != serial or not self._live_at(slot):
            return None
        return slot, serial

    def is_playing(self, channel):
        return self.resolve(channel) is not None

    def mark_stopped(self, channel):
        r = self.resolve(channel)
        if not r:
            return False
        self.live[r[0]] = False
        return True

    def live_count(self):
        return sum(1 for s in range(CHANNEL_SLOTS) if self._live_at(s))


# --- model3d.h --------------------------------------------------------------------------------------------------------------
def attenuation(distance, rolloff=1.0, distance_scale=1.0, min_distance=1.0, max_distance=1.0e9):
    d = distance / distance_scale
    if d <= min_distance:
        return 1.0
    clamped = min(d, max_distance)
    return min_distance / (min_distance + rolloff * (clamped - min_distance))


def pan(s):
    """A3: constant-power pan (FMOD 3.75 API reference: 71 % on each side at the centre), s in -1 (left) .. 1 (right)."""
    s = max(-1.0, min(1.0, s))
    return math.cos((s + 1.0) * math.pi / 4.0), math.sin((s + 1.0) * math.pi / 4.0)


def compute_3d(listener_pos, forward, up, source, rolloff=1.0, distance_scale=1.0):
    d = [source[i] - listener_pos[i] for i in range(3)]
    distance = math.sqrt(sum(x * x for x in d))
    right = (up[1] * forward[2] - up[2] * forward[1],
             up[2] * forward[0] - up[0] * forward[2],
             up[0] * forward[1] - up[1] * forward[0])
    right_len = math.sqrt(sum(x * x for x in right))
    s = 0.0
    if distance > 1e-6 and right_len > 1e-6:
        s = sum(d[i] * right[i] for i in range(3)) / (distance * right_len)
    left, rightg = pan(s)
    return attenuation(distance, rolloff, distance_scale), left, rightg


# --- audio.cpp: the audio control thread's side of one channel, for the interleaving tests ------------------------------------
class AudioSide:
    """What Engine::Apply / Play / Reap do to the audio thread's channel array and the mirror."""

    def __init__(self, queue, mirror):
        self.queue = queue
        self.mirror = mirror
        self.active = {}      # slot -> dict(serial, volume255)
        self.voices_started = 0

    def drain(self):
        while True:
            c = self.queue.pop()
            if c is None:
                return
            self.apply(c)

    def apply(self, c):
        op = c['op']
        if op == 'play':
            old = self.active.pop(c['slot'], None)  # a lost end mark: the old voice is stopped, not leaked
            self.active[c['slot']] = dict(serial=c['serial'], volume255=c['volume255'])
            self.voices_started += 1
        elif op == 'stop':
            a = self.active.get(c['slot'])
            if a and a['serial'] == c['serial']:
                del self.active[c['slot']]
                self.mirror.mark_ended(c['slot'], c['serial'])
        elif op == 'volume':
            a = self.active.get(c['slot'])
            if a and a['serial'] == c['serial']:
                a['volume255'] = c['volume255']

    def end_voice(self, slot):
        """A voice finished by itself (Engine::Reap)."""
        a = self.active.pop(slot, None)
        if a:
            self.mirror.mark_ended(slot, a['serial'])
