# Stairwell Type (the port's sign font)

The font of the floor signs, "PAUSED" and "YOU DIED" (D-193). It ships in place of the original's `GFX/Pretext.TTF`, which has no licence
that allows shipping it ([docs/LICENCE_REPORT.md](../../../docs/LICENCE_REPORT.md)).

| | |
|---|---|
| Font | Stairwell Type Regular 1.000, characters 32-126 |
| Made by | `python3 tools/make_sign_font.py` (standard library only; the same script writes the same bytes, `tests/test_sign_font.py`) |
| Copyright | 2026 Davilkus Games |
| Licence | SIL Open Font License 1.1, full text in `OFL.txt` (**proposed**: the owner decides with D-193) |

**How it is drawn.** Every letter is a skeleton of our own, written in the script as numbers (pen strokes with a radius). The script melts it: the pen
wobbles, the ink is blurred and cut at a threshold, the outline drifts with a seeded noise; then strokes starve (waste to a hair and vanish) or are
bitten, at places that are also numbers per letter. No outline or bitmap of another font is read. Only the metrics (em, ascent, descent, advance widths, side overhangs) are those of the font it
replaces, so that every text sits where it did. The outlines are fine polygons made for the size the game uses (100 pixels per em).

To change a letter, edit its numbers in the script, run it, then run `docs/research/sign_font/make_pictures.py` and look at the pictures.
Used offline only: `tools/assets/fonts.py` bakes it into `gfx/pretext.ttf.f128` (the entry keeps the name the game asks for). The TTF is not in the VPK.
