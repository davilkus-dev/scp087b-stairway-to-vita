"""The repairs of the original's bugs OB-015, OB-017, OB-021, OB-022 and OB-042 (D-182) as edits of the original's text
IN MEMORY, so that the tests which run the original in tests/bb_interp.py compare the port with original-plus-repair.
reference/ is never written. Every edit names its game.bb line and the text it replaces there, and fails if that text is
not found. Line numbers are kept (one line stays one line).

The twins call `apply(name, lines)` on the file they have read. OB-012 (EntityInView sees the 16:9 picture) has nothing to
edit here: the twins answer EntityInView from an oracle; the frustum is compared in tests/collision_port.py.
"""

# Line, the original's text on it, the repaired text, the bug.
GAME_BB = (
    # OB-015: StartX / EndX are floats. UpdateFloors (2887) and CreateGlimpses (2158) declare them.
    (2158, 'Local FloorX#, FloorY#, FloorZ#', 'Local FloorX#, FloorY#, FloorZ#, StartX#, EndX#', 'OB-015'),
    (2887, 'Local FloorX#, FloorY#, FloorZ#', 'Local FloorX#, FloorY#, FloorZ#, StartX#, EndX#', 'OB-015'),
    # OB-015: a glimpse stands inside the room (Rand(0, 8) can give 8). The draw order is not changed (test_generation).
    (2177, 'CreateGlimpse(Floor(Rand(StartX,EndX))+0.5,', 'CreateGlimpse(min(Floor(Rand(StartX,EndX))+0.5,7.5),',
     'OB-015'),
    # OB-015: offsets that were placed by eye against StartX 8 / 0 are corrected by 0.5.
    (4604, 'startx-1.8', 'startx-1.3', 'OB-015'),   # 173: the first 173 beside the only way past
    (4606, 'startx+1.8', 'startx+1.3', 'OB-015'),
    (4738, 'startx-4.5', 'startx-4.0', 'OB-015'),   # CELL: the 173 in its barred window
    (4740, 'startx+4.5', 'startx+4.0', 'OB-015'),
    (4770, 'startx-4.5', 'startx-4.0', 'OB-015'),   # CELL: the breathing at the 173
    (4772, 'startx+4.5', 'startx+4.0', 'OB-015'),
    (4826, 'startx-0.5', 'startx', 'OB-015'),       # LOCK: the block that shuts the way back
    (4828, 'startx+0.5', 'startx', 'OB-015'),
    (4972, 'endx+0.5', 'endx', 'OB-015'),           # TRAP: its block (not assigned in solo)
    (4974, 'endx-0.5', 'endx', 'OB-015'),
    (5014, 'StartX-0.5', 'StartX', 'OB-015'),       # WAIT: the block and the mental in the side passage
    (5015, 'StartX-0.5', 'StartX', 'OB-015'),
    (5018, 'StartX+0.5', 'StartX', 'OB-015'),
    (5019, 'StartX+0.5', 'StartX', 'OB-015'),
    (5253, 'startx+3.5', 'startx+3.0', 'OB-015'),   # ELEVATOR (odd floor): the trigger and the mental in the alcove
    (5280, 'startx+3.5', 'startx+3.0', 'OB-015'),
    (5281, 'startx+3.5', 'startx+3.0', 'OB-015'),
    # OB-022 (with OB-015's correction): the trick spots keep their place, radius 0.5 as ACT_TRICK3 has it.
    (4881, 'Distance2(startx-1.5,FloorY-0.5,FloorZ-5.0)<0.25', 'Distance2(startx-1.0,FloorY-0.5,FloorZ-5.0)<0.5', 'OB-022'),
    (4882, 'startx-1.5', 'startx-1.0', 'OB-022'),
    (4889, 'Distance2(startx+1.5,FloorY-0.5,FloorZ+5.0)<0.25', 'Distance2(startx+1.0,FloorY-0.5,FloorZ+5.0)<0.5', 'OB-022'),
    (4890, 'startx+1.5', 'startx+1.0', 'OB-022'),
    (4905, 'Distance2(startx+0.5,FloorY-0.5,FloorZ-5.0)<0.25', 'Distance2(startx+1.0,FloorY-0.5,FloorZ-5.0)<0.5', 'OB-022'),
    (4906, 'startx+0.5', 'startx+1.0', 'OB-022'),
    (4913, 'Distance2(startx-0.5,FloorY-0.5,FloorZ+5.0)<0.25', 'Distance2(startx-1.0,FloorY-0.5,FloorZ+5.0)<0.5', 'OB-022'),
    (4914, 'startx-0.5', 'startx-1.0', 'OB-022'),
    # OB-017: the enemy's position Fields are floats.
    (449, 'Field oldX', 'Field oldX#', 'OB-017'),
    (450, 'Field oldZ', 'Field oldZ#', 'OB-017'),
    (454, 'Field playerlastx', 'Field playerlastx#', 'OB-017'),
    (455, 'Field playerlastz', 'Field playerlastz#', 'OB-017'),
    # OB-021: ACT_WAIT counts its own floor's timer, with the player on that floor as before.
    (3555, 'Then FloorTimer(PlayerFloor) = FloorTimer(PlayerFloor)', 'And PlayerFloor = i Then FloorTimer(i) = FloorTimer(i)',
     'OB-021'),
    (3561, 'And FloorTimer(i) < 399 Then', 'And FloorTimer(i) < 399 And PlayerFloor = i Then', 'OB-021'),
    (3562, 'FloorTimer(PlayerFloor) = FloorTimer(PlayerFloor)', 'FloorTimer(i) = FloorTimer(i)', 'OB-021'),
    # OB-042: the elevator ride ends at 0, not at 1.
    (3000, 'floortimer(i) = floorTimer(i) + 1', 'If FloorTimer(i) <> 0 Then floortimer(i) = floorTimer(i) + 1', 'OB-042'),
)


def apply(name, lines):
    """The lines of the original file `name` (index 0 = line 1) with the repairs; the other files unchanged."""
    if name != 'game.bb':
        return lines
    out = list(lines)
    for number, old, new, bug in GAME_BB:
        text = out[number - 1]
        if text.count(old) != 1:
            raise RuntimeError(f'game.bb:{number} ({bug}): {old!r} is not there once: {text!r}')
        out[number - 1] = text.replace(old, new)
    return out
