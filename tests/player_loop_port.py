"""The Python twin of src/game/player_loop.h (M5 step 5.1): the player's part of the main loop of game.bb, written from the
.bb text (line numbers in the comments) with every float rounded to 32 bits after every operation, calling a recording
host. tests/test_player_loop.py runs the real C++ templates with a recording host over the same script and compares the
two traces line by line. Nothing here is imported by the game."""
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import generate_blitz_vectors as gbv  # noqa: E402


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def add(a, b):
    return f32(a + b)


def sub(a, b):
    return f32(a - b)


def mul(a, b):
    return f32(a * b)


def div(a, b):
    return f32(a / b)


def to_int(x):
    return gbv.to_int(x)


def fmin(a, b):  # game.bb:1870 min#
    return a if a < b else b


def fmax(a, b):  # game.bb:1874 max#
    return a if a > b else b


class State:
    """The Globals of game.bb:405-711 and server.bb:56-63 the loop touches, at their initial values."""

    def __init__(self):
        self.mouse_x = [0.0] * 5
        self.mouse_y = [0.0] * 5
        self.mouselook_x_inc = f32(0.3)
        self.mouselook_y_inc = f32(0.3)
        self.Sensitivity = f32(0.75)
        self.user_camera_pitch = 0.0
        self.up = 0.0
        self.side = 0.0
        self.STAMINA_MAX = f32(230.0)
        self.Stamina = f32(230.0)
        self.StaminaOverload = 0.0
        self.StaminaTimer = 0.0
        self.BlurTimer = 0.0
        self.FogTimer = 0.0
        self.DropSpeed = 0.0
        self.shake2coeff = 1.0
        self.shakeZ = 1.0
        self.shakeX = 0.0
        self.shake = 0.0
        self.PlayerFloor = 0
        self.KillTimer = 0
        self.SpeedLimit = 1.0
        self.EndingSceneMod = False
        self.GameStarted = False
        self.steptimer = 0
        self.breathtimer = 0
        self.crouchtimer = 0
        self.IsCrouched = False
        self.MusicTimer = f32(100.0)
        self.ZoomTimer = 0.0
        self.collider_oldy = 0.0
        self.AmbientTimer = 0
        self.DeepMusicON = False
        self.introtimer = 150
        self.CanMove = True
        self.MatchTimer = 0
        self.MUSIC_ON = True
        self.ChatOpened = False
        self.AFKMode = False
        self.isFlying = False
        self.MoveForw = self.MoveBack = self.MoveLeft = self.MoveRight = self.MoveShift = 0
        self.MouseHit1 = self.MouseHit2 = 0
        self.DirListShift = 0
        self.DirList = [0] * 60
        self.DirListAngle = [0.0] * 60
        self.MemX = [0.0] * 60
        self.MemY = [0.0] * 60
        self.MemZ = [0.0] * 60
        self.MusicChannel = 0
        self.BreathChannel = 0


class Host:
    """Records the Blitz commands; answers from the script."""

    def __init__(self, seed):
        self.state = gbv.seed_state(seed)
        self.lines = []
        self.next_channel = 1
        self.playing = False
        self.cx = self.cy = self.cz = 0.0
        self.yaw = 0.0
        self.coll = []

    def rec(self, name, *args):
        parts = [name]
        for a in args:
            parts.append(f'{bits(a):08x}' if isinstance(a, float) else str(a))
        self.lines.append(' '.join(parts))

    def Rand(self, a, b):
        self.state, v = gbv.rand(self.state, a, b)
        self.rec('Rand', a, b, v)
        return v

    def PlaySound(self, sound):
        ch = self.next_channel if sound != 0 else 0
        if sound != 0:
            self.next_channel += 1
        self.rec('PlaySound', sound, ch)
        return ch

    def ChannelPlaying(self, ch):
        self.rec('ChannelPlaying', ch, int(self.playing))
        return self.playing

    def ChannelVolume(self, ch, v):
        self.rec('ChannelVolume', ch, float(v))

    def LoopSound(self, s):
        self.rec('LoopSound', s)

    def EmitSoundCollider(self, s):
        self.rec('EmitSoundCollider', s)

    def EmitSoundAmbient(self, s):
        self.rec('EmitSoundAmbient', s)

    def PositionSoundEmitter(self, x, y, z):
        self.rec('PositionSoundEmitter', x, y, z)

    def MoveCollider(self, x, y, z):
        self.rec('MoveCollider', x, y, z)

    def TurnCollider(self, p, y, r):
        self.rec('TurnCollider', p, y, r)

    def RotateCollider(self, p, y, r):
        self.rec('RotateCollider', p, y, r)

    def PositionCamera(self, x, y, z):
        self.rec('PositionCamera', x, y, z)

    def MoveCamera(self, x, y, z):
        self.rec('MoveCamera', x, y, z)

    def TurnCamera(self, p, y, r):
        self.rec('TurnCamera', p, y, r)

    def RotateCamera(self, p, y, r):
        self.rec('RotateCamera', p, y, r)

    def CameraZoom(self, z):
        self.rec('CameraZoom', z)

    def CameraFogRange(self, n, f):
        self.rec('CameraFogRange', n, f)

    def AmbientLight(self, v):
        self.rec('AmbientLight', v)

    def UpdateBlur(self, p):
        self.rec('UpdateBlur', p)

    def ColliderX(self):
        return self.cx

    def ColliderY(self):
        return self.cy

    def ColliderZ(self):
        return self.cz

    def ColliderYaw(self):
        return self.yaw

    def CountCollisions(self):
        return len(self.coll)

    def CollisionY(self, i):
        return self.coll[i - 1]


# Sound ids of the test: the harness gives every sound slot a distinct number.
SND = {
    'MusicIntro': 1, 'MusicDeep': 2, 'MusicSecondArea': 3, 'Music': 4, 'FireOn': 5, 'FireOff': 6,
    'RunBreathSFX': [10, 11, 12, 13], 'StepSFX': [20 + i for i in range(9)], 'RunSFX': [40 + i for i in range(9)],
    'AmbientSFX': [100 + i for i in range(32)],
}


def player_floor_at_y(y):
    """game.bb:827, 1032: PlayerFloor = (-EntityY(collider)-0.3)/2+0.1 (an Int)."""
    v = sub(-y, f32(0.3))
    v = div(v, 2.0)
    v = add(v, f32(0.1))
    return to_int(v)


# --- game.bb:870-885 ------------------------------------------------------------------------------------------------
def intro_light(s, h, brightness):
    if s.introtimer > 0:
        if s.introtimer == 100:
            h.PlaySound(SND['FireOn'])
        if s.introtimer <= 80:
            fogrange = f32(2.8) if s.GameStarted else f32(6.0)
            templight1 = div(sub(f32(81.0), float(s.introtimer)), f32(80.0))
            templight2 = fmax(0.0, mul(templight1, f32(24.0)))
            h.AmbientLight(add(mul(templight1, float(brightness)), templight2))
            h.CameraFogRange(mul(templight1, 1.0), mul(templight1, fogrange))
        else:
            h.AmbientLight(0.0)
            h.CameraFogRange(f32(0.1), f32(0.1))
        s.introtimer -= 1


# --- game.bb:1008-1040 ----------------------------------------------------------------------------------------------
def music_and_fog(s, h):
    playing = h.ChannelPlaying(s.MusicChannel)
    if (not playing) and s.GameStarted:
        if s.MUSIC_ON:
            if s.DeepMusicON:
                if s.PlayerFloor > 139:
                    h.LoopSound(SND['MusicSecondArea'])
                    s.MusicChannel = h.PlaySound(SND['MusicSecondArea'])
                    s.MusicTimer = f32(100.0)
                else:
                    h.LoopSound(SND['MusicDeep'])
                    s.MusicChannel = h.PlaySound(SND['MusicDeep'])
                    s.MusicTimer = f32(100.0)
            else:
                s.MusicChannel = h.PlaySound(SND['Music'])
    else:
        if (not h.ChannelPlaying(s.MusicChannel)) and not s.GameStarted:
            s.MusicChannel = h.PlaySound(SND['MusicIntro'])
    if s.MusicTimer > 0:
        s.MusicTimer = fmax(sub(s.MusicTimer, 1.0), 0.0)
        h.ChannelVolume(s.MusicChannel, sub(1.0, div(s.MusicTimer, f32(100.0))))
    s.PlayerFloor = player_floor_at_y(h.ColliderY())
    if s.FogTimer > 0:
        s.FogTimer = sub(s.FogTimer, f32(0.4))
        h.CameraFogRange(1.0, add(f32(2.8), div(s.FogTimer, f32(100.0))))


# --- game.bb:1041-1122 ----------------------------------------------------------------------------------------------
def sprint_and_stamina(s, h, k, brightness):
    """k: dict with forward, back, left, right, sprint (KeyDown 17, 31, 30, 32, 42)."""
    speed = mul(1.0, s.SpeedLimit)
    s.MoveShift = 0
    S, W, A, D = int(k['back']), int(k['forward']), int(k['left']), int(k['right'])
    # And / Or / Xor: one precedence, left to right: KeyDown(42) And (((S Xor W) Or A) Xor D)
    t = S ^ W
    t = t | A
    t = t ^ D
    if int(k['sprint']) & t:
        if s.StaminaTimer == 0:
            speed = mul(speed, f32(1.7))
            s.MoveShift = 1
            s.Stamina = sub(s.Stamina, 1.0)
            s.crouchtimer = 0
    if s.Stamina <= 0 and s.StaminaTimer == 0:
        s.StaminaOverload = add(s.StaminaOverload, 1.0)
        s.BlurTimer = add(s.BlurTimer, 2.0)
        if (not k['sprint']) or s.StaminaOverload >= 140:
            s.StaminaTimer = add(s.StaminaTimer, 1.0)
    if s.StaminaTimer > 0:
        state = fmin(mul(s.StaminaTimer, f32(0.01)), 1.0)
        overload = mul(s.StaminaOverload, f32(0.005))
        speed = sub(sub(speed, mul(f32(0.2), state)), overload)
        s.StaminaTimer = add(s.StaminaTimer, 1.0)
        if s.StaminaTimer >= add(370.0, s.StaminaOverload):
            s.StaminaTimer = 0.0
            s.StaminaOverload = fmax(sub(s.StaminaOverload, 50.0), 0.0)
        if s.StaminaTimer == 0 and s.StaminaOverload > 0:
            s.StaminaTimer = 1.0
        if s.StaminaTimer == 30:
            h.PlaySound(SND['RunBreathSFX'][0])
        if speed < f32(0.5):
            speed = 0.0
            s.BlurTimer = add(s.BlurTimer, f32(0.5))
            if s.crouchtimer < 30:
                s.crouchtimer += 1
                y = sub(add(h.ColliderY(), f32(0.58)), mul(f32(0.01), float(s.crouchtimer)))
                h.PositionCamera(h.ColliderX(), y, h.ColliderZ())
                h.MoveCamera(s.side, s.up, 0.0)
            else:
                h.PositionCamera(h.ColliderX(), add(h.ColliderY(), f32(0.28)), h.ColliderZ())
                h.MoveCamera(s.side, s.up, 0.0)
        else:
            if s.crouchtimer > 0:
                s.crouchtimer -= 1
                y = add(add(h.ColliderY(), f32(0.28)), mul(f32(0.01), float(30 - s.crouchtimer)))
                h.PositionCamera(h.ColliderX(), y, h.ColliderZ())
                h.MoveCamera(s.side, s.up, 0.0)
    # 1114-1122
    s.MatchTimer -= 1
    if s.MatchTimer <= 0:
        h.UpdateBlur(f32(0.95))
        if s.MatchTimer == -100:
            h.AmbientLight(0.0)
            h.PlaySound(SND['FireOff'])
            s.BlurTimer = 200.0
        if s.MatchTimer == -290:
            h.PlaySound(SND['FireOn'])
        if s.MatchTimer == -340:
            h.AmbientLight(float(brightness))
            s.MatchTimer = h.Rand(26000, 60000)
    s.Stamina = fmin(add(s.Stamina, f32(0.35)), s.STAMINA_MAX)
    s.StaminaOverload = fmax(0.0, sub(s.StaminaOverload, f32(0.15)))
    return speed


# --- game.bb:1124-1208 ----------------------------------------------------------------------------------------------
def movement(s, h, k, speed):
    if not (s.KillTimer == 0 and s.crouchtimer == 0 and not s.IsCrouched and s.CanMove and not s.ChatOpened
            and not s.AFKMode):
        return speed
    S, W, A, D = int(k['back']), int(k['forward']), int(k['left']), int(k['right'])
    if S and not s.EndingSceneMod:
        h.MoveCollider(0.0, 0.0, mul(f32(-0.016), speed))
        s.MoveBack = 1
    else:
        s.MoveBack = 0
    if W and not s.EndingSceneMod:
        h.MoveCollider(0.0, 0.0, mul(f32(0.02), speed))
        s.MoveForw = 1
    else:
        s.MoveForw = 0
    # 1139: ((((S Xor Up) Or W) Or (A Xor D))) And speedmultiplier > 0.0 Or EndingSceneMod  (arrows are 0)
    big = ((S ^ 0) | W) | (A ^ D)
    cond = (big & int(speed > 0.0)) | int(s.EndingSceneMod)
    if cond:
        if s.EndingSceneMod:
            speed = f32(0.25)
        if s.StaminaTimer == 0 and ((s.Stamina < 60 and speed > 1.0) or s.Stamina < 25):
            r = h.Rand(1, 7)
            if s.breathtimer == 0 and r == 1:
                s.BreathChannel = h.PlaySound(SND['RunBreathSFX'][h.Rand(1, 3)])
                s.breathtimer = 53
        s.shake = add(s.shake, div(speed, 2.0))
        if s.shakeZ >= 1.0:
            s.shake2coeff = -1.0
        if s.shakeZ <= -1.0:
            s.shake2coeff = 1.0
        s.shakeZ = add(s.shakeZ, mul(s.shake2coeff, div(speed, f32(20.0))))
        if s.shake >= 10.0:
            s.shake = -10.0
            if s.DropSpeed > f32(-0.01) and s.steptimer == 0:
                if speed > 1.0:
                    h.EmitSoundCollider(SND['RunSFX'][h.Rand(0, 7)])
                else:
                    h.EmitSoundCollider(SND['StepSFX'][h.Rand(0, 7)])
        if s.shake < 0.0:
            s.up = sub(s.up, f32(0.005))
        else:
            s.up = add(s.up, f32(0.005))
        if s.up > f32(0.095):
            s.up = f32(0.095)
        if s.up < f32(-0.005):
            s.up = f32(-0.005)
        s.shakeX = add(s.shakeX, f32(0.5))
        if s.shakeX == 20.0:
            s.shakeX = -20.0
        if s.shakeX < 0.0:
            s.side = sub(s.side, f32(0.002))
            if s.EndingSceneMod:
                s.side = add(s.side, f32(0.001))
        else:
            s.side = add(s.side, f32(0.002))
            if s.EndingSceneMod:
                s.side = sub(s.side, f32(0.001))
    h.TurnCamera(0.0, 0.0, s.shakeZ)
    if A and not s.EndingSceneMod:
        h.MoveCollider(mul(f32(-0.012), speed), 0.0, 0.0)
        s.MoveLeft = 1
    else:
        s.MoveLeft = 0
    if D and not s.EndingSceneMod:
        h.MoveCollider(mul(f32(0.012), speed), 0.0, 0.0)
        s.MoveRight = 1
    else:
        s.MoveRight = 0
    # 1203
    a = add(s.ZoomTimer, f32(0.1))
    b = div(f32(40.0), fmax(f32(200.0), abs(s.ZoomTimer)))
    s.ZoomTimer = fmax(add(a, b), f32(-400.0))
    if s.ZoomTimer >= 400.0:
        s.ZoomTimer = -400.0
    h.CameraZoom(add(1.0, abs(div(s.ZoomTimer, f32(3000.0)))))
    return speed


# --- game.bb:1213-1262 ----------------------------------------------------------------------------------------------
def gravity_and_sounds(s, h, speed):
    s.DirListShift = (s.DirListShift + 1) % 60
    s.DirList[s.DirListShift] = (s.MoveForw + s.MoveBack * 2 + s.MoveLeft * 4 + s.MoveRight * 8 + s.MouseHit1 * 16
                                 + s.MouseHit2 * 32 + s.MoveShift * 64)
    s.DirListAngle[s.DirListShift] = h.ColliderYaw()
    if not s.isFlying:
        s.DropSpeed = sub(s.DropSpeed, f32(0.004))
    if s.isFlying:
        s.DropSpeed = 0.0
    h.MoveCollider(0.0, s.DropSpeed, 0.0)
    collided = False
    n = h.CountCollisions()
    for i in range(1, n + 1):
        if h.CollisionY(i) < sub(h.ColliderY(), f32(0.1)):
            collided = True
    if s.GameStarted and s.AmbientTimer == 0:
        s.AmbientTimer = h.Rand(400, 1000)
        ry = h.Rand(-1, -5)   # the order of the x86 tile model: arguments 2, 3, 1, 0 (tests/bb_interp.py order_log)
        rz = h.Rand(-1, 1)
        rx = h.Rand(-1, 1)
        h.PositionSoundEmitter(add(h.ColliderX(), float(rx)), add(h.ColliderY(), float(ry)),
                               add(h.ColliderZ(), float(rz)))
        h.EmitSoundAmbient(SND['AmbientSFX'][h.Rand(1, 30)])
    if s.GameStarted:
        s.AmbientTimer = to_int(fmax(float(s.AmbientTimer - 1), 0.0))
    if s.DropSpeed < f32(-0.18):
        s.KillTimer = to_int(fmax(1.0, float(s.KillTimer)))
        s.DropSpeed = 0.0
    if collided:
        if s.DropSpeed < f32(-0.11):
            s.KillTimer = to_int(fmax(1.0, float(s.KillTimer)))
        if s.DropSpeed < f32(-0.01) and s.steptimer == 0 and s.introtimer == 0:
            if speed > 1.0:
                h.EmitSoundCollider(SND['RunSFX'][h.Rand(0, 7)])
                s.steptimer = 15
            else:
                h.EmitSoundCollider(SND['StepSFX'][h.Rand(0, 7)])
                s.steptimer = 24
                if speed < f32(0.9):
                    s.steptimer = 28
        s.DropSpeed = 0.0
    s.MemX[s.DirListShift] = h.ColliderX()
    s.MemY[s.DirListShift] = h.ColliderY()
    s.MemZ[s.DirListShift] = h.ColliderZ()
    s.collider_oldy = h.ColliderY()
    s.steptimer = max(s.steptimer - 1, 0)
    s.breathtimer = max(s.breathtimer - 1, 0)


# --- game.bb:1285-1302 ----------------------------------------------------------------------------------------------
def blur_by_state(s, h):
    if s.KillTimer > 0:
        h.UpdateBlur(add(f32(0.93), div(float(s.KillTimer), f32(5000.0))))
    elif not s.GameStarted:
        h.UpdateBlur(add(f32(0.7), div(s.BlurTimer, f32(1000.0))))
        if s.BlurTimer == 0:
            h.UpdateBlur(f32(0.4))
        else:
            s.BlurTimer = fmax(sub(s.BlurTimer, 1.0), 0.0)
    else:
        s.BlurTimer = fmax(sub(s.BlurTimer, 1.0), 0.0)
        if s.BlurTimer > 0:
            h.UpdateBlur(add(f32(0.7), div(s.BlurTimer, f32(1000.0))))
        if s.BlurTimer == 0:
            h.UpdateBlur(f32(0.4))


# --- game.bb:1886-1941 ----------------------------------------------------------------------------------------------
def mouse_look(s, h, mx, my, invert=False):
    for k in range(4, 0, -1):
        s.mouse_x[k] = s.mouse_x[k - 1]
    s.mouse_x[0] = mx
    for k in range(4, 0, -1):
        s.mouse_y[k] = s.mouse_y[k - 1]
    s.mouse_y[0] = -my if invert else my

    def avg(v):
        t = v[0]
        for x in v[1:]:
            t = add(t, x)
        return div(t, f32(5.0))
    the_yaw = mul(mul(avg(s.mouse_x), s.mouselook_x_inc), s.Sensitivity)
    the_pitch = mul(mul(avg(s.mouse_y), s.mouselook_y_inc), s.Sensitivity)
    if s.EndingSceneMod:
        if s.user_camera_pitch > 30:
            s.user_camera_pitch = 30.0
        if s.user_camera_pitch < -50:
            s.user_camera_pitch = -50.0
        h.RotateCamera(add(s.user_camera_pitch, 20.0), h.ColliderYaw(), div(-h.ColliderYaw(), 2.0))
        h.TurnCollider(0.0, -the_yaw, 0.0)
        s.user_camera_pitch = add(s.user_camera_pitch, the_pitch)
        if h.ColliderYaw() < -50:
            h.RotateCollider(0.0, -50.0, 0.0)
        if h.ColliderYaw() > 50:
            h.RotateCollider(0.0, 50.0, 0.0)
        return
    h.TurnCollider(0.0, -the_yaw, 0.0)
    s.user_camera_pitch = add(s.user_camera_pitch, the_pitch)
    if s.user_camera_pitch > 70:
        s.user_camera_pitch = 70.0
    if s.user_camera_pitch < -70:
        s.user_camera_pitch = -70.0
    if s.KillTimer == 0:
        h.RotateCamera(s.user_camera_pitch, h.ColliderYaw(), 0.0)


def frozen_camera(s, h):
    h.RotateCamera(s.user_camera_pitch, h.ColliderYaw(), 0.0)


def follow_camera(s, h):
    if s.KillTimer == 0:
        if s.crouchtimer == 0:
            h.PositionCamera(h.ColliderX(), add(h.ColliderY(), f32(0.58)), h.ColliderZ())
            h.MoveCamera(s.side, s.up, 0.0)


STATE_FIELDS = ['Stamina', 'StaminaOverload', 'StaminaTimer', 'BlurTimer', 'FogTimer', 'MusicTimer', 'ZoomTimer', 'shake',
                'shakeZ', 'shakeX', 'shake2coeff', 'up', 'side', 'user_camera_pitch', 'DropSpeed', 'collider_oldy']
INT_FIELDS = ['PlayerFloor', 'KillTimer', 'steptimer', 'breathtimer', 'crouchtimer', 'AmbientTimer', 'MatchTimer',
              'introtimer', 'DirListShift', 'MoveForw', 'MoveBack', 'MoveLeft', 'MoveRight', 'MoveShift', 'MusicChannel',
              'BreathChannel']


def state_line(s):
    parts = ['STATE']
    for f in STATE_FIELDS:
        parts.append(f'{bits(getattr(s, f)):08x}')
    for f in INT_FIELDS:
        parts.append(str(getattr(s, f)))
    parts.append(str(s.DirList[s.DirListShift]))
    parts.append(f'{bits(s.DirListAngle[s.DirListShift]):08x}')
    parts.append(' '.join(f'{bits(x):08x}' for x in s.mouse_x))
    parts.append(' '.join(f'{bits(x):08x}' for x in s.mouse_y))
    return ' '.join(parts)


def run_script(script, seed):
    """script: dict with 'init' and 'ticks'; returns the list of trace lines."""
    s = State()
    h = Host(seed)
    init = script['init']
    s.GameStarted = bool(init['gameStarted'])
    s.DeepMusicON = bool(init['deepMusic'])
    s.MatchTimer = init['matchTimer']
    s.AmbientTimer = init['ambientTimer']
    s.introtimer = init['introtimer']
    s.Stamina = f32(init['stamina'])
    s.StaminaOverload = f32(init['overload'])
    s.KillTimer = 0
    brightness = 80
    for t, tick in enumerate(script['ticks']):
        h.lines.append(f'TICK {t}')
        h.playing = bool(tick['musicPlaying'])
        h.cx, h.cy, h.cz = tick['pos']
        h.yaw = tick['yaw']
        h.coll = list(tick['coll'])
        s.EndingSceneMod = bool(tick['ending'])
        s.CanMove = bool(tick['canMove'])
        keys = tick['keys']
        intro_light(s, h, brightness)
        music_and_fog(s, h)
        speed = sprint_and_stamina(s, h, keys, brightness)
        speed = movement(s, h, keys, speed)
        gravity_and_sounds(s, h, speed)
        blur_by_state(s, h)
        if tick['paused']:
            frozen_camera(s, h)
        else:
            mouse_look(s, h, tick['mouse'][0], tick['mouse'][1])
        if tick['render']:
            follow_camera(s, h)
        h.lines.append(state_line(s))
    return h.lines
