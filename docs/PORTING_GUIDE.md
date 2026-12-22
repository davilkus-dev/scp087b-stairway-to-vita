# Porting guide — Blitz3D BASIC to C++ on PS Vita

How to read `game.bb` correctly and turn it into C++ without changing behaviour. Read
[SOURCE_MAP.md](SOURCE_MAP.md) to find code, this file to translate it.
Every rule below was checked against `reference/blitz3d/` source; file references are given
so you can re-check.

## 1. Workflow for porting a piece of logic

1. Find it in `SOURCE_MAP.md` and read the original lines in
   `reference/original/scp087b-ee-v4.1/source/` (Windows-1252, CRLF: `iconv -f cp1252`).
2. Look up every Blitz command you are not 100% sure about in
   `reference/blitz3d/_release/help/commands/{2d,3d}_commands/<Name>.htm`, and for exact
   behaviour in `reference/blitz3d/bbruntime/` → `reference/blitz3d/blitz3d/`.
3. Optionally compare with the web port (`reference/web-port/src/game/`). Treat differences as
   questions, not answers. The `.bb` file wins.
4. Port it. Keep original names where reasonable (`FloorTimer`, `KillTimer`, `StaminaTimer`) so
   code can be compared side by side.
5. Put a traceability comment on each ported block: `// game.bb:1042-1106 sprint/stamina`.
6. Preserve observable behaviour, including bugs that affect gameplay. If you deliberately
   deviate (Vita controls, screen size, removed launcher), record it in
   [DECISIONS.md](DECISIONS.md) and mark the code `// DEVIATION(D-xxx): …`.

## 2. Language semantics that change results

| Blitz | Meaning | C++ pitfall |
|---|---|---|
| `a And b`, `a Or b`, `a Xor b` | **Bitwise** on ints; both sides always evaluated (`compiler/exprnode.cpp`: `IR_AND/IR_OR`) | Do not translate to `&&`/`||` if either side has side effects (e.g. `Rand()`); RNG call order would change. `If Rand(5)=1 Or x` calls `Rand` even when `x` is true. |
| `Not expr` | `(expr) = 0`, and `Not` takes **the whole rest of the expression** (`compiler/parser.cpp:535`) | `Not a = b` is `!(a == b)`; `Not a And b` is `!(a & b)`. |
| Comparisons | Yield int `1` / `0` | `x = (a > b) * 3` style arithmetic is legal and used. |
| Float → int (assignment to `%` var, `Int()`, int parameter) | **Round to nearest, ties to even** (x87 `FISTP`, `compiler/exprnode.cpp`) | C++ casts truncate. Use a `bb_int(float)` helper (`std::lrintf` with default rounding mode), never `(int)`. `Floor()`/`Ceil()` are explicit. |
| `/` with two ints | Integer division: toward zero, **but by a constant 2, 4, 8, ... it rounds down** (the compiler emits `sar`: `-7 / 2` with a variable is -4; [research/BLITZ_TEXT_NUMBERS.md](research/BLITZ_TEXT_NUMBERS.md), row 1) | Same as C++ for values that are never negative; else `a >> k` for a constant power of two. `i/2.0` is float. |
| `Mod` | Remainder with the sign of the dividend | Same as C++ `%` for ints; `fmodf` for floats. |
| Untyped / `%` variables | 32-bit int | |
| `#` variables | 32-bit **float** | Use `float`, not `double`, everywhere game math happens. Accumulated timers depend on float rounding. |
| `$` variables | String; `+` with a number converts the number | |
| Undeclared variable | Silently a new local int/float initialised to 0 | A typo in the original is a variable that is always 0. Port the *effect* (usually: that code path never triggers). |
| `Global` declared after use in a function | Still the global | Order in file does not matter for globals. |
| `Dim A(n)` | Array of **n+1** elements, indices 0..n | `Dim FloorActions(210)` has 211 slots. |
| `Type` + `New` / `Delete` / `For e.T = Each T` | Global doubly linked list per type, insertion order; objects are ref-counted and a deleted object is skipped by `Each` (`bbruntime/basic.cpp`) | Deleting the current element inside `For … Each` is safe in Blitz; make your container safe for it too. Preserve iteration order. |
| `Select x … Case a, b … Default` | No fall-through | |
| `Exit` | Leaves the innermost loop | |
| Function default args | Evaluated at call | |

### 2b. Order of evaluation (corrected in M5 step 5.1: read before porting any line with two or more `Rand` / `Rnd` calls)

The compiler does **not** evaluate sibling operands in the order they are written, and `For` does not evaluate its bound once.
Both change the sequence of random numbers, so both change the map and every event that draws them.

| Blitz | What the compiler does (source) | Port |
|---|---|---|
| `For n = 1 To Rand(4)` | The bound is compiled into the loop condition and runs before **every** pass and once more to leave (`compiler/stmtnode.cpp:329-355`). Draws: `Rand(4)`, body, `Rand(4)`, body, ... | `for (n = 1; n <= rng.Rand(4); ++n)`; never hoist the bound |
| `f(a, b, c)`, `a + b`, `a And b` where two operands draw numbers | The x86 back end (`compiler/codegen_x86/tile.cpp:92-135`, Sethi-Ullman) evaluates the **right** child first when its register "need" is larger, and a call's arguments are a right-nested chain (`compiler/exprnode.cpp:83-110`). Operands with equal need run left to right | Ask `tests/bb_interp.py`: `python3 tests/generation_twin.py <seed> <section> --explain-order` prints `order_log`, or use `Interp(...).order_log` on a snippet. Sites known so far: `CreateGlimpse(...)` (2177) draws z, texture, x; `PositionEntity(SoundEmitter, EntityX(collider)+Rand(-1,1), EntityY(collider)+Rand(-1,-5), EntityZ(collider)+Rand(-1,1))` (1229) draws y, z, x; the `Or` at 2091 runs left to right |
| An expression with only one side effect | Order cannot matter | Write it in any order |

**Step 5.3 checked the same shape on `TranslateEntity(collider, Rnd(-0.005,0.005), Rnd(-0.005,0.005), Rnd(-0.005,0.005))`** (game.bb:4456
and 4997): the interpreter and the C++ draw **y, z, x**, the same order as the `TurnEntity` sites; the traces of `tests/test_events_53.py`
are equal for it, and a swapped argument list is caught (its mutation check).

**Sites in the events with three draws in one call** (`TurnEntity camera, a, b, c`: game.bb:2999, 3606, 4003, 4026, 4369, 4457, 4851,
4853, 4998; the model gives needs [1, 2, 2, 2] for them, the same as the ambient sound's `PositionEntity`): the draws run **yaw
first, roll second, pitch third** (arguments 2, 3, 1). So the first number drawn goes to the yaw argument `b`, the second to the roll
argument `c`, the third to the pitch argument `a`. Write the three `Rand`/`Rnd` calls into locals in that order and pass them in
their places (see `player_loop.h` `GravityAndSounds` for the pattern), and say so in a comment. The same holds for every call with
three effect-bearing arguments after one plain one; a site that differs (a different shape of operand, a nested call) must be asked
of the model, never assumed.

## 3. Timing

- The game is **tick-based**: almost every timer is a counter changed once per main-loop
  iteration (`FloorTimer(i) = FloorTimer(i)+1`, `KillTimer`, `BlurTimer`, `StaminaTimer`, …).
- The loop is paced by `frameTimer = CreateTimer(60)` + `WaitTimer` (`game.bb:844`, 1271–1282).
  The `framelimit` option (30/45) **skips rendering only**; the simulation still runs 60 ticks
  per second (`game.bb:986–995`).
- If the PC could not keep up, the original simply slowed down (no delta time, no catch-up).
- A few timers use wall-clock `MilliSecs()` (FPS counter, delays in the intro/ending).
- Vita: run the simulation at a fixed 60 Hz. The display is ~59.94 Hz, so either accept a dropped
  frame every ~17 s, or decouple render from ticks with an accumulator. Never scale per-tick
  constants by a delta time — that changes behaviour.

## 4. Random numbers

Blitz uses Park–Miller "minimal standard" with A=48271 (`bbruntime/bbmath.cpp`):

```cpp
// state in [1, 2^31-2]; SeedRnd(s): state = s & 0x7fffffff, or 1 if that is 0
float bb_rnd_unit() {                       // in (0,1)
    state = 48271 * (state % 44488) - 3399 * (state / 44488);
    if (state < 0) state += 2147483647;
    return (state & 65535) / 65536.0f + (0.5f / 65536.0f);
}
float Rnd(float from, float to = 0)  { return bb_rnd_unit() * (to - from) + from; }
int   Rand(int from, int to = 1)     { if (to < from) std::swap(from, to);
                                       return int(bb_rnd_unit() * (to - from + 1)) + from; } // int(): truncation here
```

- Defaults are `Rand(from, to=1)` and `Rnd(from, to=0)`: `Rand(n)` is `Rand(1, n)` after the
  swap, and `Rnd(n)` is `Rnd(n, 0)` = `n - unit*n` — same range as 0..n but a different mapping
  of each RNG value, which matters for exact replays.
- The game seeds with `SeedRnd MilliSecs()` (`game.bb:402`). For tests and replays, allow a
  fixed seed. Generation in `CreateMap` is deterministic for a given seed **only if every
  `Rand` call happens in the same order** — including calls inside `Or` / `And` expressions.
- `reference/web-port/tests/reference/block3_rng.cpp` is an independent implementation you can
  use to cross-check outputs.

## 5. 3D world (Blitz3D engine)

| Concept | Blitz3D behaviour | Where to check |
|---|---|---|
| Coordinates | Left-handed, +Y up, +Z forward; angles in **degrees**; `Pitch, Yaw, Roll` | `blitz3d/entity.cpp`, `geom.h` |
| Entities | Scene graph; `PositionEntity` local to parent unless `global` flag; `MoveEntity` moves along the entity's own axes; `TurnEntity` is relative | `blitz3d/entity.cpp`, `object.cpp` |
| Camera | `CameraRange camera, 0.001, 10` — very short far plane; fog hides it | `blitz3d/camera.cpp` |
| Fog | Mode 1 = linear, range 1–2.5 (changes per event), colour black | `gxruntime/gxscene.cpp` |
| Lighting | Mostly `AmbientLight` + vertex colours; brightness option feeds `AmbientLight` | `blitz3d/light.cpp`, `gxscene.cpp` |
| `EntityFX` | Bit flags: 1 full-bright, 2 use vertex colours, 4 flat shading, 8 disable fog, 16 no backface culling, 32 force alpha. The game uses 8 (no fog) 16 times and 1 once | help `3d_commands/EntityFX.htm` |
| `EntityBlend` | 1 alpha, 2 multiply, 3 add | help `EntityBlend.htm` |
| `EntityOrder` | Non-zero: drawn without depth test, sorted by order | `blitz3d/world.cpp` |
| Sprites | Camera-facing quads (`CreateSprite`, vignette, glimpses) | `blitz3d/sprite.cpp` |
| Collisions | Ellipsoid (`EntityRadius x, y`) vs polygons/ellipsoids, resolved in `UpdateWorld`. Solo uses `Collisions hit_player,hit_map,2,2` (ellipsoid-to-polygon, full slide), `hit_monster,hit_map,2,3` and `hit_friendly,hit_map,2,2` (`game.bb:644–649`, plus ellipsoid-to-ellipsoid pairs at 647 and 649; response 3 = slide but no sliding down slopes) | `blitz3d/collision.cpp`, `meshcollider.cpp`, `world.cpp` |
| Picking / visibility | `EntityVisible`, `EntityInView`, `EntityDistance`, `LinePick` | `blitz3d/world.cpp`, `camera.cpp` |
| Animation | `.b3d` skinned (`mental.b3d`), `Animate`/`SetAnimTime`, custom `Animate2` | `blitz3d/animator.cpp`, `loader_b3d.cpp` |
| Model files | `.x` (DirectX text, DeleD/Maplet exports), `.b3d`, `.3ds` | `blitz3d/loader_x.cpp`, `loader_b3d.cpp`, `loader_3ds.cpp`; `reference/web-port/tools/legacy_models.py` notes `.x` quirks |
| `dreamfilter.bb` | Feedback blur: copy back buffer into a 2048² texture each frame, draw it over the next frame with alpha `power` | Vita: render-to-texture ping-pong at screen size; no 2048² copy |

## 6. Audio (FMOD 3.75 under Blitz)

- `LoadSound` (2D) vs `Load3DSound` (3D). `PlaySound` returns a channel; `EmitSound snd, entity`
  plays a 3D sound at an entity's position and returns a channel.
- `CreateListener(camera)` with defaults rolloff=1, doppler=1, distance=1
  (`bbruntime/bbblitz3d.cpp:2144`).
- Channel control used by the game: only `ChannelVolume`, `ChannelPlaying` and `StopChannel`.
- `Load3DSound` loads the sample as **mono** (`FSOUND_FORCEMONO`, `gxruntime/gxaudio.cpp:217`);
  `LoadSound` keeps stereo but plays 2D.
- All original audio is Ogg Vorbis (112 files). Music files are long; stream them.
- `SoundChannel` is reused for voice lines, intro and radio; several waits are
  `While ChannelPlaying(...)` loops (e.g. intro `game.bb:775`, 795) — they block the frame.
- On Vita these map to SoLoud through the engine sound API; the command-by-command table is in
  [STACK.md](STACK.md#audio--soloud). Update the listener once per tick, after the camera moves.

## 7. 2D and UI

- `Text`, `Color`, `SetFont`, `LoadFont(ttf, size)`, `DrawImage`, `ScaleImage`, `Rect`, `Cls`.
- Layout uses `GraphicsWidth()/GraphicsHeight()`; original resolutions were 640×480 (launcher),
  configurable (default 800×600) in game; some art is scaled from 1280×720 or 1920×1080.
  Vita is 960×544 (16:9-ish): scale by height and centre, decide per screen.
- Fonts: `GFX\pretext.ttf` (shipped as `Pretext.TTF`) and `GFX\Courier.ttf` (**not shipped**:
  Windows falls back to a system font). On Vita all text uses bitmap fonts baked offline at the
  sizes the game asks for (D-103, D-131): entries `gfx/pretext.ttf.f128` and `gfx/courier.ttf.f18`
  (Liberation Mono). The size is a GDI **cell height** (em 100 and 15 px); `FontHeight()` is the
  cell height, `StringWidth` the sum of the stored advances, and `Text(x, y, s, True, True)` starts the
  line at `x - StringWidth/2`, `y - FontHeight/2` (C++ integer division). Black text is drawn as
  RGB (0, 0, 16). Details: [ASSETS.md](ASSETS.md#fonts-m2-step-6).

## 8. Input mapping (approved, D-105)

| Original | Proposed Vita control |
|---|---|
| WASD / arrows | Left stick (with dead zone) |
| Mouse look (`MouseLook`, sensitivity `0.75` default) | Right stick; separate sensitivity curve |
| Left Shift (sprint) | L (hold); on PS TV also L3 |
| Left mouse held (press button) | R or Cross (hold) |
| Esc (pause) | Start |
| Space (continue / quit from pause) | Cross on the "SCP done" screen; quit via a pause-menu item |
| `-` / `=` sensitivity | Pause menu option |

Touch screen / rear touch / motion are unused by the original; leave them unused unless decided.

## 9. Files and settings

- `options.ini` is read at start and **written** during the launcher and the pause menu
  (`PutINIValue`). On Vita: `app0:` is read-only; settings and progress go through the system
  save data API (D-114, D-148); `ux0:data/DAVG00087/` holds logs only (D-014). Never write inside `ux0:app/DAVG00087/` — the deploy tool replaces that folder
  wholesale.
- Path rules for game data on Vita: forward slashes, normalised lowercase names, no spaces
  (`docs/ASSETS.md`).

## 10. Out of scope

Multiplayer (`server.bb` networking, chat, spooks), the auto-updater (`Download`), the
Windows launcher (`game.bb:54–358`, replaced by a Vita start menu) and `bumpmapping.bb`.
See D-104 in [DECISIONS.md](DECISIONS.md).

## 11. Repairs for a later multiplayer port

Multiplayer is not ported (D-104) and `reference/` is read-only, so three bugs of `server.bb` (OB-008, OB-009, OB-010 in
[ORIGINAL_BUGS.md](ORIGINAL_BUGS.md)) are repaired **here only** (D-184): a later port starts from these lines, not from
the original's. All are in `UpdateServer`.

**The angle wrapping (OB-008, OB-009).** `VectorYaw` returns -180..180 (`bbblitz3d.cpp:1651-1653`; `yaw()` is
`-atan2f(x,z)`, `geom.h:108-110`), so does `EntityYaw` (`bbblitz3d.cpp:1593-1596`), and `DirListAngle` holds an
`EntityYaw` (`game.bb:1215`). Their difference is in -360..360 and has to be wrapped into [-180, 180) before the
`Abs(...) < 45` test. The original increments another variable at 1076 (an endless loop below -180) and tests the
undeclared `vYaw` (0) at 1097, 1853, 1879 and 1917 (no wrap from above, so a difference of 315..360 fails the test).

`server.bb:1075-1080` (the same form, on `vYawa`, at 1850-1855, 1876-1881 and 1914-1919, which only need the second
condition repaired):

```blitz
While vYawa<-180.0
	vYawa=vYawa+360.0
Wend
While vYawa>=180.0
	vYawa=vYawa-360.0
Wend
```

`server.bb:1094-1099`:

```blitz
While vYawb<-180.0
	vYawb=vYawb+360.0
Wend
While vYawb>=180.0
	vYawb=vYawb-360.0
Wend
```

**The pause after a lost connection (OB-010).** `server.bb:1750-1751` sets `Paused` and `KeyHit1`, which nothing reads.
The game's pause flag is `IsPaused` (`game.bb:692`, `While IsPaused And PLAYSTATE = GAME_SOLO` at 887); `PauseBool`
(694) is only the direction of the pause text's grey pulse (924-934). The two lines become one:

```blitz
IsPaused = True
```

These lines are never reached in the original: line 1737, `RuntimeError("Lost connection to the server")`, closes the
program first (`bbruntime.cpp:19-25`; help `2d_commands/RuntimeError.htm`). Whether a port goes back to a paused solo game
instead of closing is that port's design choice, not part of OB-010.
