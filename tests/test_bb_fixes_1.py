"""The repairs of group 1 (ending and credits, D-180): what each one changes, and that it changes nothing else.

The compiled port (the harnesses of test_events_54 and test_hunt_loop) runs the same scripts as the twin of the UNTOUCHED
original (bb_fixes_1.without_fixes). The two traces must differ in the repaired lines only, so every test here fails on the
port as it was before the repair; equal random draws (same calls, same results) also show that the sequence did not move.
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_fixes_1  # noqa: E402
import events_twin_54 as et  # noqa: E402
import hunt_twin  # noqa: E402
import test_events_54 as t54  # noqa: E402  (modules, not classes: unittest must not collect their tests twice)
import test_hunt_loop as thl  # noqa: E402

RAND_ZERO = 'Rand 0 0 0'                    # the original's Rand(-0.3,0.3)
RND_SHAKE = 'Rnd be99999a 3e99999a '        # Rnd(-0.3, 0.3)
STILL = 'TurnEntity 3 00000000 00000000 00000000'


class Endings(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        t54.SetPiecesProof.setUpClass()
        cls.proof = t54.SetPiecesProof('compare')
        cls.runs = {}
        for name, scenario in (('ending', t54.scenario_ending), ('ending_2', t54.scenario_ending_2)):
            lines, twin_trace = scenario(1)
            port = cls.proof.compare(f'fix_{name}', lines, twin_trace)
            with bb_fixes_1.without_fixes():
                original = et.EventsTwin().run(lines)
            cls.runs[name] = (original, port)

    @classmethod
    def tearDownClass(cls):
        t54.SetPiecesProof.tearDownClass()

    def test_ob_005_the_camera_shake_moves_and_draws_as_often(self):
        original, port = self.runs['ending_2']

        def draws(trace):
            return [x for x in trace if x.startswith(('Rand ', 'Rnd '))]

        a, b = draws(original), draws(port)
        self.assertEqual(len(a), len(b))
        changed = [(x, y) for x, y in zip(a, b) if x != y]
        self.assertGreater(len(changed), 150)          # the scenario runs some 65 ticks of the fade, three draws each
        for x, y in changed:
            self.assertEqual(x, RAND_ZERO)
            self.assertTrue(y.startswith(RND_SHAKE), y)
        turns_a = [x for x in original if x.startswith('TurnEntity 3 ')]
        turns_b = [x for x in port if x.startswith('TurnEntity 3 ')]
        self.assertEqual(len(turns_a), len(turns_b))
        moved = [y for x, y in zip(turns_a, turns_b) if x != y]
        self.assertEqual(len(changed), 3 * len(moved))
        self.assertEqual({x for x, y in zip(turns_a, turns_b) if x != y}, {STILL})
        self.assertNotIn(STILL, moved)

    def test_ob_006_and_ob_041_the_bell_passes_blur_the_last_view(self):
        original, port = self.runs['ending_2']
        bell = [k for k, x in enumerate(port) if x == 'UpdateBlur 3f666666']         # 0.7 + 200 / 1000
        self.assertEqual(len(bell), 5620 - 5500)
        self.assertNotIn('UpdateBlur 40400000', port)                                # the camera's handle
        for k in bell:
            self.assertNotEqual(port[k - 1], 'Cls')                                  # no black copy in the history
            self.assertEqual(port[k + 1:k + 4], ['UpdateWorld', 'RenderWorld', 'Flip'])

        def rest(trace):
            return [x for x in trace if not x.startswith(('Rand ', 'Rnd ', 'TurnEntity 3 '))]

        # nothing else differs: the original without its 120 `Cls` and with the new power is the port
        expected = rest(original)
        for k in reversed([k for k, x in enumerate(expected) if x == 'UpdateBlur 40400000']):
            self.assertEqual(expected[k - 1], 'Cls')
            expected[k] = 'UpdateBlur 3f666666'
            del expected[k - 1]
        self.assertEqual(expected, rest(port))

    def test_ob_016_the_first_ending_fades_the_second_sound_channel(self):
        original, port = self.runs['ending']
        fades = [x for x in port if x.startswith('ChannelVolume 14 ')]               # SoundChannelReverb
        self.assertGreater(len(fades), 250)                                          # FloorTimer 3500 .. 3799
        self.assertFalse([x for x in port if x.startswith('ChannelVolume 0 ')])
        self.assertEqual([x.replace('ChannelVolume 0 ', 'ChannelVolume 14 ') for x in original], port)


class Death(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        thl.HuntLoopProof.setUpClass()
        cls.proof = thl.HuntLoopProof('compare')

    @classmethod
    def tearDownClass(cls):
        thl.HuntLoopProof.tearDownClass()

    def test_ob_016_death_fades_the_second_sound_channel(self):
        lines = thl.death_script(1, 'upper', 2)
        port = self.proof.compare('fix_death', lines)
        with bb_fixes_1.without_fixes():
            original = hunt_twin.Twin().run(lines)
        fades = [x for x in port if x.startswith('ChannelVolume 14 ')]
        self.assertEqual(len(fades), 88)                                             # KillTimer 2 .. 89
        self.assertEqual([x.replace('ChannelVolume 0 ', 'ChannelVolume 14 ') for x in original], port)


if __name__ == '__main__':
    unittest.main()
