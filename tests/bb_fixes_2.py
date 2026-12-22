"""The repairs of group 2 of the original-bugs pass (sounds, D-181), applied to the original's text IN MEMORY.

The host tests that compare the port with the original interpret game.bb (tests/bb_interp.py). Where the port now repairs a bug
of the original, the text is repaired the same way before it is interpreted, so the comparison is original-plus-repair against
port and keeps proving everything else. reference/ is never written.

Every patch names a line of game.bb and the text it must find there exactly once; line numbers do not change.
"""

_DISTANCE = ('Distance2(EntityX(CurrEnemy\\collider),EntityY(CurrEnemy\\collider),EntityZ(CurrEnemy\\collider))')

# (bug, line, old, new)
FIXES = [
    # OB-011: the red-mist voice is emitted from the 3D copies loaded for it (585-586).
    ('OB-011', 3371, 'EmitSound(DontLookSFX, ', 'EmitSound(SoundSFX, '),
    ('OB-011', 3372, 'EmitSound(DontlookSFXReverb, ', 'EmitSound(SoundSFXReverb, '),
    ('OB-011', 3417, 'EmitSound(DontlookSFX, ', 'EmitSound(SoundSFX, '),
    ('OB-011', 3418, 'EmitSound(DontlookSFXReverb, ', 'EmitSound(SoundSFXReverb, '),
    # OB-014: 3D-loaded sounds started without a position get one.
    ('OB-014', 4165, 'PlaySound(ambientSFX(1))', 'EmitSound(ambientSFX(1), btn2)'),
    ('OB-014', 4863, 'PlaySound (AmbientSFX(17))', 'EmitSound (AmbientSFX(17), SoundEmitter)'),
    ('OB-014', 4869, 'PlaySound (AmbientSFX(18))', 'EmitSound (AmbientSFX(18), door)'),
    ('OB-014', 4872, 'PlaySound (loudstepsound)', 'EmitSound (loudstepsound, SoundEmitter)'),
    # OB-020: the sting plays when the enemy is within 1.5; the draw stays at the first sight and is held in FloorTimer
    # (3..5 = sting 0..2 waiting, 6 = played).
    ('OB-020', 3077,
     'If (floortimer(i) = 2 And distance# < ' + _DISTANCE + ' < 1.5) Then PlaySound(HorrorSFX(Rand(0,2)))',
     'If floortimer(i) = 2 Then floortimer(i) = 3 + Rand(0,2)'),
    ('OB-020', 3078, 'floortimer(i) = 3',
     'If floortimer(i) > 2 And floortimer(i) < 6 And ' + _DISTANCE
     + ' < 1.5 Then PlaySound(HorrorSFX(floortimer(i)-3)) : floortimer(i) = 6'),
    # OB-040: a float division, so that the transition's music fades.
    ('OB-040', 3641, '(460-FloorTimer(i))/60', '(460-FloorTimer(i))/60.0'),
]


def apply(lines):
    """`lines` is game.bb as a list (line n at index n - 1, no line ends). Returns a repaired copy."""
    out = list(lines)
    for bug, number, old, new in FIXES:
        line = out[number - 1]
        if line.count(old) != 1:
            raise RuntimeError(f'{bug}: game.bb:{number} is not what the repair expects (the original source changed?): {line!r}')
        out[number - 1] = line.replace(old, new)
    return out
