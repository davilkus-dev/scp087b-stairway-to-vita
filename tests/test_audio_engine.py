"""The engine audio rules (src/engine/audio/), proven on a host through their Python port (tests/audio_engine_port.py).

NOT BUILT, NOT RUN ON A VITA: the C++ is never run on a host (no PC build, D-110). What is checked here: the channel
handle and the mirrored channel state (stale handles, the same-tick ChannelPlaying, slot reuse, random interleavings
of the simulation and audio threads), the command queue (order, publication, capacity, overflow counters), the 3D
model at sample distances, the path rule and the pcm entry rules, and which entries of the real packs load as 2d / 3d,
as pcm / Ogg and as forced mono. Other tests here keep the numbers of the port in step with the C++ text.
"""
import math
import os
import random
import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, pack, paths, plan  # noqa: E402
import audio_engine_port as port  # noqa: E402

AUDIO = ROOT / 'src/engine/audio'


def text(name):
    return (AUDIO / name).read_text()


def constant(source, name):
    m = re.search(r'\b' + name + r'\s*=\s*([0-9A-Fa-fxX.e+]+)f?\s*;', source)
    assert m, name
    return m.group(1)


class TestHandles(unittest.TestCase):
    def test_round_trip_and_never_zero(self):
        for slot in (0, 1, 127, 255):
            for serial in (1, 2, 1000, port.SERIAL_MASK):
                h = port.make_channel_id(slot, serial)
                self.assertGreater(h, 0)
                self.assertLess(h, 2 ** 31)
                self.assertEqual((port.slot_of(h), port.serial_of(h)), (slot, serial))

    def test_serial_skips_zero_when_it_wraps(self):
        self.assertEqual(port.next_serial(0), 1)
        self.assertEqual(port.next_serial(port.SERIAL_MASK - 1), port.SERIAL_MASK)
        self.assertEqual(port.next_serial(port.SERIAL_MASK), 1)

    def test_constants_match_the_cpp(self):
        types = text('types.h')
        self.assertEqual(int(constant(types, 'kChannelSlots')), port.CHANNEL_SLOTS)
        self.assertEqual(int(constant(types, 'kSlotBits')), port.SLOT_BITS)
        self.assertEqual(int(constant(types, 'kSerialMask'), 16), port.SERIAL_MASK)
        self.assertEqual(int(constant(types, 'kMaxSounds')), port.MAX_SOUNDS)
        self.assertEqual(1 << port.SLOT_BITS, port.CHANNEL_SLOTS)
        self.assertIn('(serial & kSerialMask) == kSerialMask ? 1u', types)

    def test_volume_255_is_the_truncated_float_product(self):
        # gxsound.cpp:43 / gxaudio.cpp:25: `volume * 255.0f` into an int parameter
        self.assertEqual(port.to_volume255(0.6), 153)   # SoundVolume StepSFX(i), 0.6 (game.bb:530)
        self.assertEqual(port.to_volume255(1.0), 255)
        self.assertEqual(port.to_volume255(0.0), 0)
        self.assertEqual(port.to_volume255(0.5), 127)   # 127.5 truncates
        self.assertEqual(port.to_volume255(25.0 / (1.0 * 1.0)), 255)  # game.bb:3373 close to the enemy: clamped (A7)
        self.assertEqual(port.to_volume255(-0.3), 0)
        self.assertEqual(port.to_volume255(float('nan')), 0)
        types = text('types.h')
        self.assertIn('volume * 255.0f', types)
        self.assertIn('static_cast<int>(scaled)', types)


class TestChannelTable(unittest.TestCase):
    def setUp(self):
        self.mirror = port.Mirror()
        self.table = port.ChannelTable(self.mirror)

    def test_a_channel_started_this_tick_is_playing_before_the_audio_thread_has_seen_it(self):
        ch = self.table.allocate(7)
        self.assertNotEqual(ch, 0)
        self.assertTrue(self.table.is_playing(ch))  # nothing has run on the audio side

    def test_stop_is_seen_at_once_and_a_stale_handle_is_harmless(self):
        ch = self.table.allocate(7)
        self.assertTrue(self.table.mark_stopped(ch))
        self.assertFalse(self.table.is_playing(ch))
        self.assertFalse(self.table.mark_stopped(ch))  # StopChannel twice: nothing
        self.assertIsNone(self.table.resolve(ch))      # ChannelVolume on it: nothing

    def test_handle_zero_and_garbage(self):
        for h in (0, -1, 12345678, 0x7FFFFFFF):
            self.assertFalse(self.table.is_playing(h))
            self.assertFalse(self.table.mark_stopped(h))

    def test_the_mirror_ends_a_channel_only_with_its_own_serial(self):
        a = self.table.allocate(1)
        b = self.table.allocate(1)
        self.mirror.mark_ended(port.slot_of(a), port.serial_of(a))
        self.assertFalse(self.table.is_playing(a))
        self.assertTrue(self.table.is_playing(b))
        # an end mark of an older serial in a slot that was reused does not end the new channel
        self.table.mark_stopped(a)
        old_slot = port.slot_of(a)
        c = None
        for _ in range(port.CHANNEL_SLOTS):
            c = self.table.allocate(1)
            if port.slot_of(c) == old_slot:
                break
        self.assertEqual(port.slot_of(c), old_slot)
        self.assertNotEqual(port.serial_of(c), port.serial_of(a))
        self.assertFalse(self.table.is_playing(a))   # stale: the slot belongs to c now
        self.assertTrue(self.table.is_playing(c))

    def test_no_free_slot_returns_zero_and_counts(self):
        handles = [self.table.allocate(1) for _ in range(port.CHANNEL_SLOTS)]
        self.assertTrue(all(handles))
        self.assertEqual(len(set(port.slot_of(h) for h in handles)), port.CHANNEL_SLOTS)
        self.assertEqual(self.table.allocate(1), 0)
        self.assertEqual(self.table.no_slot, 1)
        self.table.mark_stopped(handles[10])
        again = self.table.allocate(1)
        self.assertEqual(port.slot_of(again), port.slot_of(handles[10]))
        self.assertFalse(self.table.is_playing(handles[10]))

    def test_slots_rest_round_robin(self):
        first = self.table.allocate(1)
        self.table.mark_stopped(first)
        second = self.table.allocate(1)
        self.assertNotEqual(port.slot_of(first), port.slot_of(second))  # the freed slot is not reused at once

    def test_release_undoes_an_allocation(self):
        ch = self.table.allocate(1)
        self.table.release(ch)
        self.assertFalse(self.table.is_playing(ch))
        self.assertEqual(self.table.live_count(), 0)

    def test_the_cpp_text_has_the_same_rules(self):
        t = text('channel_table.h')
        self.assertIn('records_[slot].live && mirror_.Ended(slot) != records_[slot].serial', t)
        self.assertIn('next_ = (slot + 1) % kChannelSlots;', t)
        self.assertIn('if (serial == 0 || records_[slot].serial != serial || !LiveAt(slot))', t)


class TestInterleavings(unittest.TestCase):
    """The simulation thread and the audio thread run in any interleaving of their steps; the channel table must
    never contradict the audio side."""

    def run_random(self, seed, steps=4000):
        rng = random.Random(seed)
        queue = port.CommandQueue()
        mirror = port.Mirror()
        table = port.ChannelTable(mirror)
        audio = port.AudioSide(queue, mirror)
        handles = []   # every handle ever returned
        for step in range(steps):
            r = rng.random()
            if r < 0.30:
                ch = table.allocate(rng.randrange(1, 100))
                if ch:
                    slot, serial = port.slot_of(ch), port.serial_of(ch)
                    if queue.push(dict(op='play', slot=slot, serial=serial, volume255=255)):
                        handles.append(ch)
                        self.assertTrue(table.is_playing(ch))        # the same tick
                    else:
                        table.release(ch)
            elif r < 0.45 and handles:
                ch = rng.choice(handles)
                res = table.resolve(ch)
                if res and table.mark_stopped(ch):
                    queue.push(dict(op='stop', slot=res[0], serial=res[1]))
                self.assertFalse(table.is_playing(ch))
            elif r < 0.55 and handles:
                ch = rng.choice(handles)
                res = table.resolve(ch)
                if res:
                    queue.push(dict(op='volume', slot=res[0], serial=res[1], volume255=rng.randrange(256)))
            elif r < 0.65:
                queue.publish()                                      # EndTick
            elif r < 0.85:
                if queue.has_published():                            # the audio thread drains one batch at some point
                    n = rng.randrange(1, 6)
                    for _ in range(n):
                        c = queue.pop()
                        if c is None:
                            break
                        audio.apply(c)
            elif audio.active:
                audio.end_voice(rng.choice(sorted(audio.active)))     # a voice ends by itself
            # invariants, after every step
            for h in handles[-50:]:
                res = table.resolve(h)
                if res:
                    slot, serial = res
                    a = audio.active.get(slot)
                    # a channel the simulation calls playing is either on the audio side with its own serial, or its
                    # Play command is still waiting in the ring (published or not)
                    # (the slot may still hold the previous channel, whose Stop is waiting in the ring in front of this Play)
                    if a is None or a['serial'] != serial:
                        self.assertTrue(self.pending(queue, slot, serial), f'seed {seed} step {step}: {h} playing but nowhere')
        # drain everything: the two sides agree
        queue.publish()
        audio.drain()
        for h in handles:
            res = table.resolve(h)
            if res:
                self.assertIn(res[0], audio.active)
                self.assertEqual(audio.active[res[0]]['serial'], res[1])
        for slot, a in audio.active.items():
            self.assertEqual(mirror.ended[slot] != a['serial'], True)

    @staticmethod
    def pending(queue, slot, serial):
        for i in range(queue.tail, queue.head):
            c = queue.slots[i % queue.CAPACITY]
            if c['op'] == 'play' and c['slot'] == slot and c['serial'] == serial:
                return True
        return False

    def test_random_interleavings(self):
        for seed in range(40):
            with self.subTest(seed=seed):
                self.run_random(seed)


class TestQueue(unittest.TestCase):
    def test_fifo_and_publication(self):
        q = port.CommandQueue()
        for i in range(5):
            self.assertTrue(q.push(dict(i=i)))
        self.assertIsNone(q.pop())                  # nothing published yet: the audio thread sees whole ticks only
        q.publish()
        self.assertEqual([q.pop()['i'] for _ in range(5)], [0, 1, 2, 3, 4])
        self.assertIsNone(q.pop())
        q.push(dict(i=5))
        self.assertIsNone(q.pop())
        q.publish()
        self.assertEqual(q.pop()['i'], 5)

    def test_wrap_around(self):
        q = port.CommandQueue()
        for i in range(port.CommandQueue.CAPACITY * 5):
            self.assertTrue(q.push(dict(i=i)))
            q.publish()
            self.assertEqual(q.pop()['i'], i)

    def test_full_ring_refuses_controls_and_counts(self):
        q = port.CommandQueue()
        for i in range(q.CAPACITY):
            self.assertTrue(q.push(dict(i=i)))
        self.assertFalse(q.push(dict(i=-1)))
        self.assertEqual((q.overflows, q.high_water, q.pushed), (1, q.CAPACITY, q.CAPACITY))
        q.publish()
        q.pop()
        self.assertTrue(q.push(dict(i=-2)))          # one slot free again

    def test_positions_leave_headroom_for_controls(self):
        q = port.CommandQueue()
        accepted = 0
        while q.push_position(dict(p=accepted)):
            accepted += 1
        self.assertEqual(accepted, q.CAPACITY - q.POSITION_HEADROOM + 1)
        self.assertEqual(q.positions_dropped, 1)
        self.assertEqual(q.overflows, 0)             # a dropped position is not a control overflow
        for i in range(q.POSITION_HEADROOM - 1):     # the headroom is still there for Play / Stop / Volume
            self.assertTrue(q.push(dict(c=i)))
        self.assertEqual(q.overflows, 0)

    def test_the_cpp_text_has_the_same_numbers(self):
        t = text('command_queue.h')
        self.assertEqual(int(constant(t, 'kCapacity')), port.CommandQueue.CAPACITY)
        self.assertEqual(int(constant(t, 'kPositionHeadroom')), port.CommandQueue.POSITION_HEADROOM)
        self.assertIn('static_assert(sizeof(Command) == 52', t)
        self.assertIn('if (kCapacity - used < reserve)', t)
        self.assertIn('tail == published_.load(std::memory_order_acquire)', t)
        # 4 + 2 + 2 + 4 + 4 + 9 * 4 = 52 bytes, packed with no padding
        self.assertEqual(4 + 2 + 2 + 4 + 4 + 9 * 4, 52)


class TestModel3d(unittest.TestCase):
    def test_attenuation_is_the_inverse_distance_law_with_minimum_distance_one(self):
        a = port.attenuation
        self.assertEqual(a(0.0), 1.0)
        self.assertEqual(a(1.0), 1.0)
        self.assertAlmostEqual(a(2.0), 0.5)           # 6 dB per doubling (A2)
        self.assertAlmostEqual(a(4.0), 0.25)
        self.assertAlmostEqual(a(8.0), 0.125)
        self.assertAlmostEqual(a(3.0), 1.0 / 3.0)
        self.assertAlmostEqual(a(2.0, rolloff=2.0), 1.0 / 3.0)
        self.assertEqual(a(5.0, rolloff=0.0), 1.0)    # rolloff 0: no attenuation (FMOD documents it)
        self.assertAlmostEqual(a(4.0, distance_scale=2.0), 0.5)   # A4: 4 units at 2 units per metre = 2 m
        previous = 1.0
        for d in [1.0 + 0.25 * i for i in range(200)]:
            self.assertLessEqual(a(d), previous + 1e-12)
            previous = a(d)

    def test_pan_law_is_constant_power(self):
        p = port.pan
        c = math.sqrt(0.5)
        l, r = p(0.0)
        self.assertAlmostEqual(l, c)                   # the centre: 71 % on each side, -3 dB (A3, FMOD 3.75 API reference)
        self.assertAlmostEqual(r, c)
        l, r = p(1.0)
        self.assertAlmostEqual(l, 0.0, places=12)
        self.assertAlmostEqual(r, 1.0)
        l, r = p(-1.0)
        self.assertAlmostEqual(l, 1.0)
        self.assertAlmostEqual(r, 0.0, places=12)
        for s in [-1.0 + 0.05 * i for i in range(41)]:
            l, r = p(s)
            self.assertAlmostEqual(l * l + r * r, 1.0)  # constant power everywhere
        self.assertEqual(p(7.0), p(1.0))               # clamped
        l, r = p(0.5)
        self.assertGreater(r, l)

    def listener(self, yaw_degrees=0.0):
        yaw = math.radians(yaw_degrees)
        # Blitz: yaw turns to the right (clockwise seen from above): yaw 90 faces +x
        forward = (math.sin(yaw), 0.0, math.cos(yaw))
        return (0.0, 0.0, 0.0), forward, (0.0, 1.0, 0.0)

    def assertPan(self, got, want_left, want_right):
        self.assertAlmostEqual(got[1], want_left, places=9)
        self.assertAlmostEqual(got[2], want_right, places=9)

    def test_pan_follows_the_side_of_the_source(self):
        pos, fwd, up = self.listener()
        c = math.sqrt(0.5)
        got = port.compute_3d(pos, fwd, up, (4.0, 0.0, 0.0))
        self.assertAlmostEqual(got[0], 0.25)
        self.assertPan(got, 0.0, 1.0)                   # on the right: only the right channel
        self.assertPan(port.compute_3d(pos, fwd, up, (-4.0, 0.0, 0.0)), 1.0, 0.0)
        self.assertPan(port.compute_3d(pos, fwd, up, (0.0, 0.0, 4.0)), c, c)    # ahead
        self.assertPan(port.compute_3d(pos, fwd, up, (0.0, 0.0, -4.0)), c, c)   # behind: mirrored, no front / back cue (A3)
        s = math.sqrt(0.5)                               # 45 degrees to the right
        self.assertPan(port.compute_3d(pos, fwd, up, (3.0, 0.0, 3.0)), math.cos((s + 1) * math.pi / 4),
                       math.sin((s + 1) * math.pi / 4))

    def test_turning_the_listener_moves_the_source_across(self):
        c = math.sqrt(0.5)
        pos, fwd, up = self.listener(90.0)             # facing +x (Blitz yaw turns to the right)
        self.assertPan(port.compute_3d(pos, fwd, up, (5.0, 0.0, 0.0)), c, c)      # now straight ahead
        self.assertPan(port.compute_3d(pos, fwd, up, (0.0, 0.0, 5.0)), 1.0, 0.0)  # +z is on the left when facing +x
        pos, fwd, up = self.listener(-90.0)
        self.assertPan(port.compute_3d(pos, fwd, up, (0.0, 0.0, 5.0)), 0.0, 1.0)

    def test_a_source_at_the_listener_is_centred_and_full(self):
        pos, fwd, up = self.listener()
        c = math.sqrt(0.5)
        self.assertPan(port.compute_3d(pos, fwd, up, pos), c, c)
        self.assertEqual(port.compute_3d(pos, fwd, up, pos)[0], 1.0)

    def test_listener_position_matters_not_only_direction(self):
        _, fwd, up = self.listener()
        c = math.sqrt(0.5)
        got = port.compute_3d((10.0, 5.0, -2.0), fwd, up, (10.0, 5.0, 8.0))
        self.assertAlmostEqual(got[0], 1.0 / 10.0)
        self.assertPan(got, c, c)

    def test_the_cpp_text_has_the_same_model(self):
        t = text('model3d.h')
        self.assertIn('float minDistance = 1.0f;', t)
        self.assertIn('float maxDistance = 1.0e9f;', t)
        self.assertIn('return o.minDistance / (o.minDistance + o.rolloff * (clamped - o.minDistance));', t)
        self.assertIn('left = std::cos((s + 1.0f) * kQuarterPi);', t)
        self.assertIn('right = std::sin((s + 1.0f) * kQuarterPi);', t)
        self.assertIn('constexpr float kQuarterPi = 0.78539816339f;', t)
        self.assertIn('const float rx = l.up[1] * l.forward[2] - l.up[2] * l.forward[1];', t)
        self.assertIn('const float d = distance / o.distanceScale;', t)

    def test_pose_defaults_are_blitz_unit_pose(self):
        t = text('model3d.h')
        self.assertIn('float forward[3] = {0, 0, 1};', t)
        self.assertIn('float up[3] = {0, 1, 0};', t)
        # the Listener destructor's (0, 1, 1) up vector is reproduced as written (listener.cpp:21)
        self.assertIn('pose.up[2] = 1.0f;', text('sound_scene.cpp'))


class TestPathsAndEntries(unittest.TestCase):
    def test_the_cpp_path_rule_equals_the_tool(self):
        for blitz in ('SFX\\Button.ogg', 'SFX\\Player\\Step1.ogg', 'sfx/radio/radioMusic.ogg', 'SFX\\Ambients\\ambient10.ogg',
                      './SFX/Events/Loudstep.ogg', 'SFX\\Monsters\\DontLook_Reverb.ogg', 'GFX\\a b.ogg'):
            self.assertEqual(port.normalise_sound_path(blitz, '.3d'), paths.normalise(blitz) + '.3d')
        self.assertIsNone(port.normalise_sound_path('', '.2d'))
        self.assertIsNone(port.normalise_sound_path('x' * 70, '.2d'))
        p = text('path.h')
        self.assertIn("c = '/';", p)
        self.assertIn("c = '_';", p)
        self.assertIn("c = static_cast<char>(c - 'A' + 'a');", p)

    def test_pcm_entry_rules(self):
        def entry(rate=44100, frames=10, channels=1, fmt=0, src_ch=1, src_rate=44100, extra=0):
            return struct.pack('<IIBBHI', rate, frames, channels, fmt, src_ch, src_rate) + b'\0' * (frames * channels * 2 + extra)
        ok, h = port.parse_pcm_entry(entry(), 10, 44100)
        self.assertIsNone(ok)
        self.assertEqual((h['frames'], h['channels']), (10, 1))
        self.assertIsNone(port.parse_pcm_entry(entry(channels=2), 10, 44100)[0])
        bad = {
            'short': (entry()[:10], 10, 44100),
            'format': (entry(fmt=1), 10, 44100),
            'channels 3': (entry(channels=3), 10, 44100),
            'channels 0': (entry(channels=0), 10, 44100),
            'source channels': (entry(src_ch=3), 10, 44100),
            'zero frames': (entry(frames=0), 0, 44100),
            'rate low': (entry(rate=4000), 10, 4000),
            'size long': (entry(extra=2), 10, 44100),
            'toc frames': (entry(), 11, 44100),
            'toc rate': (entry(), 10, 48000),
        }
        for name, (data, frames, rate) in bad.items():
            with self.subTest(name):
                self.assertIsNotNone(port.parse_pcm_entry(data, frames, rate)[0])
        c = text('pcm_entry.h')
        self.assertIn('constexpr std::size_t kPcmHeaderBytes = 16;', c)
        self.assertIn('size != kPcmHeaderBytes + static_cast<std::size_t>(out.frames) * out.channels * 2u', c)


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealPacks(unittest.TestCase):
    """SoundBank::Add's classification on the packs the pipeline writes (the English game set)."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.out = Path(cls.tmp.name)
        cls.manifest = cli.build(plan.GAME_DIR, plan.OVERLAY_DIR, cls.out, jobs=os.cpu_count() or 1)
        cls.entries = {}
        for name in ('menu', 'game', 'en'):
            _, entries = pack.read_pack(cls.out / f'{name}.pak')
            for e in entries:
                if e['type'] in (2, 3, 6):     # 6: ogg_stream (D-176), in the bank like the others, but not read into RAM
                    cls.entries[e['path']] = (name, e)
        cls.by_path = {e['path']: e for e in cls.manifest['entries']
                       if e['type'] in ('pcm', 'ogg', 'ogg_stream') and e['pack'] in ('menu', 'game', 'en')}

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_the_english_set_loads_as_the_docs_say(self):
        self.assertEqual(len(self.entries), 112)                   # docs/ASSETS.md: 112 sound uses
        self.assertEqual(sum(1 for p in self.entries if p.endswith('.2d')), 57)
        self.assertEqual(sum(1 for p in self.entries if p.endswith('.3d')), 55)
        self.assertTrue(all(p.endswith('.2d') or p.endswith('.3d') for p in self.entries))   # else Load fails
        self.assertLess(len(self.entries), port.MAX_SOUNDS)
        self.assertLess(max(len(p) for p in self.entries), 64)      # SoundInfo::name
        self.assertEqual(sum(1 for _, e in self.entries.values() if e['type'] == 2), 49)
        self.assertEqual(sum(1 for _, e in self.entries.values() if e['type'] == 3), 53)   # D-176: 63 before the music streamed
        self.assertEqual(sum(1 for _, e in self.entries.values() if e['type'] == 6), 10)

    def test_every_pcm_entry_parses_and_a_3d_one_is_mono(self):
        n = 0
        for path, (_, e) in self.entries.items():
            if e['type'] != 2:
                continue
            n += 1
            error, h = port.parse_pcm_entry(e['data'], e['meta0'], e['meta1'])
            self.assertIsNone(error, path)
            self.assertEqual(h['rate'], 44100, path)
            if path.endswith('.3d'):
                self.assertEqual(h['channels'], 1, path)           # D-128: a 3D sound is mono
            else:
                self.assertEqual(h['channels'], h['source_channels'], path)
        self.assertEqual(n, 49)

    def test_stereo_3d_oggs_are_the_ones_the_mixer_forces_to_mono(self):
        forced = sorted(p for p, (_, e) in self.entries.items()
                        if e['type'] == 3 and p.endswith('.3d') and self.by_path[p]['source_channels'] == 2)
        self.assertEqual(len(forced), 11)                           # 13 over both languages (D-128), 11 in English
        self.assertIn('sfx/radio/radiomusic.ogg.3d', forced)
        self.assertEqual(sum(1 for p, (_, e) in self.entries.items() if e['type'] == 3 and p.endswith('.2d')), 29)   # 39 - the 10 streamed
        # a streamed sound is a 2D sound of game.pak only (SoundBank::Add refuses anything else)
        streamed = {p: (n, e) for p, (n, e) in self.entries.items() if e['type'] == 6}
        self.assertTrue(all(p.endswith('.2d') and n == 'game' for p, (n, _) in streamed.items()))
        self.assertTrue(all((e['meta0'], e['meta1']) == (44100, 2) for _, e in streamed.values()))

    def test_the_names_the_game_asks_for_are_found(self):
        wanted = [('SFX\\Button.ogg', '.2d'), ('SFX\\Player\\Step1.ogg', '.3d'), ('SFX\\Radio\\radioMusic.ogg', '.3d'),
                  ('SFX\\Events\\loudstep.ogg', '.3d'), ('SFX\\Monsters\\dontlook.ogg', '.2d'),
                  ('SFX\\Monsters\\dontlook.ogg', '.3d'), ('SFX\\Ambients\\ambient2.ogg', '.3d')]
        for blitz, suffix in wanted:
            self.assertIn(port.normalise_sound_path(blitz, suffix), self.entries, blitz)
        # a sound that does not exist: LoadSound returns 0 (game.bb:556 act_radio6.ogg, 593 transision.ogg)
        self.assertNotIn(port.normalise_sound_path('SFX\\Monsters\\act_radio6.ogg', '.2d'), self.entries)
        self.assertNotIn(port.normalise_sound_path('SFX\\Events\\transision.ogg', '.2d'), self.entries)

    def test_memory_of_the_english_set(self):
        pcm = sum(len(e['data']) for _, e in self.entries.values() if e['type'] == 2)
        ogg = sum(len(e['data']) for _, e in self.entries.values() if e['type'] == 3)
        stream = sum(len(e['data']) for _, e in self.entries.values() if e['type'] == 6)
        self.assertAlmostEqual(pcm / 1048576.0, 11.69, delta=0.02)   # docs/ASSETS.md
        self.assertAlmostEqual((ogg + stream) / 1048576.0, 5.52 + 15.14, delta=0.05)   # the same Ogg bytes as before D-176
        self.assertAlmostEqual(stream / 1048576.0, 10.99, delta=0.02)                  # the ten tracks of music_streams.py
        # the lanes that serve the streams: one 64 KiB block and a table of contents each (estimate; the log shows the real number)
        lanes = 10 * (64 * 1024 + 4096 + 200 * 32) / 1048576.0
        print(f'\nAUDIO RAM (English set): pcm {pcm / 1048576.0:.2f} MiB, Ogg in RAM {ogg / 1048576.0:.2f} MiB, '
              f'total {(pcm + ogg) / 1048576.0:.2f} MiB (was {(pcm + ogg + stream) / 1048576.0:.2f}); streamed from the pack {stream / 1048576.0:.2f} MiB '
              f'(lanes about {lanes:.2f} MiB of RAM, estimated); bytes the loader reads: {(pcm + ogg) / 11.8e6:.1f} s at 11.8 MB/s (estimated), '
              f'was {(pcm + ogg + stream) / 11.8e6:.1f} s')


if __name__ == '__main__':
    unittest.main()
