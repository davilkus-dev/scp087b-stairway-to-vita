"""The repairs of the original's bugs, group 1 (ending and credits; D-127, D-180), applied to the `.bb` text IN MEMORY.

The host twins interpret the original source and the port must match them line for line. Where the port repairs a bug of
the original on purpose, the twin gets the same repair, so the comparison is original-plus-repair against port and keeps
proving everything else. Nothing under reference/ is ever written.

A repair names the line of the original and the text it replaces; a line that no longer reads that way stops the test.
`without_fixes()` gives the twins the untouched original again, for the tests that show what a repair changes.
"""
import contextlib

# (file, line, original text on that line, repaired text); the line count never changes
FIXES = (
    # OB-016: `SoundChannel2` is never declared; it is the second channel of the SoundChannel pair (game.bb:585-586)
    ("game.bb", 4002, "SoundChannel2", "SoundChannelReverb"),
    ("game.bb", 5441, "SoundChannel2", "SoundChannelReverb"),
    # OB-041: the `Cls` in front of UpdateBlur puts a black frame into the history
    ("game.bb", 4311, "Cls", ""),
    # OB-006: the camera's handle as the blur power; the main loop's power (game.bb:1288, 1297)
    ("game.bb", 4312, "UpdateBlur(camera)", "UpdateBlur(0.7+(BlurTimer/1000.0))"),
    # OB-005: Rand takes Ints, so the shake's bounds are 0
    ("game.bb", 4369, "Rand(-0.3,0.3),Rand(-0.3,0.3),Rand(-0.3,0.3)", "Rnd(-0.3,0.3),Rnd(-0.3,0.3),Rnd(-0.3,0.3)"),
)

_enabled = True


def apply(name, lines):
    """`lines` (the whole file `name`, line 1 first) with this group's repairs."""
    if not _enabled:
        return lines
    out = list(lines)
    for file, number, old, new in FIXES:
        if file != name:
            continue
        text = out[number - 1]
        if text.count(old) != 1:
            raise RuntimeError(f"{name}:{number} does not read {old!r} (the original source changed?): {text!r}")
        out[number - 1] = text.replace(old, new)
    return out


@contextlib.contextmanager
def without_fixes():
    """Twins built inside this block read the original as it is."""
    global _enabled
    before, _enabled = _enabled, False
    try:
        yield
    finally:
        _enabled = before
