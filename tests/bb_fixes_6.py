"""The repair of OB-044 (D-195: the pit of map12 closes the big stairs) as an edit of the original's text IN MEMORY, so
that the tests which run the original's CreateMap in tests/bb_interp.py compare the port with original-plus-repair, as
tests/bb_fixes_3.py does it for D-182. reference/ is never written. Line numbers are kept.

OB-045 (a monster that outlived its event) has nothing to edit: it is a step of the port after UpdateFloors, which the
event tests do not run (tests/test_leftover_enemies.py proves it).
"""

_OLD = 'CreateFloor(map12,i) : MapString = MapString+"12"'
# The room of floor i belongs to FloorActions(i+1); two floors above the room of the big stairs is FloorActions(i+3).
_NEW = ('If FloorActions(i+3) = ACT_BIGSTAIRSROOM Then CreateFloor(map,i) : MapString = MapString+"99" '
        'Else CreateFloor(map12,i) : MapString = MapString+"12"')

# ACT_ATTENTION's own room: its event never starts, its monster would close a plain hall.
_NEW_ATTENTION = _NEW.replace('"99" Else', '"99" : FloorTimer(i+1) = 0 Else')

# Line, the original's text on it, the repaired text, the bug.
GAME_BB = (
    (2617, _OLD, _NEW_ATTENTION, 'OB-044'),    # ACT_ATTENTION's room
    (2653, _OLD, _NEW, 'OB-044'),    # the random room, Case 16
)


def apply(name, lines):
    """The lines of the original file `name` (index 0 = line 1) with the repair; the other files unchanged."""
    if name != 'game.bb':
        return lines
    out = list(lines)
    for number, old, new, bug in GAME_BB:
        text = out[number - 1]
        if text.count(old) != 1:
            raise RuntimeError(f'game.bb:{number} ({bug}): {old!r} is not there once: {text!r}')
        out[number - 1] = text.replace(old, new)
    return out
