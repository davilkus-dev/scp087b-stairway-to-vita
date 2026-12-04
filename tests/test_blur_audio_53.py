"""M5 step 5.3: how often does ACT_BLUR (game.bb:5169-5171) call EmitSound? Host model over the step 4.3 twin
(tests/audio_engine_port.py): the channel table, the mirror and the audio side's apply.

    If Not ChannelPlaying(SoundChannel) Then SoundChannel = EmitSound(eyekillerSFX, CurrEnemy\\collider)

One tick = BLUR's three lines, then the publish; the control thread applies the published commands before the next tick
(it polls every 4 ms, a tick is 16.7 ms). The voice lasts the Ogg's length (eyekiller.ogg: 26.609 s = 1597 ticks) unless
the mixer gives no voice (then the worker marks the channel ended at once). Run directly for the report."""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(__file__))
import audio_engine_port as ap  # noqa: E402

VOICE_TICKS = 1597


def run(ticks=300, entity_alive=True, play_fails=False, queue_full=False):
    q = ap.CommandQueue()
    m = ap.Mirror()
    table = ap.ChannelTable(m)
    side = ap.AudioSide(q, m)
    channel = 0
    emit_calls = play_calls = refused = 0
    started_tick = {}  # slot -> tick the voice started
    reads = []         # (tick, ChannelPlaying value at the BLUR test)
    first_false_after_start = None
    for tick in range(ticks):
        playing = table.is_playing(channel)
        reads.append((tick, playing))
        if not playing:
            if channel and first_false_after_start is None:
                first_false_after_start = tick
            emit_calls += 1                                   # EmitSound(...)
            if entity_alive:                                  # SoundScene::EmitSound: scene.Alive(entity)
                play_calls += 1                               # Engine::PlaySoundAt -> StartChannel
                ch = table.allocate(1)
                if ch == 0:
                    channel = 0
                else:
                    ok = False if queue_full else q.push(dict(op='play', slot=ap.slot_of(ch), serial=ap.serial_of(ch),
                                                              volume255=255))
                    if not ok:
                        table.release(ch)
                        refused += 1
                        channel = 0
                    else:
                        channel = ch
                        started_tick[ap.slot_of(ch)] = tick
            else:
                channel = 0
        q.publish()
        side.drain()                                          # the control thread, before the next tick
        for slot, a in list(side.active.items()):
            if play_fails:
                side.end_voice(slot)                          # Engine::Play: mixer_.Play gave voice 0
            elif tick + 1 - started_tick.get(slot, 0) >= VOICE_TICKS:
                side.end_voice(slot)                          # Engine::Reap
    return dict(emit=emit_calls, play=play_calls, refused=refused, noslot=table.no_slot, high_water=q.high_water,
                first_false=first_false_after_start, reads=reads, voices_started=side.voices_started)


class BlurAudio53(unittest.TestCase):
    def test_in_place_and_far_play_once(self):
        # Far away or in place makes no difference to the channel: the voice plays on (SoLoud keeps inaudible voices).
        for _ in ("in place", "falling far away"):
            r = run(300)
            self.assertEqual(r['emit'], 1)
            self.assertEqual(r['play'], 1)
            self.assertTrue(all(p for t, p in r['reads'] if t >= 1))   # started in tick n, reads true in tick n+1

    def test_channel_reads_true_next_tick(self):
        r = run(3)
        self.assertEqual([p for _, p in r['reads']], [False, True, True])

    def test_voice_ends_after_the_ogg(self):
        r = run(VOICE_TICKS + 5)
        self.assertEqual(r['emit'], 2)   # once at tick 0, once when the 26.6 s voice is over

    def test_failed_voice_replays_every_tick(self):
        r = run(300, play_fails=True)
        self.assertEqual(r['emit'], 300)
        self.assertEqual(r['play'], 300)

    def test_dead_entity_calls_emit_but_plays_nothing(self):
        r = run(300, entity_alive=False)
        self.assertEqual(r['emit'], 300)
        self.assertEqual(r['play'], 0)

    def test_refused_play_retries_every_tick(self):
        r = run(300, queue_full=True)
        self.assertEqual(r['emit'], 300)
        self.assertEqual(r['refused'], 300)


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'report':
        for name, kw in (("eyekiller in place (alive, voice plays)", {}),
                         ("falling far away (alive, voice plays: distance does not end a voice)", {}),
                         ("mixer gives no voice (playFailed)", dict(play_fails=True)),
                         ("command ring full (refused)", dict(queue_full=True)),
                         ("CurrEnemy\\collider dead", dict(entity_alive=False))):
            r = run(300, **kw)
            print("%-72s EmitSound %3d  PlaySoundAt %3d  refused %3d  ring high-water %d  voices started %d" % (
                name, r['emit'], r['play'], r['refused'], r['high_water'], r['voices_started']))
    else:
        unittest.main()
