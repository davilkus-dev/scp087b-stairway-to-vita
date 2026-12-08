#!/usr/bin/env python3
"""Make the system boot image sce_sys/pic0.png (M6 step 6.6, D-154) and the LiveArea Start gate picture
sce_sys/livearea/contents/startup.png (M7 step 7.5 follow-up, D-158) from the original's scplogo.png.

The gate picture is the same logo, area-averaged straight to the gate size 280x158 (the previous startup.png's size and format, and
the pretty_livearea sample's: 280x158, 8-bit palette); 1280x720 -> 280x158 changes the aspect by 0.3 %, not visible.

pic0.png is what the system shows from the moment the player taps Start until the game draws its first frame. The game's
first frame (src/app/boot_sequence.cpp) draws the shared logo `gfx/scplogo.png.img` the same way, so the hand-over from
the system to the game does not flicker:

  * the original's GFX/scplogo.png (1280x720 RGBA, the SCP emblem with "SCP-087-B", drawn by game.bb:389-390 and 4302 / 4320)
    is read from reference/ (read-only, never written);
  * scaled to 960x540 with an area average (Pillow's BOX filter), the same filter family as the asset converter's
    "area average for every shrink" (D-124 item 2, tools/assets/resize.py), so the picture is the shipped logo texture;
  * centred on a black 960x544 canvas: two black lines above and two below (the run's overlay centres the 960x540 logo on the
    960x544 display the same way, game/run_overlay.cpp);
  * saved as an 8-bit palette PNG, like every other picture in sce_sys/ (the system's own pic0 reader takes 960x544, PNG, an
    indexed palette; the previous placeholder was the same format and 15 KB). Quantised to 256 colours, median cut.

Usage (from the repository root, Pillow needed; builds do not):  python3 tools/make_boot_image.py [--check]
--check only verifies that sce_sys/pic0.png is a 960x544 palette PNG under 1 MiB and startup.png a 280x158 one under 64 KiB, and
exits 1 if not (CI does not run it:
the file is checked in).
"""
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'reference/original/scp087b-ee-v4.1/GFX/scplogo.png'
TARGET = ROOT / 'sce_sys/pic0.png'
SCREEN = (960, 544)
PICTURE = (960, 540)     # the logo as the packs hold it (docs/ASSETS.md: scplogo.png 960x540)
MAX_BYTES = 1024 * 1024  # conservative: the previous placeholder was 15 KB
GATE = ROOT / 'sce_sys/livearea/contents/startup.png'
GATE_SIZE = (280, 158)
GATE_MAX_BYTES = 64 * 1024   # conservative: the previous gate picture was 5 KB


def build():
    logo = Image.open(SOURCE).convert('RGB')
    if logo.size != (1280, 720):
        raise SystemExit(f'unexpected scplogo.png size {logo.size}')
    scaled = logo.resize(PICTURE, Image.Resampling.BOX)
    canvas = Image.new('RGB', SCREEN, (0, 0, 0))
    canvas.paste(scaled, (0, (SCREEN[1] - PICTURE[1]) // 2))
    return canvas.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)


def build_gate():
    logo = Image.open(SOURCE).convert('RGB')
    if logo.size != (1280, 720):
        raise SystemExit(f'unexpected scplogo.png size {logo.size}')
    return logo.resize(GATE_SIZE, Image.Resampling.BOX).quantize(colors=256, method=Image.Quantize.MEDIANCUT,
                                                                 dither=Image.Dither.NONE)


def check_one(path, want_size, max_bytes):
    problems = []
    name = path.name
    with Image.open(path) as im:
        size_px, mode = im.size, im.mode
    if size_px != want_size:
        problems.append(f'size {size_px}, wanted {want_size}')
    if mode != 'P':
        problems.append(f'mode {mode}, wanted P (8-bit palette)')
    size = path.stat().st_size
    if size > max_bytes:
        problems.append(f'{size} bytes, over {max_bytes}')
    for line in problems:
        print(f'{name}:', line)
    print(f'{name} ok' if not problems else f'{name} NOT ok', f'({size_px[0]}x{size_px[1]} {mode}, {size} bytes)')
    return not problems


def check():
    ok = check_one(TARGET, SCREEN, MAX_BYTES)
    return check_one(GATE, GATE_SIZE, GATE_MAX_BYTES) and ok


if __name__ == '__main__':
    if '--check' in sys.argv[1:]:
        sys.exit(0 if check() else 1)
    build().save(TARGET, optimize=True)
    print(f'wrote {TARGET.relative_to(ROOT)}')
    build_gate().save(GATE, optimize=True)
    print(f'wrote {GATE.relative_to(ROOT)}')
    sys.exit(0 if check() else 1)
