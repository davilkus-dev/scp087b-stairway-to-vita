#!/usr/bin/env python3
"""Check and tabulate the baked fonts of a finished build (test tool, never part of the build).

    python3 tools/assets build                      # writes build/assets
    python3 tests/font_report.py [--out build/assets]

Re-reads ``game.pak``, runs the independent reader (tests/font_reader.py) on every ``font`` entry,
cross-checks the numbers with ``manifest.json``, prints them, and draws test strings the way the
engine will (pen position, glyph offsets, advances) into PNG files in ``<out>/font_test/``:

* ``pretext_paused.png``  "PAUSED" with the sign font,
* ``pretext_152.png``     "152" centred on a 512x512 sign, ``Text(256, 256, "152", True, True)``,
  with the bounding box of the inked pixels printed in sign coordinates,
* ``pretext_atlas_mip0.png`` and ``..._mip3.png``   the sign font atlas (mip 3 is the last level
  guaranteed free of bleed),
* ``courier_hud.png``     the pause screen's HUD lines with the HUD font.

Exit code 1 on any problem. Pillow only writes the PNG files.
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import pack  # noqa: E402
import font_reader  # noqa: E402

INK = (0, 0, 16)        # Blitz draws black text as RGB(0,0,16): gxfont.cpp:35


def save_a8(path, canvas, w, h, ink=INK, paper=(235, 235, 235)):
    from PIL import Image
    im = Image.new('RGB', (w, h), paper)
    px = im.load()
    for y in range(h):
        for x in range(w):
            a = canvas[y * w + x]
            if a:
                px[x, y] = tuple((p * (255 - a) + c * a + 127) // 255 for p, c in zip(paper, ink))
    im.save(path)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, default=ROOT / 'build/assets')
    args = ap.parse_args(argv)
    manifest = json.loads((args.out / 'manifest.json').read_text(encoding='ascii'))
    by_manifest = {(e['pack'], e['path']): e for e in manifest['entries']}
    _, entries = pack.read_pack(args.out / 'game.pak')
    shots = args.out / 'font_test'
    shots.mkdir(exist_ok=True)
    problems, fonts = [], {}
    for e in entries:
        if e['type'] != pack.TYPE_FONT:
            continue
        m = by_manifest[('game', e['path'])]
        try:
            f = font_reader.read_entry(e['data'], (e['meta0'], e['meta1']))
        except font_reader.FontFormatError as exc:
            problems.append(f"{e['path']}: {exc}")
            continue
        fonts[e['path']] = f
        for key, want in (('ppem', f.ppem), ('cell_height', f.cell_height), ('ascent', f.ascent),
                          ('descent', f.descent), ('internal_leading', f.internal_leading),
                          ('glyphs', f.glyph_count), ('atlas_width', f.atlas_w),
                          ('atlas_height', f.atlas_h), ('mips', f.mips),
                          ('bleed_free_mips', f.bleed_free_mips),
                          ('antialiased', f.antialiased), ('size', len(e['data']))):
            if m[key] != want:
                problems.append(f"{e['path']}: manifest {key} {m[key]} != entry {want}")
        print(f"{e['path']}: LoadFont {m['load_height']} -> em {f.ppem} px ({m['vertical_metrics_from']}), "
              f"FontHeight {f.cell_height} = ascent {f.ascent} + descent {f.descent}, "
              f"internal leading {f.internal_leading}, {f.glyph_count} glyphs ({m['chars']}), "
              f"atlas {f.atlas_w}x{f.atlas_h} A8, {f.mips} mip(s), bleed-free levels 0-"
              f"{f.bleed_free_mips}, {len(e['data'])} bytes ({len(e['data']) / 2**20:.3f} MiB), "
              f"{'antialiased' if f.antialiased else '1-bit coverage'}")
        print(f"    StringWidth: " + ', '.join(
            f'{s!r} {f.string_width(s)}' for s in ('PAUSED', 'YOU DIED', '123', 'Press ESC to continue')
            if all(ord(c) in f.glyphs for c in s)))
    for name in ('gfx/pretext.ttf.f128', 'gfx/courier.ttf.f18'):
        if name not in fonts:
            problems.append(f'{name}: not in game.pak')
    from PIL import Image
    pre = fonts.get('gfx/pretext.ttf.f128')
    if pre:
        canvas, box = font_reader.render(pre, 'PAUSED', 20, 20, False, False, 460, 168)
        save_a8(shots / 'pretext_paused.png', canvas, 460, 168)
        print(f'PAUSED at Text(20, 20): ink box {box}, StringWidth {pre.string_width("PAUSED")}')
        canvas, box = font_reader.render(pre, '152', 256, 256, True, True, 512, 512)
        save_a8(shots / 'pretext_152.png', canvas, 512, 512)
        x, y = font_reader.text_origin(pre.string_width('152'), pre.cell_height, 256, 256, True, True)
        print(f'Text(256, 256, "152", True, True): StringWidth {pre.string_width("152")}, '
              f'FontHeight {pre.cell_height}, top-left ({x}, {y}); inked pixels x {box[0]}..{box[2] - 1}, '
              f'y {box[1]}..{box[3] - 1} (box {box[2] - box[0]} x {box[3] - box[1]}, '
              f'centre ({(box[0] + box[2]) / 2}, {(box[1] + box[3]) / 2}))' if box else '152: no ink')
        for k in (0, 3):
            data, w, h = pre.levels[k]
            Image.frombytes('L', (w, h), data).save(shots / f'pretext_atlas_mip{k}.png')
    hud = fonts.get('gfx/courier.ttf.f18')
    if hud:
        lines = ('Press ESC to continue', 'Press SPACEBAR to quit',
                 'Press +/- to change mouse sensitivity', "Can't pause on this floor")
        canvas = bytearray(420 * 100)
        for i, s in enumerate(lines):
            c, _ = font_reader.render(hud, s, 8, 4 + i * 22, False, False, 420, 100)
            canvas = bytearray(max(a, b) for a, b in zip(canvas, c))
        save_a8(shots / 'courier_hud.png', canvas, 420, 100)
    for p in problems:
        print('[ERROR]', p, file=sys.stderr)
    if not problems:
        print(f'[OK] fonts re-read; pictures in {shots}')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
