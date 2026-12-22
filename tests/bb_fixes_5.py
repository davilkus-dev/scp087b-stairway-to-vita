"""The repairs of group 5 of the original-bugs pass (D-127, D-184), applied to the original .bb text IN MEMORY, so that a
host proof compares the original plus the repair with the port. Nothing is ever written to reference/.

OB-008, OB-009 and OB-010 are in multiplayer code, which is not ported (D-104): their patches are the source of the
repaired lines of docs/PORTING_GUIDE.md and are checked by tests/test_ob_group5.py. OB-001 and OB-007 have nothing to
patch: the port carries neither line over.
"""

# (file, line number, what the original has on that line, what the repaired line has instead)
PATCHES = (
    # OB-003: the screen's size instead of two undeclared variables
    ('game.bb', 664, 'Max(GraphicWidth / 1240.0, 1.0), Max(GraphicHeight / 960.0',
     'Max(GraphicsWidth() / 1240.0, 1.0), Max(GraphicsHeight() / 960.0'),
    # OB-013: the size of the picture that is drawn
    ('game.bb', 781, '(ImageWidth(introimg(4-i))/2),(GraphicsHeight()/2)-(ImageHeight(introimg(4-i))/2)',
     '(ImageWidth(introimg(i))/2),(GraphicsHeight()/2)-(ImageHeight(introimg(i))/2)'),
    # OB-008: the angle that is tested is the angle that is changed
    ('server.bb', 1076, 'vYaw=vYaw+360.0', 'vYawa=vYawa+360.0'),
    # OB-009: the angle that is changed is the angle that is tested
    ('server.bb', 1097, 'While vYaw>=180.0', 'While vYawb>=180.0'),
    ('server.bb', 1853, 'While vYaw>=180.0', 'While vYawa>=180.0'),
    ('server.bb', 1879, 'While vYaw>=180.0', 'While vYawa>=180.0'),
    ('server.bb', 1917, 'While vYaw>=180.0', 'While vYawa>=180.0'),
    # OB-010: the pause flag is IsPaused (game.bb:692); nothing reads a KeyHit1
    ('server.bb', 1750, 'Paused = True', 'IsPaused = True'),
    ('server.bb', 1751, 'KeyHit1 = True', ''),
)


def repair(name, lines):
    """A copy of `lines` (the whole file `name`, one string per line) with this group's repairs. Raises if a patched line
    is not the one expected."""
    out = list(lines)
    for file, number, old, new in PATCHES:
        if file != name:
            continue
        line = out[number - 1]
        if line.count(old) != 1:
            raise RuntimeError(f'{name}:{number} does not hold "{old}" (the original source changed?)')
        out[number - 1] = line.replace(old, new)
    return out
