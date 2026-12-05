"""Tests of tools/check_strings.py (M6 step 6.1, plan section 16): the build stops when a key is missing in either
language, when the placeholders differ, or when a character is not baked in the font that draws it."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import check_strings as cs  # noqa: E402
import draw2d_port as d2  # noqa: E402

STRINGS = ROOT / 'assets' / 'strings'


def run_tool(en, ru, *extra):
    """Runs the tool on two scratch files; returns (exit status, stderr, stdout)."""
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp) / 'en.txt').write_bytes(en)
        (Path(tmp) / 'ru.txt').write_bytes(ru)
        done = subprocess.run([sys.executable, str(ROOT / 'tools' / 'check_strings.py'), '--dir', tmp, *extra],
                              capture_output=True, text=True)
        return done.returncode, done.stderr, done.stdout


class TestShippedFiles(unittest.TestCase):
    def test_the_shipped_tables_pass(self):
        done = subprocess.run([sys.executable, str(ROOT / 'tools' / 'check_strings.py')], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn('ok:', done.stdout)

    def test_same_keys_in_both_languages_and_the_menu_keys_exist(self):
        en = cs.parse((STRINGS / 'en.txt').read_bytes())
        ru = cs.parse((STRINGS / 'ru.txt').read_bytes())
        self.assertEqual(set(en), set(ru))
        for key in ('ui.prompt.select', 'ui.prompt.back', 'ui.prompt.navigate', 'ui.menu.play', 'ui.menu.multiplayer',
                    'ui.menu.settings', 'ui.menu.credits', 'ui.menu.manual', 'ui.yes', 'ui.no'):
            self.assertIn(key, en)
        self.assertTrue(any(0x400 <= ord(c) <= 0x4FF for c in ru['ui.menu.play']))       # real Russian

    def test_the_parser_agrees_with_the_twin_of_the_c_plus_plus_one(self):
        for lang in ('en', 'ru'):
            data = (STRINGS / f'{lang}.txt').read_bytes()
            ours = {k: cs.expand(v) for k, v in cs.parse(data).items()}
            theirs = d2.parse_table(data)          # {enter} -> Cross, {back} -> Circle, as the check counts them
            self.assertEqual(ours, theirs, lang)

    def test_every_symbol_placeholder_is_known_to_both_parsers(self):
        self.assertEqual(set(cs.PLACEHOLDER_SYMBOLS), set(d2.PLACEHOLDERS))
        for name, symbol in cs.PLACEHOLDER_SYMBOLS.items():
            if name in d2.FIXED_PLACEHOLDERS:
                self.assertEqual(symbol, d2.FIXED_PLACEHOLDERS[name], name)


class TestProblemsAreCaught(unittest.TestCase):
    BASE_EN = b'ui.a = Hello\nui.b = Press {enter}\nprompt.c = Hi {start}\n'
    BASE_RU = 'ui.a = Привет\nui.b = Нажмите {enter}\nprompt.c = Привет {start}\n'.encode('utf-8')

    def test_a_clean_pair_passes(self):
        self.assertEqual(run_tool(self.BASE_EN, self.BASE_RU)[0], 0)

    def test_a_key_missing_in_russian_fails_and_is_named(self):
        status, err, _ = run_tool(self.BASE_EN, 'ui.a = Привет\nprompt.c = Привет {start}\n'.encode('utf-8'))
        self.assertEqual(status, 1)
        self.assertIn("ru.txt: missing key 'ui.b'", err)
        self.assertIn('en.txt', err.split("missing key 'ui.b'")[1].split('\n')[0])     # and says where it is

    def test_a_key_missing_in_english_fails_and_is_named(self):
        status, err, _ = run_tool(b'ui.a = Hello\n', self.BASE_RU[:self.BASE_RU.index(b'ui.b')] + b'ui.b = X\n')
        self.assertEqual(status, 1)
        self.assertIn("en.txt: missing key 'ui.b'", err)

    def test_a_differing_placeholder_fails(self):
        status, err, _ = run_tool(self.BASE_EN, 'ui.a = Привет\nui.b = Нажмите {back}\nprompt.c = Привет {start}\n'
                                  .encode('utf-8'))
        self.assertEqual(status, 1)
        self.assertIn("'ui.b': the placeholders differ", err)
        status, err, _ = run_tool(self.BASE_EN, 'ui.a = Привет\nui.b = Нажмите\nprompt.c = Привет {start}\n'
                                  .encode('utf-8'))
        self.assertEqual(status, 1)

    def test_an_empty_value_fails(self):
        status, err, _ = run_tool(self.BASE_EN, 'ui.a = \nui.b = Нажмите {enter}\nprompt.c = Привет {start}\n'
                                  .encode('utf-8'))
        self.assertEqual(status, 1)
        self.assertIn("'ui.a' is empty", err)

    def test_a_character_that_is_not_baked_fails_per_font(self):
        # a menu key may use any menu symbol, a HUD key only Cross, Circle and Start; neither font has Chinese
        status, err, _ = run_tool(b'ui.a = \xe4\xb8\xad\n', 'ui.a = Д\n'.encode('utf-8'))
        self.assertEqual(status, 1)
        self.assertIn('menu font does not bake', err)
        status, err, _ = run_tool(b'prompt.a = {triangle} Go\n', b'prompt.a = {triangle} Go\n')
        self.assertEqual(status, 1)                                  # the HUD font has no Triangle symbol
        self.assertIn('hud font does not bake', err)
        status, _, _ = run_tool(b'ui.a = {triangle} {select} {l} {r} {dpad} {stick} Go\n',
                                b'ui.a = {triangle} {select} {l} {r} {dpad} {stick} Go\n')
        self.assertEqual(status, 0)                                  # the menu font has them all
        status, _, _ = run_tool('ui.a = «x» … — №\n'.encode('utf-8'), 'ui.a = «x» … — №\n'.encode('utf-8'))
        self.assertEqual(status, 0)

    def test_parse_errors_name_the_file_and_line(self):
        for bad, text in ((b'ui.a = {nope}\n', 'unknown placeholder'), (b'ui.a = 1\nui.a = 2\n', 'duplicate key'),
                          (b'ui.a\n', "no '='"), (b'Bad = 1\n', 'bad key'), (b'ui.a = \xff\n', 'UTF-8')):
            status, err, _ = run_tool(bad, bad)
            self.assertNotEqual(status, 0, bad)
            self.assertIn('en.txt:', err)
            self.assertIn(text, err)

    def test_the_stamp_is_written_only_on_success(self):
        with tempfile.TemporaryDirectory() as tmp:
            stamp = Path(tmp) / 'ok.stamp'
            self.assertEqual(run_tool(self.BASE_EN, self.BASE_RU, '--stamp', str(stamp))[0], 0)
            self.assertTrue(stamp.is_file())
            stamp.unlink()
            self.assertEqual(run_tool(b'ui.a = x\n', b'', '--stamp', str(stamp))[0], 1)
            self.assertFalse(stamp.exists())


if __name__ == '__main__':
    unittest.main()
