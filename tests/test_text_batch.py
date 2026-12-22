"""D-189: text is drawn in runs, not one draw call per letter, and the picture is the same.

tests/text_batch/harness.cpp compiles the real painter, draw2d, menu toolkit and screens, run HUD and debug overlay for
the host against a GL stub, with the four baked fonts and both string tables, and compares every triangle (position, UV,
program, atlas, tint, edge rule, blend, order) with what one draw call per letter gives. It says nothing about vitaGL or
the GPU: that the Vita shows the same picture is the owner's check.

SHOW_TEXT_BATCH=1 prints the draw calls before and after per screen, for the PR text.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
try:
    from assets import fonts
except ImportError:  # Pillow is missing
    fonts = None

PRETEXT = ROOT / 'reference/original/scp087b-ee-v4.1/GFX/Pretext.TTF'
LIBERATION = ROOT / 'tools/font_sources/liberation_mono/LiberationMono-Regular.ttf'
COMPILER = shutil.which('g++')
DRAW_TEXT = '_ZN7painter8DrawTextERKN6render4FontEPKciiRKNS_5ColorE'
SOURCES = [
    'src/engine/render/painter.cpp', 'src/engine/render/draw2d.cpp', 'src/engine/ui/ui_renderer.cpp',
    'src/engine/ui/page.cpp', 'src/engine/ui/screen.cpp', 'src/engine/assets/font_entry.cpp',
    'src/core/string_table.cpp', 'src/core/save_data.cpp', 'src/app/screen_registry.cpp',
    'src/game/run_overlay.cpp', 'src/game/act.cpp', 'src/debug/debug_overlay.cpp',
    'src/game/debug_rules.cpp', 'src/game/event_floors.cpp', 'src/game/events/event_debug.cpp',
    'src/game/generation.cpp', 'src/core/blitz_primitives.cpp',
]


@unittest.skipUnless(fonts is not None and COMPILER and PRETEXT.is_file(), 'needs Pillow, g++ and reference/')
class TestTextBatch(unittest.TestCase):
    def test_same_triangles_fewer_draw_calls(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            baked = [(PRETEXT, 128, 'gfx/pretext.ttf', [chr(c) for c in range(32, 123)]),
                     (LIBERATION, 18, 'gfx/courier.ttf', fonts.char_set('gfx/courier.ttf', {}))]
            baked += [(LIBERATION, size, 'gfx/menu.ttf', fonts.char_set('gfx/menu.ttf', {}))
                      for size in fonts.MENU_SIZES]
            for source, size, key, chars in baked:
                made = fonts.convert(source.read_bytes(), size, key, chars)
                name = fonts.entry_path(key, size).split('/', 1)[1]
                (tmp / name).write_bytes(made['data'])
                (tmp / (name + '.meta')).write_text(f"{made['width']} {made['height']}")

            program = tmp / 'harness'
            screens = sorted(str(p) for p in (ROOT / 'src/app/screens').glob('*.cpp'))
            command = [COMPILER, '-std=c++17', '-O1', '-fno-lto',
                       '-I', str(ROOT / 'tests/text_batch'), '-I', str(ROOT / 'src'),
                       str(ROOT / 'tests/text_batch/harness.cpp')] + [str(ROOT / s) for s in SOURCES] + screens
            command += [f'-Wl,--wrap={DRAW_TEXT}', '-o', str(program)]
            built = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(built.returncode, 0, built.stderr[-4000:])
            ran = subprocess.run([str(program), str(ROOT), str(tmp)], capture_output=True, text=True)

        lines = ran.stdout.splitlines()
        self.assertEqual(ran.returncode, 0, lines[-3:] + [ran.stderr[-2000:]])
        self.assertEqual(lines[-1], 'OK')
        counts = {name: (int(before), int(after), int(glyphs))
                  for _, name, before, after, glyphs in (line.split() for line in lines[:-1])}
        if os.environ.get('SHOW_TEXT_BATCH'):
            for name, (before, after, glyphs) in counts.items():
                print(f'{name:44} before {before:5}  after {after:4}  letters {glyphs:5}')
        for language in ('en', 'ru'):
            before, after, glyphs = counts[f'screen:credits:{language}:densest']
            self.assertGreater(glyphs, 500)
            self.assertLess(after, 30)
            self.assertLess(counts[f'screen:main_menu:{language}:first'][1], 20)


if __name__ == '__main__':
    unittest.main()
