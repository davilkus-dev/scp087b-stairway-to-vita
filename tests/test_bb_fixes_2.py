"""The repairs of group 2 of the original-bugs pass (sounds, D-181): OB-011, OB-014, OB-020, OB-040.

Every event trace here is compared line for line between the REPAIRED original (tests/bb_fixes_2.py applied in memory) and
the port's C++ (the harnesses of test_events_53 / test_events_54), then checked for the repair itself; each check fails on the
old port. The engine half (no distance falloff for the red-mist voice) is the REAL audio.cpp over a fake mixer
(tests/audio_engine_host.py). Nothing here ran on a Vita and no sound was heard.
"""
import shutil
import sys
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import audio_engine_host as host  # noqa: E402
import bb_fixes_2  # noqa: E402
import events_twin_53 as et53  # noqa: E402
import events_twin_54 as et54  # noqa: E402
import test_events_53 as t53  # noqa: E402
import test_events_54 as t54  # noqa: E402
from bb_interp import f32  # noqa: E402

ht = t53.ht
CAMERA = 3
SOUND_EMITTER = et53.SOUND_EMITTER


def original_text():
    return (ROOT / 'reference/original/scp087b-ee-v4.1/source/game.bb').read_bytes().decode('cp1252').replace('\r', '') \
        .split('\n')


class Patches(unittest.TestCase):
    def test_only_the_named_lines_change(self):
        before = original_text()
        after = bb_fixes_2.apply(before)
        self.assertEqual(len(before), len(after))
        changed = [n + 1 for n, (a, b) in enumerate(zip(before, after)) if a != b]
        self.assertEqual(changed, sorted(number for _bug, number, _old, _new in bb_fixes_2.FIXES))

    def test_a_moved_line_is_refused(self):
        with self.assertRaises(RuntimeError):
            bb_fixes_2.apply([''] + original_text())


@unittest.skipIf(host.CXX is None, 'no host C++ compiler')
class EnginePanOnly(unittest.TestCase):
    """OB-011: the voice is placed in 3D, and the game's volume is its only fade."""

    def test_no_falloff_pans_but_does_not_attenuate(self):
        host.run(r'''
            const auto near = [](float a, float b) { return a - b < 0.002f && b - a < 0.002f; };
            const float right10[3] = {10, 0, 0};   // the listener is at the origin looking along +z: this is to the right
            audio::Engine engine;
            Start(engine);
            const audio::ChannelId faded = engine.PlaySoundAt(2, right10);
            engine.SoundNoFalloff(2);
            const audio::ChannelId flat = engine.PlaySoundAt(2, right10);
            engine.ChannelVolume(faded, 0.5f);
            engine.ChannelVolume(flat, 0.5f);
            engine.EndTick();
            fake::step(2);
            CHECK(fake::voices.size() == 2);
            const fake::VoiceState &a = fake::voices[1];
            const fake::VoiceState &b = fake::voices[2];
            CHECK(near(a.volume, 127.0f / 255.0f / 10.0f));   // unchanged: min / distance
            CHECK(near(b.volume, 127.0f / 255.0f));           // the channel volume alone
            CHECK(near(b.left, 0.0f) && near(b.right, 1.0f)); // still panned
            // a moved listener recomputes the pan and still adds no fade
            audio::ListenerPose far;
            far.pos[0] = 20.0f; // the source is now 10 units to the left
            engine.SetListener(far);
            engine.EndTick();
            fake::step(2);
            CHECK(near(b.volume, 127.0f / 255.0f));
            CHECK(near(b.left, 1.0f) && near(b.right, 0.0f));
            (void)faded;
        ''')

    def test_the_game_marks_the_two_voice_sounds_only(self):
        text = (ROOT / 'src/game/sounds.cpp').read_text()
        marked = [line.strip() for line in text.split('\n') if 'audio.SoundNoFalloff(' in line]
        self.assertEqual(marked, ['audio.SoundNoFalloff(out.SoundSFX);', 'audio.SoundNoFalloff(out.SoundSFXReverb);'])


class SmallEvents(t53.Base):
    """OB-011 (ACT_173), OB-014 (ACT_LOCK), OB-020 (ACT_MENTAL_TRAP) in the harness of test_events_53."""

    def test_ob011_173_emits_the_3d_copies(self):
        trace = self.compare(t53.single_script('173', 12, 'peaceful', 1), '173')
        emitted = {int(x.split()[1]) for x in trace if x.startswith('EmitSound ')}
        self.assertIn(et53.sound_value('SoundSFX'), emitted)
        self.assertIn(et53.sound_value('SoundSFXReverb'), emitted)
        self.assertNotIn(et53.sound_value('DontlookSFX'), emitted)
        self.assertNotIn(et53.sound_value('DontlookSFXReverb'), emitted)

    def test_ob014_lock_emits_its_3d_sounds(self):
        trace = self.compare(t53.single_script('LOCK', 12, 'peaceful', 1), 'LOCK')
        door = None
        sounds = {}
        for line in trace:
            w = line.split()
            if w[0] == 'CreateCube' and door is None:
                door = int(w[1])
            if w[0] in ('PlaySound', 'EmitSound'):
                sounds.setdefault(int(w[1]), []).append((w[0], int(w[2]) if w[0] == 'EmitSound' else None))
        a17, a18 = et53.sound_value('AmbientSFX', 17), et53.sound_value('AmbientSFX', 18)
        step = et53.sound_value('loudstepsound')
        self.assertEqual(set(sounds[a17]), {('EmitSound', SOUND_EMITTER)})        # 4863
        self.assertEqual(set(sounds[a18]), {('EmitSound', door)})                 # 4861 and 4869
        self.assertGreaterEqual(len(sounds[a18]), 2)
        self.assertEqual(set(sounds[step]), {('EmitSound', SOUND_EMITTER)})       # 4872

    # -- OB-020 ------------------------------------------------------------------------------------------------------
    FLOOR = 12
    OBJ = 100  # the trap's enemy model is the first entity a scenario creates

    def mental_script(self, stages, seed=5):
        """`stages`: (distance of the player from the enemy along x, ticks, floor). The enemy is visible on every tick."""
        salt = next(s for s in range(1000) if ((ht.mix(s, self.OBJ, CAMERA, 1) >> 7) & 7) < 5)
        floory = float(-1 - (self.FLOOR - 1) * 2)
        lines = ['reset', f'rng {seed}', f'fl {self.FLOOR} {t53.ACT["MENTAL_TRAP"]} 1', f'floor {self.FLOOR}', f'salt {salt}']
        for distance, ticks, floor in stages:
            # the even floor's spawn (0.5, FloorY-0.5+0.2, -10), game.bb:3050
            pos = (0.5 + distance, floory - 0.3, -10.0)
            lines += [f'floor {floor}', 'player ' + t53.v3(pos), 'camera ' + t53.v3((pos[0], pos[1] + 0.58, pos[2]))]
            for _ in range(ticks):
                lines += ['tick', f'show {self.FLOOR}']
        lines.append('state')
        return lines

    def both(self, lines):
        """(the unrepaired original's trace, the repaired original's trace which equals the C++ trace)"""
        with mock.patch.object(bb_fixes_2, 'apply', list):
            twin = et53.EventsTwin()
        twin.reset53()
        return list(twin.run(lines)), self.compare(lines, 'mental trap')

    @staticmethod
    def stings(trace):
        """[(tick, index of HorrorSFX)]"""
        ids = {et53.sound_value('HorrorSFX', k): k for k in range(3)}
        tick, out = 0, []
        for line in trace:
            w = line.split()
            if w[0] == 'TICK':
                tick = int(w[1])
            elif w[0] == 'PlaySound' and int(w[1]) in ids:
                out.append((tick, ids[int(w[1])]))
        return out

    @staticmethod
    def draws(trace):
        return [x for x in trace if x.startswith('Rand ')]

    def test_ob020_the_sting_waits_for_the_enemy_to_be_close(self):
        for seed in (1, 2, 3, 4, 5, 6):
            lines = self.mental_script([(6.0, 5, 12), (1.6, 3, 12), (1.0, 5, 12), (6.0, 3, 12), (1.0, 3, 12)], seed)
            old, new = self.both(lines)
            drawn = int(self.draws(old)[0].split()[3])
            self.assertEqual(self.stings(old), [(1, drawn)])     # the bug: at the first sight, 6 units away
            self.assertEqual(self.stings(new), [(9, drawn)])     # once, on the first tick within 1.5
            self.assertEqual(self.draws(old), self.draws(new))   # the same draws: the sequence does not move

    def test_ob020_close_at_the_first_sight_is_as_before(self):
        old, new = self.both(self.mental_script([(1.0, 4, 12)]))
        self.assertEqual(self.stings(old), self.stings(new))
        self.assertEqual([t for t, _k in self.stings(new)], [1])

    def test_ob020_never_close_is_silent_with_the_same_draws(self):
        old, new = self.both(self.mental_script([(6.0, 5, 12), (6.0, 2, 13)]))
        self.assertEqual(len(self.stings(old)), 1)
        self.assertEqual(self.stings(new), [])
        self.assertEqual(self.draws(old), self.draws(new))
        self.assertIn(f'FT {self.FLOOR} {t53.ACT["MENTAL_TRAP"]} 0', new)  # the event still ends as the player leaves


class SetPieces(unittest.TestCase):
    """OB-011 (ACT_173_2), OB-014 (ACT_ENDING_2), OB-040 (ACT_TRANSITION) in the harness of test_events_54."""
    compare = t54.SetPiecesProof.compare

    @classmethod
    def setUpClass(cls):
        t54.SetPiecesProof.setUpClass.__func__(cls)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_ob011_173_2_emits_the_3d_copies(self):
        lines, trace = t54.scenario_173_2(1, 70)
        cpp = self.compare('ob011', lines, trace)
        emitted = {x.split()[1] for x in cpp if x.startswith('EmitSound ')}
        ids = et54.SOUND_IDS
        self.assertIn(str(ids['SoundSFX']), emitted)
        self.assertIn(str(ids['SoundSFXReverb']), emitted)
        self.assertNotIn(str(ids['DontlookSFX']), emitted)
        self.assertNotIn(str(ids['DontlookSFXReverb']), emitted)

    def test_ob014_ending_emits_the_wall_sound(self):
        lines, trace = t54.scenario_ending_2(1)
        cpp = self.compare('ob014', lines, trace)
        ambient2 = str(et54.SOUND_ARRAYS['AmbientSFX'][0] + 1)
        self.assertEqual([x for x in cpp if x.startswith(f'PlaySound {ambient2} ')], [])
        self.assertEqual(len([x for x in cpp if x.startswith(f'EmitSound {ambient2} ')]), 1)

    def test_ob040_the_transition_music_fades(self):
        lines, trace = t54.scenario_transition(1)
        cpp = self.compare('ob040', lines, trace)
        fade = [x.split()[2] for x in cpp if x.startswith('ChannelVolume 11 ')]
        self.assertEqual(len(fade), 59)
        self.assertEqual(fade, [et54.hx(f32((460 - ft) / 60)) for ft in range(402, 461)])


if __name__ == '__main__':
    unittest.main()
