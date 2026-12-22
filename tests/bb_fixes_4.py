"""The repairs of the original's bugs of group 4 (graphics and loading; D-183), applied to the .bb text IN MEMORY so that a
test can compare the port with the original plus the repair. reference/ is never written.

Each repair is (file, line, old, new): line ``line`` of ``file`` must contain ``old`` exactly once (so a changed source is
noticed) and gets ``new`` instead.

OB-002 (bump mapping) has no entry: it adds a shader effect and changes no line of logic, and no test compares the renderer
with the .bb text.
"""
from pathlib import Path

SOURCE_DIR = Path(__file__).resolve().parents[1] / 'reference/original/scp087b-ee-v4.1/source'

# OB-004: game.bb:730 tests the undeclared `introskip` (always 0); the option is `skipintro` (game.bb:49, 761).
OB004 = ('game.bb', 730, 'introskip = False', 'skipintro = False')

REPAIRS = (OB004,)


def lines(name):
    """The lines of a .bb file (Windows-1252, CRLF), line 1 at index 0."""
    return (SOURCE_DIR / name).read_bytes().decode('cp1252').replace('\r', '').split('\n')


def repaired(name, repairs=REPAIRS):
    """``lines(name)`` with the repairs of that file applied."""
    out = lines(name)
    for file, number, old, new in repairs:
        if file != name:
            continue
        if out[number - 1].count(old) != 1:
            raise AssertionError(f'{file}:{number} is not the line the repair was written for: {out[number - 1]!r}')
        out[number - 1] = out[number - 1].replace(old, new)
    return out
